/* @(#)copy_into_engine_board_test.c - Test copying a local Board into globals
 *
 * Validates that the compatibility helper which copies a local Board into the
 * engine-global `engine_board` produces the expected result.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "test_decls.h"
#include <stdio.h>

int run_copy_into_engine_board_test(void) {
  Board test_board;
  board_init(&test_board);
  /* Make a small change */
  test_board.squares[4][4] = WHITE_QUEEN;
  test_board.current_player = BLACK;
  test_board.castling_rights = 0;
  test_board.en_passant_sq = EP_NONE;

  /* Copy the test Board into the canonical `engine_board` to validate
   * board_copy behavior. */
  board_copy(&engine_board, &test_board);

  if (engine_board.squares[4][4] != WHITE_QUEEN) {
    return 1;
  }
  if (engine_board.current_player != BLACK) {
    return 2;
  }
  if (engine_board.castling_rights != 0) {
    return 3;
  }
  if (engine_board.en_passant_sq != EP_NONE) {
    return 4;
  }
  return 0;
}
