/* @(#)search.c - NegaScout search and pruning algorithms.
 *
 * Implements the engine's move selection algorithms, including iterative
 * deepening and NegaScout search. Coordinates move generation, evaluation,
 * and time control to produce the best-move choice for a given Board.
 *
 * For more information on NegaScout, see:
 * https://www.chessprogramming.org/NegaScout
 *
 * Copyright (C) 2025 John Yancey
 */

#include "search.h"
#include "board.h"
#include "constants.h"
#include "log.h"
#include "mcts.h"
#include "movegen.h"
#include "search_helpers.h"
#include "search_ordering.h"
#include "transposition.h"
#include "uci.h"
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Local constants to avoid magic numbers */
#define PVBUF_SIZE PV_PRINT_BUF_SIZE
#define TMPSTR_SIZE 32
#define NODE_PROGRESS_REPORT_INTERVAL 10000
#define POKEY_MAX_PLY MAX_SEARCH_DEPTH
/* Move ordering score constants */
#define SCORE_CAPTURE_BASE 50000
#define SCORE_VICTIM_MULT 10
#define SCORE_PROMO_BASE 40000
#define SCORE_KILLER_PRIMARY 10000
#define SCORE_KILLER_SECONDARY 8000
#define SCORE_DEVELOPMENT 25000
#define SCORE_CASTLING 20000
#define SCORE_CENTER_CONTROL 15000
/* Opening capture threshold: how far above base to treat as "good" */
#define OPENING_GOOD_CAPTURE_DELTA 4000
/* Percent scaling (integer math) */
#define PCT_BASE 100
#define OPENING_GOOD_CAPTURE_PCT 60
#define OPENING_BAD_CAPTURE_PCT 30
/* MCTS blend weight (internal nodes) */
#define SCORE_W_MCTS 0.4
/* Material-balance scaling (in centipawn units) */
#define MATERIAL_CP_PER_PAWN 100
#define SCORE_BEHIND_PER_PAWN 50
#define SCORE_AHEAD_PER_PAWN 20

/* Move evaluation actions. */
enum MoveEvalAction {
  MOVE_ACTION_CONTINUE = 0,
  MOVE_ACTION_PRUNE = 1,
  MOVE_ACTION_STOP = 2
};

volatile long nodes_searched = 0;
/* Instrumentation: count how many times hot-path stop/deadline checks occur.
 * This is incremented in time_or_stop_exceeded() to help diagnose cases
 * where searches may not be seeing stop requests promptly. */
_Atomic unsigned long stop_check_counter = 0;

static SearchResult negascout(Board *brd, int depth, int alpha, int beta);
static Move killers[POKEY_MAX_PLY][2];
static int history_table[SQUARE_COUNT][SQUARE_COUNT];

/* Track selective depth for UCI info reporting */
static int g_seldepth_target = 0;
static int g_seldepth_max = 0;

/* Runtime-tunable knobs (default enabled) */
static int g_enable_dev_heuristics = 1;
static int g_enable_opening_capture_scaling = 1;
static int g_enable_mcts_ordering = 1;

/* Ensure TT is initialized for search usage. Callers that initialize the
 * engine should call tt_init() during startup; guard here to be safe. */
__attribute__((constructor)) static void search_tt_init(void) { tt_init(); }

void search_set_enable_dev_heuristics(int enable) {
  g_enable_dev_heuristics = (enable != 0);
}
void search_set_enable_opening_capture_scaling(int enable) {
  g_enable_opening_capture_scaling = (enable != 0);
}
void search_set_enable_mcts_ordering(int enable) {
  g_enable_mcts_ordering = (enable != 0);
}

/* Reset move heuristics. */
static inline void heuristics_reset(void) {
  memset(killers, 0, sizeof(killers));
  memset(history_table, 0, sizeof(history_table));
}

/* Get the square index from row and column. */
static inline int sq_index(int row, int col) {
  return (row * BOARD_SIZE) + col;
}

/* Check if a move is a capture. */
static inline int is_capture_move(const Move *move) {
  return move->captured_piece != EMPTY;
}

/* Compare two moves for exact equality (including promotion). */
static inline int is_same_move(const Move *lhs, const Move *rhs) {
  return lhs->from_row == rhs->from_row && lhs->from_col == rhs->from_col &&
         lhs->to_row == rhs->to_row && lhs->to_col == rhs->to_col &&
         lhs->promotion == rhs->promotion;
}

/* Get the piece type value for a given piece. */
static inline int piece_type_value(int type) {
  switch (type) {
  case PAWN:
    return PAWN_VALUE;
  case KNIGHT:
    return KNIGHT_VALUE;
  case BISHOP:
    return BISHOP_VALUE;
  case ROOK:
    return ROOK_VALUE;
  case QUEEN:
    return QUEEN_VALUE;
  case KING:
    return KING_VALUE;
  default:
    return 0;
  }
}

/* Safely negate a signed int avoiding undefined behavior on INT_MIN */
static inline int safe_negate_int(int value) {
  if (value == INT_MIN) {
    return INT_MIN;
  }
  return -value;
}

/* Clamp a double value to [0.0, 1.0] range (branch extraction to reduce
 * cognitive complexity in callers). */
static inline double clamp01(double value) {
  if (value < 0.0) {
    return 0.0;
  }
  if (value > 1.0) {
    return 1.0;
  }
  return value;
}

/**
 * @brief Compute the MVV-LVA score for a move.
 * @details This function calculates the Most Valuable Victim - Least
 * Valuable Aggressor (MVV-LVA) score for a given move. It assigns higher
 * scores to captures of more valuable pieces by less valuable pieces, which
 * helps prioritize such moves during move ordering.
 *
 * @param move Pointer to the move to score (must be non-null)
 * @return int The MVV-LVA score for the move.
 */
static inline int mvv_lva_score(const Move *move) {
  if (!is_capture_move(move)) {
    return 0;
  }
  int victim_type = get_piece_type(move->captured_piece);
  int attacker_type = get_piece_type(move->piece);
  int victim = piece_type_value(victim_type);
  int attacker = piece_type_value(attacker_type);
  /* Large base to ensure captures sort before quiets */
  return SCORE_CAPTURE_BASE + (victim * SCORE_VICTIM_MULT) - attacker;
}

/* Promotion bonus to prefer promoting to stronger pieces */
static inline int promotion_bonus(const Move *move) {
  if (move->promotion == 0) {
    return 0;
  }
  int val = piece_type_value(move->promotion);
  return SCORE_PROMO_BASE + val; /* below captures, above killers */
}

/**
 * @brief Compute the bonus for a killer move at a given search depth.
 * @details This function checks if the provided move matches one of the killer
 * moves at the specified depth and returns the corresponding bonus. Killer
 * moves are moves that have been previously identified as strong candidates for
 * the current position.
 *
 * @param move Pointer to the move to score (must be non-null)
 * @param depth The search depth at which to evaluate the move
 * @return int The killer bonus for the move at the given depth.
 */
static inline int killer_bonus_at_depth(const Move *move, int depth) {
  if (is_capture_move(move) || move->promotion) {
    return 0;
  }
  if (depth < 0) {
    depth = 0;
  }
  if (depth >= POKEY_MAX_PLY) {
    depth = POKEY_MAX_PLY - 1;
  }
  if (is_same_move(move, &killers[depth][0])) {
    return SCORE_KILLER_PRIMARY;
  }
  if (is_same_move(move, &killers[depth][1])) {
    return SCORE_KILLER_SECONDARY;
  }
  return 0;
}

/* Helper: combined stop or deadline check used in hot paths. */
static inline int time_or_stop_exceeded(void) {
  /* Count check for diagnostics */
  atomic_fetch_add(&stop_check_counter, 1);
  if (atomic_load(&stop_search) != 0) {
    return 1;
  }
  if (uci_time_exceeded()) {
    return 1;
  }
  return 0;
}

static inline int history_bonus(const Move *move) {
  if (is_capture_move(move)) {
    return 0; /* history for quiets */
  }
  int from = sq_index(move->from_row, move->from_col);
  int to_index = sq_index(move->to_row, move->to_col);
  int hist = history_table[from][to_index];
  /* keep modest scale so it complements, not dominates */
  return (hist > 0 ? hist : 0);
}

/* Move scoring function blending multiple heuristics. */
static int score_move(const Board *brd, const Move *move, int depth) {
  int score = 0;
  const enum GamePhase phase = get_game_phase(brd);

  /* integrate signed material balance into ordering decisions: positive means
   * white is ahead. We compute friendly advantage from the side-to-move
   * perspective (positive => side-to-move is ahead). This produces a small
   * bias: if side-to-move is behind, prefer tactical captures/promotions; if
   * ahead, slightly prefer quiet/development moves to avoid unnecessary risk.
   */
  int mat_bal = material_balance(brd); /* centipawns: white - black */
  int side_is_white = (brd->current_player == WHITE) ? 1 : 0;
  int friendly_adv = side_is_white ? mat_bal : -mat_bal;

  /* Opening development incentives first to promote balanced play */
  const int is_cap = is_capture_move(move);
  if (phase == OPENING_PHASE && g_enable_dev_heuristics) {
    if (is_development_move(move)) {
      score += SCORE_DEVELOPMENT;
    }
    if (is_castling_move(move)) {
      score += SCORE_CASTLING;
    }
    if (is_center_control_move(move)) {
      score += SCORE_CENTER_CONTROL;
    }
    /* Penalize early queen quiet moves */
    const int mover_type = get_piece_type(move->piece);
    if (mover_type == QUEEN && !is_cap) {
      score -= SCORE_DEVELOPMENT;
    }
  }

  /* Promotions always strong */
  score += promotion_bonus(move);

  /* Captures after development weighting */
  if (is_cap) {
    const int base = mvv_lva_score(move);
    if (phase == OPENING_PHASE && g_enable_opening_capture_scaling) {
      const int threshold = SCORE_CAPTURE_BASE + OPENING_GOOD_CAPTURE_DELTA;
      const int pct = (base > threshold) ? OPENING_GOOD_CAPTURE_PCT
                                         : OPENING_BAD_CAPTURE_PCT;
      score += (base * pct) / PCT_BASE;
    } else {
      score += base;
    }
    /* material-based tweak for captures: if we're behind, increase capture
     * score proportionally; if ahead, slightly reduce it to prefer safer
     * development moves. Scale by 50 per pawn (100 cp). */
    if (friendly_adv < 0) {
      int behind_cp = -friendly_adv;
      score += (behind_cp / MATERIAL_CP_PER_PAWN) * SCORE_BEHIND_PER_PAWN;
    } else if (friendly_adv > 0) {
      int ahead_cp = friendly_adv;
      score -= (ahead_cp / MATERIAL_CP_PER_PAWN) * SCORE_AHEAD_PER_PAWN;
    }
  }

  score += killer_bonus_at_depth(move, depth);
  score += history_bonus(move);
  return score;
}

/**
 * @brief Order moves in the move list using heuristics and MCTS scores.
 * @details This function orders the moves in the provided move list based on
 * a combination of heuristic scores (MVV-LVA, promotion, killer moves, history)
 * blended with lightweight MCTS scores. The moves are sorted in descending
 * order of their combined scores to improve search efficiency.
 *
 * @param brd Pointer to the current board state.
 * @param move_list_ptr Pointer to the move list to be ordered.
 * @param depth The current search depth.
 */
static void order_moves(Board *brd, MoveList *move_list_ptr, int depth) {
  if (!move_list_ptr || move_list_ptr->count <= 1) {
    return;
  }
  /* Get MCTS priors (tiny budget, used only for ordering). Use per-thread
   * arena to avoid malloc/free churn; arena is reset by mcts after scoring. */
  float *mcts_scores = NULL;
  if (g_enable_mcts_ordering) {
    mcts_scores = mcts_arena_alloc(sizeof(float) * move_list_ptr->count);
    if (mcts_scores) {
      mcts_score_children(brd, move_list_ptr, 0 /* not root here */,
                          mcts_scores);
      /* mcts_score_children resets the arena after use */
    }
  }

  /* Precompute heuristic scores and track min/max for normalization */
  int *heur_scores = mcts_arena_alloc(sizeof(int) * move_list_ptr->count);
  if (!heur_scores) {
    return;
  }
  int max_h = INT_MIN;
  int min_h = INT_MAX;
  for (size_t i = 0; i < move_list_ptr->count; ++i) {
    int score_val = score_move(brd, &move_list_ptr->moves[i], depth);
    heur_scores[i] = score_val;
    if (score_val > max_h) {
      max_h = score_val;
    }
    if (score_val < min_h) {
      min_h = score_val;
    }
  }

  /* Combined scores array (double precision for stable sorting) */
  double *combined = mcts_arena_alloc(sizeof(double) * move_list_ptr->count);
  if (!combined) {
    return;
  }

  /* Normalize helper */
  double w_mcts = g_enable_mcts_ordering ? SCORE_W_MCTS : 0.0;
  double w_heur = 1.0 - w_mcts;
  double range = (double)(max_h - min_h);
  if (range <= 0.0) {
    range = 1.0;
  }

  /* Blend normalized heuristic and MCTS scores */
  for (size_t i = 0; i < move_list_ptr->count; ++i) {
    double hnorm = ((double)(heur_scores[i] - min_h)) / range;
    hnorm = clamp01(hnorm);
    double mnorm =
        (mcts_scores ? (double)mcts_scores[i] : 0.0); /* already tiny */
    combined[i] = (w_mcts * mnorm) + (w_heur * hnorm);
  }

  /* Stable insertion sort by combined score descending */
  for (size_t i = 1; i < move_list_ptr->count; ++i) {
    Move key = move_list_ptr->moves[i];
    double key_score = combined[i];
    /* Use a signed index to allow -1 termination; size_t is unsigned and
     * would underflow causing an infinite loop when insert_index becomes -1.
     */
    int insert_index = (int)i - 1;
    while (insert_index >= 0) {
      double j_score = combined[insert_index];
      if (j_score >= key_score) {
        break;
      }
      move_list_ptr->moves[insert_index + 1] =
          move_list_ptr->moves[insert_index];
      combined[insert_index + 1] = combined[insert_index];
      --insert_index;
    }
    move_list_ptr->moves[insert_index + 1] = key;
    combined[insert_index + 1] = key_score;
  }
}

/**
 * @brief Update killer moves and history for a given search depth and move.
 * @details This function updates the killer move heuristics and history
 * table based on the provided move and search depth. It only updates these
 * heuristics for non-capture, non-promotion moves to improve move ordering
 * in future searches.
 *
 * @param depth The search depth.
 * @param move The move to update killers and history for.
 */
static inline void update_killers_and_history(int depth, const Move *move) {
  if (!is_capture_move(move) && move->promotion == 0) {
    if (depth < 0) {
      depth = 0;
    }
    if (depth >= POKEY_MAX_PLY) {
      depth = POKEY_MAX_PLY - 1;
    }
    /* Update killers: keep unique entries */
    if (!is_same_move(move, &killers[depth][0])) {
      killers[depth][1] = killers[depth][0];
      killers[depth][0] = *move;
    }
    int from = sq_index(move->from_row, move->from_col);
    int to_index = sq_index(move->to_row, move->to_col);
    /* Depth-weighted bump; prevent overflow with clamp */
    int add = (depth * depth) + 1;
    long newv = (long)history_table[from][to_index] + add;
    if (newv > INT_MAX) {
      newv = INT_MAX;
    }
    history_table[from][to_index] = (int)newv;
  }
}

/**
 * @brief Handle pre-search checks and initialize the search result.
 * @details This function performs initial checks before starting the search,
 * such as validating the board state and setting up the search result
 * structure.
 *
 * @param board_ptr Pointer to the board state.
 * @param depth_val The search depth.
 * @param result_ptr Pointer to the search result structure.
 * @return 1 if the search should proceed, 0 if it should be aborted.
 */
static int handle_pre_search_checks(Board *board_ptr, int depth_val,
                                    SearchResult *result_ptr) {
  result_ptr->depth = depth_val;
  result_ptr->pv_length = 0;
  result_ptr->score = INT_MIN;
  result_ptr->best_move =
      (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};
  if (!board_ptr) {
    result_ptr->score = 0;
    return 1;
  }
  result_ptr->best_move.prev_castling_rights = board_ptr->castling_rights;
  result_ptr->best_move.prev_en_passant_sq = board_ptr->en_passant_sq;
  if (depth_val == 0) {
    result_ptr->score = evaluate_board(board_ptr);
    return 1;
  }
  if (stop_search != 0) {
    result_ptr->score = evaluate_board(board_ptr);
    return 1;
  }
  return 0;
}

/**
 * @brief Prepare moves for the node.
 * @details This function initializes the move list and handles allocation
 * failure and terminal-node detection (checkmate/stalemate). It returns 1 on
 * success (moves populated and search should continue), 0 if the caller
 * should return early (result filled).
 *
 * @param brd Pointer to the board state.
 * @param depth The search depth.
 * @param move_list Pointer to the move list to populate.
 * @param result Pointer to the search result to fill.
 * @return 1 on success, 0 if the caller should return early.
 */
static int prepare_moves(Board *brd, int depth, MoveList *move_list,
                         SearchResult *result) {

  /* Initialize the move list */
  move_list_init(move_list);
  if (!moves(brd, move_list)) {
    result->score = evaluate_board(brd);
    return 0;
  }

  nodes_searched++;
  /* Increment the nodes searched counter */
  if ((nodes_searched % NODE_PROGRESS_REPORT_INTERVAL) == 0) {
    /* Light-weight progress log; avoid flooding */
    log_message("Progress: %ld nodes searched", nodes_searched);
  }
  if (move_list->count == 0) {
    int king_row;
    int king_col;
    /* Check if the current player's king is in check */
    if (find_king_position_board(brd, brd->current_player, &king_row,
                                 &king_col) &&
        is_square_attacked_board(brd, king_row, king_col,
                                 (brd->current_player == WHITE) ? BLACK
                                                                : WHITE)) {
      result->score = -KING_VALUE - depth;
    } else {
      result->score = 0;
    }
    move_list_free(move_list);
    return 0;
  }
  /* Order moves to improve pruning efficiency */
  order_moves(brd, move_list, depth);
  return 1;
}

/**
 * @brief Build the principal variation (PV) for a search result.
 * @details This function constructs the PV for a given search result by
 * combining the best move with the PV of its child node.
 *
 * @param result Pointer to the search result to update.
 * @param best_move The best move found.
 * @param best_child Pointer to the best child result.
 */
static void build_result_pv(SearchResult *result, Move best_move,
                            const SearchResult *best_child) {
  result->pv_length = 0;
  if (best_move.from_row != -1) {
    result->pv[0] = best_move;
    result->pv_length = 1;
    if (best_child && best_child->pv_length > 0) {
      int copy_len = best_child->pv_length;
      for (int k = 0; k < copy_len; k++) {
        if (result->pv_length <
            (int)(sizeof(result->pv) / sizeof(result->pv[0]))) {
          result->pv[result->pv_length++] = best_child->pv[k];
        }
      }
    }
  }
}

/**
 * @brief Evaluate root moves by performing a shallow search.
 * @details This function iterates over the candidate moves in the provided move
 * list and evaluates each move using a shallow search (calling alphabeta on
 * each candidate). It populates the provided search result structure with the
 * best result found.
 *
 * @param working Pointer to the working board state.
 * @param out_ml Pointer to the move list containing candidate moves.
 * @param res Pointer to the search result structure to populate.
 */
static void evaluate_root_moves(Board *working, const MoveList *out_ml,
                                SearchResult *res) {

  int best_eval = INT_MIN;

  /* Initialize best move */
  Move best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};

  /* Iterate candidate moves and choose best via shallow search */
  for (size_t root_index = 0; root_index < out_ml->count; root_index++) {

    /* Make move */
    board_make_move(working, &out_ml->moves[root_index]);

    /* Initialize search result */
    SearchResult sub = {0};

    /* Defensive: avoid uninitialized pv_length */
    sub.pv_length = 0;

    /* Call negascout */
    sub = negascout(working, 0, INT_MIN, INT_MAX);

    /* Negate for root perspective (guard INT_MIN) */
    int eval = safe_negate_int(sub.score);

    /* Unmake move */
    board_unmake_move(working, &out_ml->moves[root_index]);

    /* Update best evaluation and principal variation if this move is better */
    if (eval > best_eval) {
      best_eval = eval;
      best_move = out_ml->moves[root_index];

      /* Build PV: best move followed by sub-PV if available */
      res->pv_length = 0;
      if (best_move.from_row != -1) {
        res->pv[res->pv_length++] = best_move;
        if (sub.pv_length > 0) {
          int copy_len = sub.pv_length;
          for (int k = 0;
               k < copy_len &&
               res->pv_length < (int)(sizeof(res->pv) / sizeof(res->pv[0]));
               k++) {
            res->pv[res->pv_length++] = sub.pv[k];
          }
        }
      }
    }
  }

  /* Finalize search result */
  res->score = best_eval;
  res->best_move = best_move;
}

/**
 * @brief Search for the best move at a given depth.
 * @details This function performs a search for the best move at a specific
 * depth, considering any search options provided.
 *
 * @param search_board Pointer to the board state to search.
 * @param depth_iter The current search depth.
 * @param opts Pointer to the search options.
 * @return A SearchResult containing the best move and its evaluation score.
 */
static SearchResult search_at_depth(Board *search_board, int depth_iter,
                                    const SearchOptions *opts) {
  SearchResult res = {0};
  if (opts && opts->searchmoves && opts->searchmoves[0] != '\0') {
    MoveList root_ml;
    move_list_init(&root_ml);
    if (collect_and_filter_root_moves(search_board, opts->searchmoves,
                                      &root_ml)) {
      evaluate_root_moves(search_board, &root_ml, &res);
      move_list_free(&root_ml);
    } else {
      res = negascout(search_board, depth_iter, INT_MIN, INT_MAX);
    }
  } else {
    res = negascout(search_board, depth_iter, INT_MIN, INT_MAX);
  }

  return res;
}

/**
 * @brief Find the best move for a given position.
 * @details This function searches for the best move using iterative deepening
 * and alpha-beta pruning.
 *
 * @param root_board The board position to search from.
 * @param depth The maximum search depth.
 * @param opts Search options to customize the search behavior.
 * @return The best move found.
 */
Move find_best_move(const Board *root_board, int depth,
                    const SearchOptions *opts) {

  Move best = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};
  if (!root_board) {
    return best;
  }
  /* populate board-dependent fields */
  best.prev_castling_rights = root_board->castling_rights;
  best.prev_en_passant_sq = root_board->en_passant_sq;

  log_message("find_best_move: begin (depth=%d)", depth);
  for (int depth_iter = 1; depth_iter <= depth; depth_iter++) {
    nodes_searched = 0;
    /* Check external deadline before starting this iteration. */
    if (time_or_stop_exceeded()) {
      log_message("find_best_move: deadline exceeded before depth %d",
                  depth_iter);
      break;
    }
    mcts_reset_iteration();
    heuristics_reset();
    g_seldepth_target = depth_iter;
    g_seldepth_max = 0;
    Board search_board;
    board_copy(&search_board, root_board);
    SearchResult res = {0};
    res.pv_length = 0;
    log_message("search depth %d: starting", depth_iter);
    struct timespec t_start = {0};
    struct timespec t_end = {0};
    clock_gettime(CLOCK_MONOTONIC, &t_start);
    res = search_at_depth(&search_board, depth_iter, opts);
    clock_gettime(CLOCK_MONOTONIC, &t_end);
    enum { MS_PER_SEC = 1000L, NS_PER_MS = 1000000L };
    long elapsed_ms = ((t_end.tv_sec - t_start.tv_sec) * MS_PER_SEC) +
                      ((t_end.tv_nsec - t_start.tv_nsec) / NS_PER_MS);
    if (elapsed_ms < 0) {
      elapsed_ms = 0;
    }
    long nps = (elapsed_ms > 0) ? (nodes_searched * MS_PER_SEC) / elapsed_ms
                                : (nodes_searched * MS_PER_SEC);
    if (res.best_move.from_row != -1) {
      best = res.best_move;
    } else {
      Move fallback = fallback_select_move(&search_board);
      if (fallback.from_row != -1) {
        best = fallback;
      }
    }
    char pvbuf[PVBUF_SIZE] = {0};
    build_pv_string(&res, pvbuf, sizeof(pvbuf));
    if (pvbuf[0] != '\0') {
      uci_emit("info depth %d seldepth %d time %ld nodes %ld nps %ld score cp "
               "%d pv %s",
               depth_iter, g_seldepth_max, elapsed_ms, nodes_searched, nps,
               res.score, pvbuf);
      log_message("depth %d: score=%d nodes=%ld pv=%s", depth_iter, res.score,
                  nodes_searched, pvbuf);
    } else {
      uci_emit(
          "info depth %d seldepth %d time %ld nodes %ld nps %ld score cp %d",
          depth_iter, g_seldepth_max, elapsed_ms, nodes_searched, nps,
          res.score);
      log_message("depth %d: score=%d nodes=%ld", depth_iter, res.score,
                  nodes_searched);
    }
    if (stop_search != 0) {
      break;
    }
  }
  log_message("find_best_move: end");

  return best;
}

/**
 * @brief Perform NegaScout (Principal Variation Search) pruning search.
 * @details This function implements the NegaScout algorithm to search for the
 * best move in a given board state. NegaScout is a variant of alpha-beta
 * that uses a zero-window search for all but the first move, re-searching
 * with a full window on fail-high. This can reduce the number of nodes
 * explored when move ordering is good.
 *
 * @param brd Pointer to the board state.
 * @param depth The search depth.
 * @param alpha The alpha value.
 * @param beta The beta value.
 * @return A SearchResult containing the best move and its evaluation score.
 */
SearchResult negascout(Board *brd, int depth, int alpha, int beta) {
  /* Zero-initialize result */
  SearchResult result = {0};
  result.depth = depth;
  result.score = INT_MIN;
  result.pv_length = 0;
  result.best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};

  /* Update selective depth reached (relative to current target) */
  int reached = g_seldepth_target - depth;
  if (reached > g_seldepth_max) {
    g_seldepth_max = reached;
  }

  /* Early exit for leaf, null board, or stop */
  if (handle_pre_search_checks(brd, depth, &result)) {
    return result;
  }

  /* Transposition table probe: if we have an entry with sufficient depth,
   * use it to possibly return early. */
  uint64_t tt_key = board_zobrist_key(brd);
  TTEntry *tt_e = tt_probe(tt_key);
  if (tt_e && tt_e->depth >= depth) {
    /* Translate stored score directly into result; caller expects
     * score from current player's perspective, and our stored scores are
     * absolute as used in search. */
    result.score = tt_e->score;
    /* best_move can be reconstructed partially; leave pv empty for now */
    result.best_move.from_row = -1; /* unknown */
    return result;
  }

  MoveList move_list;
  if (!prepare_moves(brd, depth, &move_list, &result)) {
    return result;
  }

  int best_score = INT_MIN;
  Move best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};
  SearchResult best_child = {0};
  best_child.pv_length = 0;

  int first = 1;
  for (size_t i = 0; i < move_list.count; ++i) {
    Move move = move_list.moves[i];
    /* Periodically check for deadline expiration and stop if set. */
    if (time_or_stop_exceeded()) {
      log_message("negascout: deadline exceeded, aborting search loop");
      break;
    }
    board_make_move(brd, &move);
    SearchResult child = {0};
    int score;
    if (first) {
      /* Full window for first move */
      child = negascout(brd, depth - 1, -beta, -alpha);
      score = safe_negate_int(child.score);
      first = 0;
    } else {
      /* Zero window for subsequent moves */
      child = negascout(brd, depth - 1, -alpha - 1, -alpha);
      score = safe_negate_int(child.score);
      if (score > alpha && score < beta) {
        /* Re-search with full window on fail-high */
        child = negascout(brd, depth - 1, -beta, -score);
        score = safe_negate_int(child.score);
      }
    }
    board_unmake_move(brd, &move);

    if (score > best_score) {
      best_score = score;
      best_move = move;
      best_child = child;
    }
    if (score > alpha) {
      alpha = score;
    }
    if (alpha >= beta) {
      /* Beta cutoff: update killers and history for quiet moves */
      update_killers_and_history(depth, &move);
      break; /* cutoff */
    }
    if (stop_search != 0) {
      break;
    }
  }

  result.score = (best_score == INT_MIN) ? evaluate_board(brd) : best_score;
  result.best_move = best_move;
  build_result_pv(&result, best_move, &best_child);
  move_list_free(&move_list);

  /* Store to transposition table: encode best_move compactly */
  if (result.best_move.from_row != -1) {
    int from_idx =
        (result.best_move.from_row * BOARD_SIZE) + result.best_move.from_col;
    int to_idx =
        (result.best_move.to_row * BOARD_SIZE) + result.best_move.to_col;
    tt_store(tt_key, depth, result.score, TT_EXACT, from_idx, to_idx);
  } else {
    tt_store(tt_key, depth, result.score, TT_EXACT, 0, 0);
  }

  return result;
}
