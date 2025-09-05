/* fen_malformed_tests.c - Tests for malformed/partial FEN handling
 *
 * These tests exercise the FEN parsing helpers to ensure that malformed or
 * partial FEN strings are rejected (non-zero return) and that permissible
 * minimal FEN forms are accepted.
 */

#include "board.h"
#include "test_decls.h"
#include <stdio.h>
#include <string.h>

int run_fen_malformed_tests(void) {
  int failures = 0;
  Board b;

  /* 1) Missing fields entirely (empty string) */
  if (board_from_fen(&b, "") == 0) {
    printf("FAIL: empty FEN should be rejected\n");
    failures++;
  } else {
    printf("PASS: empty FEN rejected\n");
  }

  /* 2) Truncated piece placement (only 3 ranks) */
  if (board_from_fen(&b, "8/8/8 w - - 0 1") == 0) {
    printf("FAIL: truncated piece placement should be rejected\n");
    failures++;
  } else {
    printf("PASS: truncated piece placement rejected\n");
  }

  /* 3) Invalid characters in piece placement */
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPX/RNBQKBNR w KQkq - 0 1") ==
      0) {
    printf("FAIL: invalid piece char should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid piece char rejected\n");
  }

  /* 4) Invalid castling characters */
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w AXkq - 0 1") ==
      0) {
    printf("FAIL: invalid castling field should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid castling field rejected\n");
  }

  /* 5) Invalid en-passant square */
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq i9 0 1") ==
      0) {
    printf("FAIL: invalid en-passant square should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid en-passant rejected\n");
  }

  /* 6) Missing move counters (should be acceptable if others present) */
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8 w - -") != 0) {
    printf("FAIL: minimal FEN without counters should be accepted\n");
    failures++;
  } else {
    printf("PASS: minimal FEN without counters accepted\n");
  }

  /* 7) Extra spaces between fields (should be tolerant) */
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8  w  -  -  0  1") != 0) {
    printf("FAIL: FEN with extra spaces should be accepted\n");
    failures++;
  } else {
    printf("PASS: FEN with extra spaces accepted\n");
  }

  /* 8) Rank sums exceeding 8 in one rank (e.g., '9') */
  if (board_from_fen(&b, "9/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: rank sum >8 should be rejected\n");
    failures++;
  } else {
    printf("PASS: rank sum >8 rejected\n");
  }

  return failures;
}
