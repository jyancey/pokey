/* @(#)board_tests.c - Board unit tests
 *
 * Unit tests for board initialization, piece placement, and basic board
 * operations. These tests validate the board representation and helper
 * functions used throughout the engine.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "test_decls.h"
#include <stdio.h>
#include <string.h>

int run_board_tests(void) {
  Board b;
  const char *startfen =
      "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  if (board_from_fen(&b, startfen) != 0) {
    printf("board_from_fen failed for startpos\n");
    return 1;
  }

  /* Basic checks: kings present in starting squares */
  int row;
  int col;
  if (!find_king_position_board(&b, WHITE, &row, &col) || row != 7 ||
      col != 4) {
    printf("White king not in expected square after FEN parse: %d,%d\n", row,
           col);
    return 2;
  }
  if (!find_king_position_board(&b, BLACK, &row, &col) || row != 0 ||
      col != 4) {
    printf("Black king not in expected square after FEN parse: %d,%d\n", row,
           col);
    return 3;
  }

  /* Test board_copy */
  Board b2;
  board_copy(&b2, &b);
  /* Ensure squares match */
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      if (b.squares[r][c] != b2.squares[r][c]) {
        printf("board_copy mismatch at %d,%d\n", r, c);
        return 4;
      }
    }
  }

  /* Modify b2 and ensure b isn't changed */
  b2.squares[6][0] = EMPTY; /* remove a pawn in copy */
  if (b.squares[6][0] == EMPTY) {
    printf("board_copy appears to share storage with source\n");
    return 5;
  }

  printf("board_tests: OK\n");
  return 0;
}
