/**
 * @file search.c
 * @brief Search and pruning algorithms
 *
 * search.c implements the engine's move selection algorithms, including
 * iterative deepening and alpha-beta/negamax search. It coordinates move
 * generation, evaluation and time control to produce a best-move choice
 * given a Board position.
 *
 * @copyright Copyright (C) 2025 John Yancey
 */
#include "search.h"
#include "board.h"
#include "log.h"
#include "movegen.h"
#include "search_helpers.h"
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

volatile long nodes_searched = 0;
extern volatile int stop_search;
#/** Local constants to avoid magic numbers in this file */
#define PVBUF_SIZE 256
#define TMPSTR_SIZE 32
/* Frequency (in nodes) for emitting a sparse progress report. */
#define NODE_PROGRESS_REPORT_INTERVAL 10000

/** Forward declaration for internal helper used before its definition. */
static void evaluate_root_moves(Board *working, const MoveList *out_ml,
                                SearchResult *res);
/** File-scope helper for the common early-exit checks used by alphabeta.
 * Kept static to limit visibility to this translation unit. */
static int handle_pre_search_checks(Board *board_ptr, int depth_val,
                                    SearchResult *result_ptr) {
  result_ptr->depth = depth_val;
  result_ptr->pv_length = 0;
  result_ptr->score = INT_MIN;
  result_ptr->best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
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
  if (stop_search) {
    result_ptr->score = evaluate_board(board_ptr);
    return 1;
  }
  return 0;
}
/** Helper: print sparse progress reports */
static void print_sparse_progress(int depth, int alpha, int beta) {
  log_message("Sparse progress: nodes %ld depth %d alpha %d beta %d",
              nodes_searched, depth, alpha, beta);
}

/** Helper: evaluate a single move at depth-1 and update bests; returns 1 if
 * pruning occurred (beta<=alpha) and 0 otherwise. This extracts apply/recall
 * logic from the loop to reduce nesting in alphabeta. */
/* Move evaluation actions to allow the caller to know whether we pruned
 * or stopped due to an external request. */
enum MoveEvalAction {
  MOVE_ACTION_CONTINUE = 0,
  MOVE_ACTION_PRUNE = 1,
  MOVE_ACTION_STOP = 2
};

/** Evaluate a single move at depth-1 and update bests. Returns a
 * MoveEvalAction indicating whether the search should continue, was
 * pruned, or stopped early due to an external stop request. */
static enum MoveEvalAction
evaluate_move_and_maybe_prune(Board *brd, Move *move, int depth, int *alpha_ptr,
                              int beta, int *max_eval_ptr, Move *best_move,
                              SearchResult *best_result_child) {
  /** Check for external stop before expensive work */
  if (stop_search) {
    return MOVE_ACTION_STOP;
  }

  /** Apply move */
  board_make_move(brd, move);
  /* Avoid undefined behavior when negating INT_MIN. Perform negation in
   * a larger type and clamp if necessary. Also log if a child's score is
   * INT_MIN so we can trace odd states observed in GUI runs. */
  int neg_beta = (beta == INT_MIN) ? INT_MAX : -beta;
  int neg_alpha = (*alpha_ptr == INT_MIN) ? INT_MAX : -(*alpha_ptr);
  SearchResult sub_result = {0};
  sub_result.pv_length = 0;
  sub_result = alphabeta(brd, depth - 1, neg_beta, neg_alpha);
  long long sscore = (long long)sub_result.score;
  if (sscore == (long long)INT_MIN) {
    log_message("Move Eval: alphabeta returned INT_MIN for child node "
                "(depth=%d); treating as large negative",
                depth - 1);
    sscore = INT_MIN + 1; /* avoid overflow when negating */
  }
  long long neg_sscore = -sscore;
  if (neg_sscore > INT_MAX) {
    neg_sscore = INT_MAX;
  }
  if (neg_sscore < INT_MIN) {
    neg_sscore = INT_MIN;
  }
  int eval = (int)neg_sscore;
  board_unmake_move(brd, move);

  if (eval > *max_eval_ptr) {
    *max_eval_ptr = eval;
    *best_move = *move;
    *best_result_child = sub_result;
  }

  if (eval > *alpha_ptr) {
    *alpha_ptr = eval;
  }

  if (beta <= *alpha_ptr) {
    /** Log prune event */
    log_message(
        "Move Eval: Prune at depth=%d nodes=%ld alpha=%d beta=%d move=%c%c%c%c",
        depth, nodes_searched, *alpha_ptr, beta, 'a' + move->from_col,
        (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
        (char)('0' + (BOARD_SIZE - move->to_row)));
    return MOVE_ACTION_PRUNE;
  }
  return MOVE_ACTION_CONTINUE;
}

/** Helper: prepare moves for the node. Initializes move_list and handles
 * allocation failure and terminal-node detection (checkmate/stalemate).
 * Returns 1 on success (moves populated and search should continue), 0 if
 * caller should return early (result filled).
 */
static int prepare_moves(Board *brd, int depth, MoveList *move_list,
                         SearchResult *result, int alpha, int beta) {
  move_list_init(move_list);
  if (!moves(brd, move_list)) {
    result->score = evaluate_board(brd);
    return 0;
  }

  nodes_searched++;
  if (nodes_searched % NODE_PROGRESS_REPORT_INTERVAL == 0) {
    print_sparse_progress(depth, alpha, beta);
  }

  if (move_list->count == 0) {
    int king_row;
    int king_col;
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
  return 1;
}

/** Helper: iterate over moves in a node, evaluating each child and applying
 * pruning/stop checks. Returns 1 if the loop exited early due to an
 * external stop request, 0 otherwise. On return the supplied pointers are
 * updated with the best found values. This isolates loop control from the
 * rest of `alphabeta` to lower its cognitive complexity. */
static int evaluate_moves_loop(Board *brd, MoveList *move_list, int depth,
                               int *alpha_ptr, int beta, int *max_eval_ptr,
                               Move *best_move_ptr,
                               SearchResult *best_result_child_ptr) {
  for (int i = 0; i < move_list->count; i++) {
    enum MoveEvalAction action = evaluate_move_and_maybe_prune(
        brd, &move_list->moves[i], depth, alpha_ptr, beta, max_eval_ptr,
        best_move_ptr, best_result_child_ptr);
    if (action == MOVE_ACTION_STOP) {
      return 1; /* indicate we stopped early */
    }
    if (action == MOVE_ACTION_PRUNE) {
      break; /* pruning occurred, normal exit */
    }
  }
  return 0;
}

/** Helper: build principal variation in a SearchResult from a best move and
 * its child's PV. Extracted to reduce code duplication inside
 * `alphabeta`. */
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

/** Alpha-Beta search using the negamax framework. The score is always from
 * the perspective of the current player. */
SearchResult alphabeta(Board *brd, int depth, int alpha, int beta) {
  /* Zero-initialize to avoid uninitialized pv_length and pv entries which
   * previously led to garbage being printed in UCI PV lines. */
  SearchResult result = {0};
  result.depth = depth;
  result.score = INT_MIN;
  result.pv_length = 0;
  result.best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};

  /** Perform early checks (NULL board, depth==0, external stop). See
   * handle_pre_search_checks defined at file scope. If the helper returns
   * non-zero it indicates an early return is required and `result` has
   * been populated accordingly. */
  if (handle_pre_search_checks(brd, depth, &result)) {
    log_message("alphabeta early-return depth=%d score=%d pv_length=%d", depth,
                result.score, result.pv_length);
    return result;
  }

  /** Generate moves for this board using the board-aware `moves()` API */
  MoveList move_list;
  if (!prepare_moves(brd, depth, &move_list, &result, alpha, beta)) {
    return result;
  }

  int max_eval = INT_MIN;
  Move best_move = move_list.moves[0]; /* Default to first move */
  SearchResult best_result_child = {0};
  best_result_child.pv_length = 0;

  /** Evaluate child moves in a separated helper to keep this function
   * concise and easier to lint. If we stopped early due to an external
   * request, return a conservative result. */
  if (evaluate_moves_loop(brd, &move_list, depth, &alpha, beta, &max_eval,
                          &best_move, &best_result_child)) {
    result.score = max_eval == INT_MIN ? evaluate_board(brd) : max_eval;
    result.best_move = best_move;
    log_message("alphabeta stopping early depth=%d score=%d pv_length=%d",
                depth, result.score, result.pv_length);
    move_list_free(&move_list);
    return result;
  }

  result.best_move = best_move;
  /* Ensure result.score is set from the evaluated children. If no child
   * updated max_eval (remains INT_MIN), fall back to a static evaluation
   * so callers don't see the INT_MIN sentinel. */
  result.score = (max_eval == INT_MIN) ? evaluate_board(brd) : max_eval;
  build_result_pv(&result, best_move, &best_result_child);
  move_list_free(&move_list);
  log_message("alphabeta return depth=%d score=%d pv_length=%d "
              "best_move_from=%d best_move_to=%d",
              depth, result.score, result.pv_length, result.best_move.from_row,
              result.best_move.to_row);
  return result;
}

/** Find the best move using advanced search */
/** Helper: check if a move (in UCI notation) appears in a space-separated
 * list of allowed moves. Returns 1 if allowed or if `searchmoves` is NULL.
 */

/** Collect root moves, filter them by `searchmoves` if provided, and return
 * a MoveList owned by the caller. Returns 1 on success, 0 on failure.
 */

/** Perform search at a single depth. This abstracts the root-level
 * 'searchmoves' handling and returns a SearchResult for that depth.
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
      res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
    }
  } else {
    res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
  }
  log_message("search_at_depth depth_iter=%d returning score=%d pv_length=%d",
              depth_iter, res.score, res.pv_length);
  return res;
}

/** Build a space-separated PV string from a SearchResult into pvbuf. */

/** Fallback: pick first legal move at root if search failed to return a move.
 */
/** Helper implementations (searchmoves_allows, collect_and_filter_root_moves,
 * build_pv_string, fallback_select_move) moved to
 * `src/search_helpers.c` and declared in `inc/search_helpers.h`.
 */

/** Evaluate filtered root moves (in out_ml) by performing a shallow search
 * (calling alphabeta on each candidate) and populate `res` with the best
 * result. Caller should have applied/undone moves on a separate working
 * board when calling alphabeta; this function will make/unmake moves on the
 * provided board.
 */
static void evaluate_root_moves(Board *working, const MoveList *out_ml,
                                SearchResult *res) {
  int best_eval = INT_MIN;
  Move best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
  /* Iterate candidate moves and choose best via shallow search */
  for (int root_index = 0; root_index < out_ml->count; root_index++) {
    board_make_move(working, &out_ml->moves[root_index]);
    SearchResult sub = {0};
    sub.pv_length = 0;
    sub = alphabeta(working, /* depth-1 */ 0, INT_MIN, INT_MAX);
    int eval = (sub.score == INT_MIN) ? INT_MIN : -sub.score;
    board_unmake_move(working, &out_ml->moves[root_index]);
    if (eval > best_eval) {
      best_eval = eval;
      best_move = out_ml->moves[root_index];
      res->pv_length = 0;
      if (best_move.from_row != -1) {
        res->pv[0] = best_move;
        res->pv_length = 1;
      }
    }
  }
  res->score = best_eval;
  log_message("evaluate_root_moves result score=%d pv_length=%d "
              "best_move_from=%d best_move_to=%d",
              res->score, res->pv_length, res->best_move.from_row,
              res->best_move.to_row);
  res->best_move = best_move;
}

Move find_best_move(const Board *root_board, int depth,
                    const SearchOptions *opts) {
  /* Iterative deepening: perform increasing depth searches so we can report
   * intermediate best moves and be responsive to stop_search. */
  /* use the file-scope stop_search and nodes_searched */
  /* Defensive: avoid dereferencing root_board in initializer. If caller
   * passes NULL, return a default invalid move. */
  Move best = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
  if (!root_board) {
    return best;
  }
  /* populate board-dependent fields */
  best.prev_castling_rights = root_board->castling_rights;
  best.prev_en_passant_sq = root_board->en_passant_sq;

  for (int depth_iter = 1; depth_iter <= depth; depth_iter++) {
    log_message("Find Best: starting iterative deepening at depth_iter=%d",
                depth_iter);
    /* Delegate iterative deepening and reporting to helper to keep this
     * function small and easier to lint. The helper will update `best` when
     * it finds a legal move. */
    nodes_searched = 0;
    Board search_board;
    board_copy(&search_board, root_board);
    SearchResult res = {0};
    res.pv_length = 0;
    res = search_at_depth(&search_board, depth_iter, opts);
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
    /* Defensive debug: log pv_length and first few PV move raw values to
     * detect uninitialized or corrupted pv arrays that could produce
     * garbled strings or sentinel scores. */
    log_message("Find Best: res.score=%d res.pv_length=%d first_pv0_from=%d "
                "first_pv0_to=%d",
                res.score, res.pv_length,
                (res.pv_length > 0 ? res.pv[0].from_row : -1),
                (res.pv_length > 0 ? res.pv[0].to_row : -1));
    /* Only emit the 'pv' token when we have at least one PV move to report.
     * Emitting `pv ` with no moves confuses some GUIs (they report "No moves
     * found"). */
    if (pvbuf[0] != '\0') {
      uci_emit("info depth %d nodes %ld score %d pv %s", depth_iter,
               nodes_searched, res.score, pvbuf);
    } else {
      uci_emit("info depth %d nodes %ld score %d", depth_iter, nodes_searched,
               res.score);
    }
    log_message("Find Best: depth %d result: nodes=%ld score=%d pv=%s",
                depth_iter, nodes_searched, res.score, pvbuf);
    if (stop_search) {
      log_message("Find Best: stopping iterative deepening early at "
                  "depth_iter=%d due to "
                  "stop_search",
                  depth_iter);
      break;
    }
  }
  log_message("Find Best: returning move from (%d,%d) to (%d,%d)",
              best.from_row, best.from_col, best.to_row, best.to_col);
  return best;
}
