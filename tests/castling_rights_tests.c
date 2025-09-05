/* @(#)castling_rights_tests.c - Unit tests for castling-rights edge cases
 *
 * Tests focus on ensuring castling rights are updated correctly when kings
 * or rooks move, and when rooks are captured on their starting squares.
 */

#include "board.h"
#include "test_decls.h"
#include <stdio.h>

#define ROW_1 7
#define ROW_2 6
#define ROW_7 1
#define ROW_8 0
#define COL_A 0
#define COL_E 4
#define COL_F 5
#define COL_G 6
#define COL_H 7

int run_castling_rights_tests(void) {
  int failures = 0;
  Board test_board;

  /* 1) Moving white king should clear both white castling rights */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move move_kingside_castle = {.from_row = ROW_1,
                               .from_col = COL_E,
                               .to_row = ROW_1,
                               .to_col = COL_F,
                               .piece = WHITE_KING,
                               .captured_piece = EMPTY,
                               .promotion = 0};
  test_board.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN |
                               CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&test_board, &move_kingside_castle);
  if ((test_board.castling_rights & (CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN)) !=
      0) {
    printf("FAIL: moving white king did not clear white castling rights\n");
    failures++;
  } else {
    printf("PASS: moving white king clears both white castling rights\n");
  }
  board_unmake_move(&test_board, &move_kingside_castle);

  /* 2) Moving white rook from a1 should clear white queen-side right */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move move_king_forward = {.from_row = ROW_1,
                            .from_col = COL_A,
                            .to_row = ROW_2,
                            .to_col = COL_A,
                            .piece = WHITE_ROOK,
                            .captured_piece = EMPTY,
                            .promotion = 0};
  test_board.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN;
  board_make_move(&test_board, &move_king_forward);
  if (test_board.castling_rights & CASTLE_WHITE_QUEEN) {
    printf("FAIL: moving rook from a1 did not clear white queen-side castling "
           "right\n");
    failures++;
  } else {
    printf(
        "PASS: moving rook from a1 clears white queen-side castling right\n");
  }
  board_unmake_move(&test_board, &move_king_forward);

  /* 3) Capturing black rook on h8 should clear black king-side right */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  /* Place a white queen on g7's mirrored index (row 1, col 6) so it can capture
    h8 (row 0,col 7) in a single move for this state-only test. */
  test_board.squares[ROW_7][COL_G] = WHITE_QUEEN;
  Move move_white_queen = {.from_row = ROW_7,
                           .from_col = COL_G,
                           .to_row = ROW_8,
                           .to_col = COL_H,
                           .piece = WHITE_QUEEN,
                           .captured_piece = BLACK_ROOK,
                           .promotion = 0};
  test_board.castling_rights = CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&test_board, &move_white_queen);
  if (test_board.castling_rights & CASTLE_BLACK_KING) {
    printf("FAIL: capturing black rook on h8 did not clear black king-side "
           "castling right\n");
    failures++;
  } else {
    printf("PASS: capturing black rook on h8 clears black king-side castling "
           "right\n");
  }
  board_unmake_move(&test_board, &move_white_queen);

  return failures;
}
