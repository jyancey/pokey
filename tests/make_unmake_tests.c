/* @(#)make_unmake_tests.c - Make/unmake move test
 *
 * Tests that exercise the make/unmake move logic to ensure the board state is
 * correctly modified and restored. Important for search correctness and
 * incremental state updates.
 *
 * Copyright (C) 2025 John
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "asserts.h"
#include <stdio.h>

int run_make_unmake_tests(void) {
  int failures = 0;

  /* 1) Castling (white kingside) */
  Board b;
  board_from_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move mov = {.from_row = BOARD_SIZE - 1,
              .from_col = 4,
              .to_row = BOARD_SIZE - 1,
              .to_col = BOARD_SIZE - 2,
              .piece = WHITE_KING,
              .captured_piece = EMPTY,
              .promotion = 0};
  board_make_move(&b, &mov);
  TEST_ASSERT(b.squares[7][6] == WHITE_KING && b.squares[7][5] == WHITE_ROOK &&
              b.squares[7][4] == EMPTY && b.squares[7][7] == EMPTY);
  board_unmake_move(&b, &mov);
  TEST_ASSERT(b.squares[7][4] == WHITE_KING && b.squares[7][7] == WHITE_ROOK);

  /* 2) En-passant capture */
  board_from_fen(&b, "3r4/8/8/3pP3/8/8/3K4 w - d6 0 1");
  Move ep_move = {.from_row = 3,
                  .from_col = 4,
                  .to_row = 2,
                  .to_col = 3,
                  .piece = WHITE_PAWN,
                  .captured_piece = BLACK_PAWN,
                  .promotion = 0};
  board_make_move(&b, &ep_move);
  TEST_ASSERT(b.squares[3][3] == EMPTY);
  board_unmake_move(&b, &ep_move);
  TEST_ASSERT(b.squares[3][3] != EMPTY);

  /* 3) Promotion (quiet) */
  board_from_fen(&b, "4k3/7P/8/8/8/8/8/4K3 w - - 0 1");
  Move promo = {.from_row = 1,
                .from_col = BOARD_SIZE - 1,
                .to_row = 0,
                .to_col = BOARD_SIZE - 1,
                .piece = WHITE_PAWN,
                .captured_piece = EMPTY,
                .promotion = QUEEN};
  board_make_move(&b, &promo);
  TEST_ASSERT(b.squares[0][BOARD_SIZE - 1] == WHITE_QUEEN &&
              b.squares[1][BOARD_SIZE - 1] == EMPTY);
  board_unmake_move(&b, &promo);
  TEST_ASSERT(b.squares[1][BOARD_SIZE - 1] == WHITE_PAWN);

  /* Example Theft-style property: board copy roundtrip. */
  /* Property function: copy engine_board, mutate with a single move and
   * ensure copy/unmake restore invariants. For demonstration we run a small
   * number of trials and rely on the vendored theft runner.
   */
#ifdef THEFT_H
  extern int make_unmake_property(void *arg, void *state);
  PROPERTY_TRIAL(make_unmake_property, NULL, 32);
#endif

  return failures;
}
