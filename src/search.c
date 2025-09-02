/* @(#)search.c - Search and pruning algorithms
 *
 * search.c implements the engine's move selection algorithms, including
 * iterative deepening and alpha-beta/negamax search. It coordinates move
 * generation, evaluation and time control to produce a best-move choice
 * given a Board position.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "search.h"
#include "board.h"
#include "movegen.h"
#include "log.h"
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

volatile long nodes_searched = 0;
extern volatile int stop_search;
/* Local constants to avoid magic numbers in this file */
#define PVBUF_SIZE 256
#define TMPSTR_SIZE 32
/* Frequency (in nodes) for emitting a sparse progress report. */
#define NODE_PROGRESS_REPORT_INTERVAL 10000

/* Forward declaration for internal helper used before its definition. */
static void evaluate_root_moves(Board *working, MoveList *out_ml, int depth,
                                SearchResult *res);

/* Alpha-Beta search using the negamax framework. The score is always from
 * the perspective of the current player. */
SearchResult alphabeta(Board *brd, int depth, int alpha, int beta) {
  SearchResult result;
  result.depth = depth;
  result.score = INT_MIN;
  /* Defensive: avoid dereferencing brd in initializer in case a caller
   * mistakenly passes NULL. Fill with safe defaults and set fields later
   * when brd is known-good. */
  result.best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};

  if (!brd) {
    /* Invalid input: return conservative default result */
    result.score = 0;
    return result;
  }
  /* Now that brd is valid, update any fields that depend on it */
  result.best_move.prev_castling_rights = brd->castling_rights;
  result.best_move.prev_en_passant_sq = brd->en_passant_sq;

  /* Base case: evaluate position */
  if (depth == 0) {
    /* Evaluate the provided Board directly */
    result.score = evaluate_board(brd);
    return result;
  }

  /* Check for external stop request */
  if (stop_search) {
    result.score = evaluate_board(brd);
    return result;
  }

  /* Generate moves for this board using the board-aware `moves()` API */
  MoveList move_list;
  move_list_init(&move_list);
  if (!moves(brd, &move_list)) {
    /* Allocation failure while generating moves: return conservative eval */
    result.score = evaluate_board(brd);
    move_list_free(&move_list);
    return result;
  }
  /* Account for the node we just entered */
  nodes_searched++;

  /* Periodic progress report to help UCI controllers / logs observe search
   * progress. Keep reporting sparse to avoid overwhelming output. */
  if (nodes_searched % NODE_PROGRESS_REPORT_INTERVAL == 0) {
    /* small helper to keep alphabeta core short */
  printf("info nodes %ld depth %d alpha %d beta %d\n", nodes_searched, depth,
       alpha, beta);
    fflush(stdout);
  }

  /* Handle terminal nodes (checkmate or stalemate) */
  if (move_list.count == 0) {
    /* Check if the king is in check to distinguish checkmate from stalemate. */
    int king_row;
    int king_col;
    if (find_king_position_board(brd, brd->current_player, &king_row,
                                 &king_col) &&
        is_square_attacked_board(brd, king_row, king_col,
                                 (brd->current_player == WHITE) ? BLACK
                                                                : WHITE)) {
      /* Checkmate: use KING_VALUE from board.h so the constant is sourced
       * centrally; add depth to prefer shorter mates. */
      result.score = -KING_VALUE - depth;
    } else {
      /* Stalemate */
      result.score = 0;
    }
    move_list_free(&move_list);
    return result;
  }

  int max_eval = INT_MIN;
  Move best_move = move_list.moves[0]; /* Default to first move */
  SearchResult best_result_child = {0};

  for (int i = 0; i < move_list.count; i++) {
    /* Check for external stop request periodically */
    if (stop_search) {
      /* Return a conservative evaluation so the caller can pick a move */
      result.score = max_eval == INT_MIN ? evaluate_board(brd) : max_eval;
      result.best_move = best_move;
      move_list_free(&move_list);
      return result;
    }

    /* Apply move to the board copy using board_make_move/unmake_move */
    board_make_move(brd, &move_list.moves[i]);
    /* Recursive call for the other player. The returned score is from their
     * perspective, so we negate it to get it back to our perspective.
     */
    SearchResult sub_result = alphabeta(brd, depth - 1, -beta, -alpha);
    int eval = -sub_result.score;
    board_unmake_move(brd, &move_list.moves[i]);

    if (eval > max_eval) {
      max_eval = eval;
      best_move = move_list.moves[i];
      best_result_child = sub_result;
    }

    alpha = (alpha > eval) ? alpha : eval;
    if (beta <= alpha) {
      /* small helper output for prune events */
      printf("info prune depth %d nodes %ld alpha %d beta %d move %c%c%c%c\n",
        depth, nodes_searched, alpha, beta,
        'a' + move_list.moves[i].from_col,
        (char)('0' + (BOARD_SIZE - move_list.moves[i].from_row)),
        'a' + move_list.moves[i].to_col,
        (char)('0' + (BOARD_SIZE - move_list.moves[i].to_row)));
      /* Also emit a structured log for easier debugging */
      log_message("Prune at depth=%d nodes=%ld alpha=%d beta=%d move=%c%c%c%c",
        depth, nodes_searched, alpha, beta,
        'a' + move_list.moves[i].from_col,
        (char)('0' + (BOARD_SIZE - move_list.moves[i].from_row)),
        'a' + move_list.moves[i].to_col,
        (char)('0' + (BOARD_SIZE - move_list.moves[i].to_row)));
      fflush(stdout);
      break; /* Alpha-beta pruning */
    }
  }

  result.score = max_eval;
  result.best_move = best_move;
  /* Build PV: current best move followed by child's PV */
  result.pv_length = 0;
  if (best_move.from_row != -1) {
    result.pv[0] = best_move;
    result.pv_length = 1;
    if (best_result_child.pv_length > 0) {
      int copy_len = best_result_child.pv_length;
      for (int k = 0; k < copy_len; k++) {
        if (result.pv_length <
            (int)(sizeof(result.pv) / sizeof(result.pv[0]))) {
          result.pv[result.pv_length++] = best_result_child.pv[k];
        }
      }
    }
  }
  move_list_free(&move_list);
  return result;
}

/* Find the best move using advanced search */
/* Helper: check if a move (in UCI notation) appears in a space-separated
 * list of allowed moves. Returns 1 if allowed or if `searchmoves` is NULL.
 */
static int searchmoves_allows(const char *searchmoves, const Move *move) {
  if (!searchmoves || searchmoves[0] == '\0') {
    return 1;
  }
  /* Local buffer size for UCI move strings e.g. "e2e4" plus NUL */
  enum { UCI_MOVE_BUFSZ = 8 };
  char buf[UCI_MOVE_BUFSZ];
  int num_chars =
      snprintf(buf, sizeof(buf), "%c%c%c%c", 'a' + move->from_col,
               (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
               (char)('0' + (BOARD_SIZE - move->to_row)));
  if (num_chars <= 0) {
    return 0;
  }
  const char *ptr = searchmoves;
  size_t len = (size_t)num_chars;
  while (*ptr) {
    while (*ptr == ' ') {
      ptr++;
    }
    if (*ptr == '\0') {
      break;
    }
    const char *start = ptr;
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
    size_t toklen = (size_t)(ptr - start);
    if (toklen == len && strncmp(start, buf, len) == 0) {
      return 1;
    }
    if (*ptr == ' ') {
      ptr++;
    }
  }
  return 0;
}

/* Collect root moves, filter them by `searchmoves` if provided, and return
 * a MoveList owned by the caller. Returns 1 on success, 0 on failure.
 */
static int collect_and_filter_root_moves(Board *board, const char *searchmoves,
                                         MoveList *out_ml) {
  move_list_init(out_ml);
  if (!moves(board, out_ml)) {
    return 0;
  }
  if (!searchmoves || searchmoves[0] == '\0') {
    return 1;
  }
  int write_idx = 0;
  for (int i = 0; i < out_ml->count; i++) {
    if (searchmoves_allows(searchmoves, &out_ml->moves[i])) {
      out_ml->moves[write_idx++] = out_ml->moves[i];
    }
  }
  out_ml->count = write_idx;
  return 1;
}

/* Perform search at a single depth. This abstracts the root-level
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
      evaluate_root_moves(search_board, &root_ml, depth_iter, &res);
      move_list_free(&root_ml);
    } else {
      res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
    }
  } else {
    res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
  }
  return res;
}

/* Build a space-separated PV string from a SearchResult into pvbuf. */
static void build_pv_string(const SearchResult *res, char *pvbuf,
                            size_t pvbufsz) {
  if (!res || !pvbuf || pvbufsz == 0) {
    return;
  }
  size_t pvpos = 0;
  pvbuf[0] = '\0';
  char tmpstr[TMPSTR_SIZE];
  for (int i = 0; i < res->pv_length; i++) {
    Move pv_move = res->pv[i];
    if (pv_move.from_row == -1) {
      break;
    }
    int nbytes = snprintf(
        tmpstr, sizeof(tmpstr), "%c%c%c%c", 'a' + pv_move.from_col,
        (char)('0' + (BOARD_SIZE - pv_move.from_row)), 'a' + pv_move.to_col,
        (char)('0' + (BOARD_SIZE - pv_move.to_row)));
    if (nbytes <= 0) {
      continue;
    }
    if (pvpos + (size_t)nbytes + 2 >= pvbufsz) {
      break;
    }
    memcpy(pvbuf + pvpos, tmpstr, (size_t)nbytes);
    pvpos += (size_t)nbytes;
    if (i < res->pv_length - 1) {
      pvbuf[pvpos++] = ' ';
    }
    pvbuf[pvpos] = '\0';
  }
}

/* Fallback: pick first legal move at root if search failed to return a move. */
static Move fallback_select_move(Board *search_board) {
  Move fallback = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
  MoveList move_list_local;
  move_list_init(&move_list_local);
  if (moves(search_board, &move_list_local)) {
    if (move_list_local.count > 0) {
      fallback = move_list_local.moves[0];
    }
  }
  move_list_free(&move_list_local);
  return fallback;
}

/* Evaluate filtered root moves (in out_ml) by performing a shallow search
 * (calling alphabeta on each candidate) and populate `res` with the best
 * result. Caller should have applied/undone moves on a separate working
 * board when calling alphabeta; this function will make/unmake moves on the
 * provided board.
 */
static void evaluate_root_moves(Board *working, MoveList *out_ml, int depth,
                                SearchResult *res) {
  int best_eval = INT_MIN;
  Move best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
  for (int root_index = 0; root_index < out_ml->count; root_index++) {
    board_make_move(working, &out_ml->moves[root_index]);
    SearchResult sub = alphabeta(working, depth - 1, INT_MIN, INT_MAX);
    int eval = -sub.score;
    board_unmake_move(working, &out_ml->moves[root_index]);
    if (eval > best_eval) {
      best_eval = eval;
      best_move = out_ml->moves[root_index];
      /* copy PV from sub into res (minimal) */
      res->pv_length = 0;
      if (best_move.from_row != -1) {
        res->pv[0] = best_move;
        res->pv_length = 1;
      }
    }
  }
  res->score = best_eval;
  res->best_move = best_move;
}

Move find_best_move(Board *root_board, int depth, const SearchOptions *opts) {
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
  log_message("Starting iterative deepening at depth_iter=%d", depth_iter);
    /* Delegate iterative deepening and reporting to helper to keep this
     * function small and easier to lint. The helper will update `best` when
     * it finds a legal move. */
    nodes_searched = 0;
    Board search_board;
    board_copy(&search_board, root_board);
    SearchResult res = search_at_depth(&search_board, depth_iter, opts);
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
  printf("info depth %d nodes %ld score %d pv %s\n", depth_iter,
       nodes_searched, res.score, pvbuf);
  log_message("Depth %d result: nodes=%ld score=%d pv=%s", depth_iter,
        nodes_searched, res.score, pvbuf);
    fflush(stdout);
    if (stop_search) {
    log_message("Stopping iterative deepening early at depth_iter=%d due to stop_search", depth_iter);
      break;
    }
  }
  log_message("find_best_move returning move from (%d,%d) to (%d,%d)", best.from_row,
        best.from_col, best.to_row, best.to_col);
  return best;
}
