/* @(#)precise_tests.c - Precise tests for special chess rules and scenarios
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include <stdio.h>

static int has_move_with_promo(MoveList *move_list, int from_row, int from_col,
                               int to_row, int to_col, int promo_type) {
  for (size_t i = 0; i < move_list->count; i++) {
    Move move_item = move_list->moves[i];
    if (move_item.from_row == from_row && move_item.from_col == from_col &&
        move_item.to_row == to_row && move_item.to_col == to_col &&
        move_item.promotion == promo_type) {
      return 1;
    }
  }
  return 0;
}

static int has_move(MoveList *move_list, int from_row, int from_col, int to_row,
                    int to_col) {
  for (size_t i = 0; i < move_list->count; i++) {
    Move move_item = move_list->moves[i];
    if (move_item.from_row == from_row && move_item.from_col == from_col &&
        move_item.to_row == to_row && move_item.to_col == to_col) {
      return 1;
    }
  }
  return 0;
}

int run_precise_tests(void) {
  int failures = 0;
  MoveList move_list;
  move_list_init(&move_list);

  /* Precise en-passant allowed case: white pawn e5 captures d5 en-passant
   * to d6. King positioned on d1; no rook on d-file to create a discovered
   * check.
   */
  load_fen("4k3/8/8/3pP3/8/8/3K4 w - d6 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: en-passant allowed (alloc failure)\n");
      failures++;
    }
  }
  if (has_move(&move_list, 3, 4, 2, 3)) {
    printf("PASS: en-passant allowed (e5xd6)\n");
  } else {
    printf("FAIL: en-passant allowed (e5xd6)\n");
    failures++;
  }

  /* Precise promotion: white pawn on a7 -> a8 promotions (Q,R,B,N) */
  load_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: promotion types test (alloc failure)\n");
      failures++;
    }
  }
  int got_q = has_move_with_promo(&move_list, 1, 0, 0, 0, QUEEN);
  int got_r = has_move_with_promo(&move_list, 1, 0, 0, 0, ROOK);
  int got_b = has_move_with_promo(&move_list, 1, 0, 0, 0, BISHOP);
  int got_n = has_move_with_promo(&move_list, 1, 0, 0, 0, KNIGHT);
  if (got_q && got_r && got_b && got_n) {
    printf("PASS: promotion types Q/R/B/N generated\n");
  } else {
    printf("FAIL: missing promotion types (Q=%d R=%d B=%d N=%d)\n", got_q,
           got_r, got_b, got_n);
    failures++;
  }

  /* Precise promotion capture: pawn on b7 (1,1) captures a8 (0,0) and
   * promotes
   */
  load_fen("r7/1P6/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: promotion-capture to queen (alloc failure)\n");
      failures++;
    }
  }
  if (has_move_with_promo(&move_list, 1, 1, 0, 0, QUEEN)) {
    printf("PASS: promotion-capture to queen generated\n");
  } else {
    printf("FAIL: promotion-capture to queen not generated\n");
    failures++;
  }

  /* Pinned rook exact move absence: rook on e2 (6,4) should not be allowed
   * to move off-file to d2 (6,3) if pinned. */
  load_fen("4r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: pinned rook test (alloc failure)\n");
      failures++;
      if (!has_move(&move_list, BOARD_SIZE - 2, 4, BOARD_SIZE - 2, 3)) {
        printf("PASS: pinned rook move correctly absent\n");
      }
      move_list_free(&move_list);
      if (!has_move(&move_list, BOARD_SIZE - 2, 4, BOARD_SIZE - 2, 3)) {
        printf("PASS: pinned rook move correctly absent\n");
      } else {
        printf("FAIL: pinned rook move present when it should be illegal\n");
        failures++;
      }

      return failures;
    }
  }

  move_list_free(&move_list);

  return failures;
}
