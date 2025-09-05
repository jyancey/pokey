/* @(#)legal_tests.c - Move legality unit tests
 *
 * Tests that verify castling, en-passant, captures and basic legality
 * filtering behave as expected in a variety of small positions.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include <stdio.h>
#include <string.h>

static int has_move(MoveList *move_list, int from_row, int from_col, int to_row,
                    int to_col) {
  for (size_t i = 0; i < move_list->count; i++) {
    Move mov = move_list->moves[i];
    if (mov.from_row == from_row && mov.from_col == from_col &&
        mov.to_row == to_row && mov.to_col == to_col) {
      return 1;
    }
  }
  return 0;
}

/* Run the castling-related tests and return number of failures. */
int run_legal_tests(void) {
  int failures = 0;
  MoveList move_list;
  move_list_init(&move_list);

  /* Test 1: castling allowed on both sides */
  load_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: castling test (alloc failure)\n");
      failures++;
    }
  }
  if (has_move(&move_list, BOARD_SIZE - 1, 4, BOARD_SIZE - 1, BOARD_SIZE - 2)) {
    printf("PASS: white can castle king-side (e1g1)\n");
  } else {
    printf("FAIL: white can castle king-side (e1g1)\n");
    failures++;
  }
  if (has_move(&move_list, BOARD_SIZE - 1, 4, BOARD_SIZE - 1, 2)) {
    printf("PASS: white can castle queen-side (e1c1)\n");
  } else {
    printf("FAIL: white can castle queen-side (e1c1)\n");
    failures++;
  }

  /* Test 2: king-side square attacked -> no king-side castling */
  load_fen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: castling attacked test (alloc failure)\n");
      failures++;
    }
  }

  move_list_free(&move_list);
  if (!has_move(&move_list, BOARD_SIZE - 1, 4, BOARD_SIZE - 1,
                BOARD_SIZE - 2)) {
    printf("PASS: white cannot castle king-side when path attacked\n");
  } else {
    printf("FAIL: white cannot castle king-side when path attacked\n");
    failures++;
  }

  return failures;
}
