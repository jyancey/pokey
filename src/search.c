/* @(#)search.c - Alpha Beta Search and pruning algorithms
 *
 * Search implements the engine's move selection algorithms, including
 * iterative deepening and alpha-beta/negamax search. It coordinates move
 * generation, evaluation and time control to produce a best-move choice
 * given a Board position.
 *
 * Copyright (C) 2025 John Yancey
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

/* Local constants */
#define PVBUF_SIZE 256
#define TMPSTR_SIZE 32
#define NODE_PROGRESS_REPORT_INTERVAL 10000

volatile long nodes_searched = 0;
extern volatile int stop_search;

/**
 * @brief Move evaluation actions.
 */
enum MoveEvalAction {
  MOVE_ACTION_CONTINUE = 0,
  MOVE_ACTION_PRUNE = 1,
  MOVE_ACTION_STOP = 2
};

/**
 * @brief Print sparse progress reports during search.
 *
 * This function logs the current search progress, including the number of
 * nodes searched, the current search depth, and the alpha/beta bounds.
 *
 * @param depth The current search depth.
 * @param alpha The current alpha value.
 * @param beta The current beta value.
 */
static void print_sparse_progress(int depth, int alpha, int beta) {
  log_message("Sparse progress: nodes %ld depth %d alpha %d beta %d",
              nodes_searched, depth, alpha, beta);
}

/**
 * @brief Handle pre-search checks and initialize the search result.
 *
 * This function performs initial checks before starting the search,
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

/**
 * @brief Evaluate a single move and maybe prune the search.
 *
 * This function evaluates a move at a given depth and updates the
 * best move and evaluation score if the new move is better. It also
 * checks for pruning conditions and external stop requests.
 *
 * @param brd Pointer to the board state.
 * @param move Pointer to the move to evaluate.
 * @param depth The search depth.
 * @param alpha_ptr Pointer to the alpha value.
 * @param beta The beta value.
 * @param max_eval_ptr Pointer to the maximum evaluation score.
 * @param best_move Pointer to the best move found.
 * @param best_result_child Pointer to the best result for the child node.
 * @return A MoveEvalAction indicating the result of the evaluation.
 */
static enum MoveEvalAction
evaluate_move_and_maybe_prune(Board *brd, Move *move, int depth, int *alpha_ptr,
                              int beta, int *max_eval_ptr, Move *best_move,
                              SearchResult *best_result_child) {
  /** Check for external stop before expensive work */
  if (stop_search) {
    return MOVE_ACTION_STOP;
  }

  /* Apply move */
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

/**
 * @brief Prepare moves for the node.
 *
 * This function initializes the move list and handles allocation failure
 * and terminal-node detection (checkmate/stalemate). It returns 1 on
 * success (moves populated and search should continue), 0 if the caller
 * should return early (result filled).
 *
 * @param brd Pointer to the board state.
 * @param depth The search depth.
 * @param move_list Pointer to the move list to populate.
 * @param result Pointer to the search result to fill.
 * @param alpha The alpha value for the search.
 * @param beta The beta value for the search.
 * @return 1 on success, 0 if the caller should return early.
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

/**
 * @brief Evaluate moves in a loop.
 *
 * This function iterates over the moves in a move list, evaluating each
 * child node and applying pruning and stop checks. It returns 1 if the
 * loop exited early due to an external stop request, 0 otherwise. On
 * return, the supplied pointers are updated with the best found values.
 * This isolates loop control from the rest of `alphabeta` to lower its
 * cognitive complexity.
 *
 * @param brd Pointer to the board state.
 * @param move_list Pointer to the move list to evaluate.
 * @param depth The search depth.
 * @param alpha_ptr Pointer to the alpha value.
 * @param beta The beta value.
 * @param max_eval_ptr Pointer to the maximum evaluation score.
 * @param best_move_ptr Pointer to the best move found.
 * @param best_result_child_ptr Pointer to the best result for the child node.
 * @return 1 if the loop exited early, 0 otherwise.
 */
static int evaluate_moves_loop(Board *brd, MoveList *move_list, int depth,
                               int *alpha_ptr, int beta, int *max_eval_ptr,
                               Move *best_move_ptr,
                               SearchResult *best_result_child_ptr) {

  /* Iterate over all moves in the move list */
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

/**
 * @brief Build the principal variation (PV) for a search result.
 *
 * This function constructs the PV for a given search result by combining
 * the best move with the PV of its child node.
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
 *
 * This function iterates over the candidate moves in the provided move list
 * and evaluates each move using a shallow search (calling alphabeta on each
 * candidate). It populates the provided search result structure with the best
 * result found.
 *
 * @param working Pointer to the working board state.
 * @param out_ml Pointer to the move list containing candidate moves.
 * @param res Pointer to the search result structure to populate.
 */
static void evaluate_root_moves(Board *working, const MoveList *out_ml,
                                SearchResult *res) {

  int best_eval = INT_MIN;

  /* Initialize best move */
  Move best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};

  /* Iterate candidate moves and choose best via shallow search */
  for (int root_index = 0; root_index < out_ml->count; root_index++) {

    /* Make move */
    board_make_move(working, &out_ml->moves[root_index]);

    /* Initialize search result */
    SearchResult sub = {0};

    /* Defensive: avoid uninitialized pv_length */
    sub.pv_length = 0;

    /* Call alpha-beta */
    sub = alphabeta(working, 0, INT_MIN, INT_MAX);

    /* Negate for root perspective */
    int eval = (sub.score == INT_MIN) ? INT_MIN : -sub.score;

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
  log_message("Evaluate root Moves: result score=%d pv_length=%d "
              "best_move_from=%d best_move_to=%d",
              res->score, res->pv_length, res->best_move.from_row,
              res->best_move.to_row);

  res->best_move = best_move;
}

/**
 * @brief Search for the best move at a given depth.
 *
 * This function performs a search for the best move at a specific depth,
 * considering any search options provided.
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
      res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
    }
  } else {
    res = alphabeta(search_board, depth_iter, INT_MIN, INT_MAX);
  }
  log_message("Search Result: search_at_depth depth_iter=%d returning score=%d "
              "pv_length=%d",
              depth_iter, res.score, res.pv_length);

  return res;
}

/**
 * @brief Find the best move for a given position.
 *
 * This function searches for the best move using iterative deepening and
 * alpha-beta pruning.
 *
 * @param root_board The board position to search from.
 * @param depth The maximum search depth.
 * @param opts Search options to customize the search behavior.
 * @return The best move found.
 */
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
      uci_emit("info depth %d nodes %ld score cp %d pv %s", depth_iter,
               nodes_searched, res.score, pvbuf);
    } else {
      uci_emit("info depth %d nodes %ld score cp %d", depth_iter,
               nodes_searched, res.score);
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

/**
 * @brief Perform Alpha-Beta pruning search.
 *
 * This function implements the Alpha-Beta pruning algorithm to search for the
 * best move in a given board state.
 *
 * @param brd Pointer to the board state.
 * @param depth The search depth.
 * @param alpha The alpha value.
 * @param beta The beta value.
 * @return A SearchResult containing the best move and its evaluation score.
 */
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
    log_message("Alpha Beta: early-return depth=%d score=%d pv_length=%d",
                depth, result.score, result.pv_length);
    return result;
  }

  /* Generate moves for this board using the board-aware `moves()` API */
  MoveList move_list;
  if (!prepare_moves(brd, depth, &move_list, &result, alpha, beta)) {
    return result;
  }

  int max_eval = INT_MIN;
  Move best_move = move_list.moves[0]; /* Default to first move */
  SearchResult best_result_child = {0};
  best_result_child.pv_length = 0;

  /* Evaluate child moves in a separated helper to keep this function
   * concise and easier to lint. If we stopped early due to an external
   * request, return a conservative result. */
  if (evaluate_moves_loop(brd, &move_list, depth, &alpha, beta, &max_eval,
                          &best_move, &best_result_child)) {
    result.score = max_eval == INT_MIN ? evaluate_board(brd) : max_eval;
    result.best_move = best_move;
    log_message("Alpha Beta: stopping early depth=%d score=%d pv_length=%d",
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

  log_message("Alpha Beta: return depth=%d score=%d pv_length=%d "
              "best_move_from=%d best_move_to=%d",
              depth, result.score, result.pv_length, result.best_move.from_row,
              result.best_move.to_row);

  move_list_free(&move_list);
  return result;
}
