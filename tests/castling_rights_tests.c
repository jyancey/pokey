/* castling_rights_tests.c - Unit tests for castling-rights edge cases
 *
 * Tests focus on ensuring castling rights are updated correctly when kings
 * or rooks move, and when rooks are captured on their starting squares.
 */

#include "board.h"
#include <stdio.h>

int run_castling_rights_tests(void) {
  int failures = 0;
  Board b;

  /* 1) Moving white king should clear both white castling rights */
  board_from_fen(&b,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move m1 = {.from_row = 7,
             .from_col = 4,
             .to_row = 7,
             .to_col = 5,
             .piece = WHITE_KING,
             .captured_piece = EMPTY,
             .promotion = 0};
  b.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN |
                      CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&b, &m1);
  if ((b.castling_rights & (CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN)) != 0) {
    printf("FAIL: moving white king did not clear white castling rights\n");
    failures++;
  } else {
    printf("PASS: moving white king clears both white castling rights\n");
  }
  board_unmake_move(&b, &m1);

  /* 2) Moving white rook from a1 should clear white queen-side right */
  board_from_fen(&b,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move m2 = {.from_row = 7,
             .from_col = 0,
             .to_row = 6,
             .to_col = 0,
             .piece = WHITE_ROOK,
             .captured_piece = EMPTY,
             .promotion = 0};
  b.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN;
  board_make_move(&b, &m2);
  if (b.castling_rights & CASTLE_WHITE_QUEEN) {
    printf("FAIL: moving rook from a1 did not clear white queen-side castling "
           "right\n");
    failures++;
  } else {
    printf(
        "PASS: moving rook from a1 clears white queen-side castling right\n");
  }
  board_unmake_move(&b, &m2);

  /* 3) Capturing black rook on h8 should clear black king-side right */
  board_from_fen(&b,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  /* Place a white queen on g7's mirrored index (row 1, col 6) so it can capture
    h8 (row 0,col 7) in a single move for this state-only test. */
  b.squares[1][6] = WHITE_QUEEN;
  Move m3 = {.from_row = 1,
             .from_col = 6,
             .to_row = 0,
             .to_col = 7,
             .piece = WHITE_QUEEN,
             .captured_piece = BLACK_ROOK,
             .promotion = 0};
  b.castling_rights = CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&b, &m3);
  if (b.castling_rights & CASTLE_BLACK_KING) {
    printf("FAIL: capturing black rook on h8 did not clear black king-side "
           "castling right\n");
    failures++;
  } else {
    printf("PASS: capturing black rook on h8 clears black king-side castling "
           "right\n");
  }
  board_unmake_move(&b, &m3);

  return failures;
}
