/* @(#)search.c - Search and pruning algorithms
 *
 * search.c implements the engine's move selection algorithms, including
 * iterative deepening and alpha-beta/negamax search. It coordinates move
 * generation, evaluation and time control to produce a best-move choice
 * given a Board position.
 *
 * Copyright (C) 2025 John
 */
#include "search.h"
#include "board.h"
#include "movegen.h"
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
Move find_best_move(Board *root_board, int depth) {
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
    nodes_searched = 0;
    /* Make a temporary board copy for this depth search so we can safely
     * operate without changing the caller's Board. alphabeta expects the
     * active board pointer to be set to the board passed in for move gen
     * and other helpers; we will set it temporarily inside alphabeta.
     */
    Board search_board;
    board_copy(&search_board, root_board);
    SearchResult res = alphabeta(&search_board, depth_iter, INT_MIN, INT_MAX);
    if (res.best_move.from_row != -1) {
      best = res.best_move;
    } else {
      /* No best move returned from alphabeta. This can happen if move
       * generation failed due to allocation. Try a safe fallback: generate
       * moves at the root for this depth and pick the first available move
       * so we still return a legal move when possible. */
      MoveList fallml;
      move_list_init(&fallml);
      if (moves(&search_board, &fallml)) {
        if (fallml.count > 0) {
          best = fallml.moves[0];
        }
      }
      move_list_free(&fallml);
    }

    /* Build PV string */
    char pvbuf[PVBUF_SIZE] = {0};
    char tmpstr[TMPSTR_SIZE];
    size_t pvpos = 0;
    for (int i = 0; i < res.pv_length; i++) {
      Move pv_move = res.pv[i];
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
      if (pvpos + (size_t)nbytes + 2 >= PVBUF_SIZE) {
        break;
      }
      memcpy(pvbuf + pvpos, tmpstr, (size_t)nbytes);
      pvpos += (size_t)nbytes;
      if (i < res.pv_length - 1) {
        pvbuf[pvpos++] = ' ';
      }
      pvbuf[pvpos] = '\0';
    }

    /* Report info: depth, nodes, score, pv */
    printf("info depth %d nodes %ld score %d pv %s\n", depth_iter,
           nodes_searched, res.score, pvbuf);
    fflush(stdout);

    if (stop_search) {
      break;
    }
  }
  return best;
}
