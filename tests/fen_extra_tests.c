/* Additional FEN tests for edge cases requested by the maintainer */
#include "board.h"
#include "board_fen.h"
#include "test_decls.h"
#include "test_stubs.c"
#include <stdio.h>

int run_fen_extra_tests(void) {
  int failures = 0;
  Board b;

  /* Malformed: too many ranks */
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: fen_extra - too many ranks accepted\n");
    failures++;
  }

  /* Malformed: rank sum less than 8 (too few squares in a rank) */
  if (board_from_fen(&b, "7/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: fen_extra - short rank accepted\n");
    failures++;
  }

  /* Malformed: invalid en-passant coordinate (file out of range) */
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8 w - i9 0 1") == 0) {
    printf("FAIL: fen_extra - invalid ep file accepted\n");
    failures++;
  }

  /* Valid minimal FEN without move counters */
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8 w - -") != 0) {
    printf("FAIL: fen_extra - minimal fen rejected\n");
    failures++;
  }

  /* Valid FEN with extra spaces should be accepted */
  if (board_from_fen(&b, " 8/8/8/8/8/8/8/8  w  -  -  ") != 0) {
    printf("FAIL: fen_extra - fen with spaces rejected\n");
    failures++;
  }

  return failures;
}
