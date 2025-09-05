/* @(#)board_copy_to_globals_test.c - Test: copy board into engine globals
 *
 * Exercises the board_copy_into_globals helper (compatibility shim) to
 * ensure a locally-built Board can be copied into the global `engine_board`
 * used by legacy code paths. Keeps test small and focused.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include <stdio.h>

int run_board_copy_to_globals_test(void) {
  Board test_board;
  board_init(&test_board);
  /* Make a small change */
  test_board.squares[4][4] = WHITE_QUEEN;
  test_board.current_player = BLACK;
  test_board.castling_rights = 0;
  test_board.en_passant_sq = EP_NONE;

  /* Copy the test Board into the canonical `engine_board` to validate
   * board_copy behavior. The function name preserves historical test
   * linkage but the implementation uses `board_copy(&engine_board,
   * &test_board)`. */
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
