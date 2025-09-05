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
#include <stdio.h>

int run_make_unmake_tests(void) {
  int failures = 0;

  /* 1) Castling (white kingside) */
  Board b;
  board_from_fen(&b,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move mov = {.from_row = BOARD_SIZE - 1,
              .from_col = 4,
              .to_row = BOARD_SIZE - 1,
              .to_col = BOARD_SIZE - 2,
              .piece = WHITE_KING,
              .captured_piece = EMPTY,
              .promotion = 0};
  board_make_move(&b, &mov);
  if (b.squares[7][6] != WHITE_KING || b.squares[7][5] != WHITE_ROOK ||
      b.squares[7][4] != EMPTY || b.squares[7][7] != EMPTY) {
    printf("FAIL: castling make did not move pieces as expected\n");
    failures++;
  }
  board_unmake_move(&b, &mov);
  if (b.squares[7][4] != WHITE_KING || b.squares[7][7] != WHITE_ROOK) {
    printf("FAIL: castling unmake did not restore pieces\n");
    failures++;
  }
  if (failures == 0) {
    printf("PASS: castling make/unmake\n");
  }

  /* 2) En-passant capture */
  board_from_fen(&b, "3r4/8/8/3pP3/8/8/3K4 w - d6 0 1");
  /* White pawn e5 (row 3, col 4) captures d6 (row 2, col 3) en-passant */
  Move ep_move = {.from_row = 3,
                  .from_col = 4,
                  .to_row = 2,
                  .to_col = 3,
                  .piece = WHITE_PAWN,
                  .captured_piece = BLACK_PAWN,
                  .promotion = 0};
  board_make_move(&b, &ep_move);
  /* Captured pawn should be removed from the pawn's original row (from_row) at
   * to_col */
  if (b.squares[3][3] != EMPTY) {
    printf("FAIL: en-passant capture did not remove captured pawn\n");
    failures++;
  }
  board_unmake_move(&b, &ep_move);
  if (b.squares[3][3] == EMPTY) {
    printf("FAIL: en-passant unmake did not restore captured pawn\n");
    failures++;
  }
  if (failures == 0) {
    printf("PASS: en-passant make/unmake\n");
  }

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
  if (b.squares[0][BOARD_SIZE - 1] != WHITE_QUEEN ||
      b.squares[1][BOARD_SIZE - 1] != EMPTY) {
    printf("FAIL: promotion make did not produce queen or clear pawn square\n");
    failures++;
  }
  board_unmake_move(&b, &promo);
  if (b.squares[1][BOARD_SIZE - 1] != WHITE_PAWN) {
    printf("FAIL: promotion unmake did not restore pawn\n");
    failures++;
  }
  if (failures == 0) {
    printf("PASS: promotion make/unmake\n");
  }

  return failures;
}
