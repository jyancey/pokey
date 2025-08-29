/* Legal move generation tests for castling scenarios */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "movegen.h"

static int has_move(MoveList *ml, int fr, int fc, int tr, int tc)
{
  for (int i = 0; i < ml->count; i++)
  {
    Move m = ml->moves[i];
    if (m.from_row == fr && m.from_col == fc && m.to_row == tr && m.to_col == tc)
      return 1;
  }
  return 0;
}

/* Run the castling-related tests and return number of failures. */
int run_legal_tests(void)
{
  int failures = 0;
  MoveList ml;

  /* Test 1: castling allowed on both sides */
  load_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
  generate_moves(&ml);
  if (has_move(&ml, 7, 4, 7, 6))
    printf("PASS: white can castle king-side (e1g1)\n");
  else
  {
    printf("FAIL: white can castle king-side (e1g1)\n");
    failures++;
  }
  if (has_move(&ml, 7, 4, 7, 2))
    printf("PASS: white can castle queen-side (e1c1)\n");
  else
  {
    printf("FAIL: white can castle queen-side (e1c1)\n");
    failures++;
  }

  /* Test 2: king-side square attacked -> no king-side castling */
  load_fen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
  generate_moves(&ml);
  if (!has_move(&ml, 7, 4, 7, 6))
    printf("PASS: white cannot castle king-side when path attacked\n");
  else
  {
    printf("FAIL: white cannot castle king-side when path attacked\n");
    failures++;
  }

  return failures;
}
