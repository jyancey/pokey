/* Simple unit test for the minimal book loader
 *
 * Copyright (C) 2025 John Yancey
 */
#include "asserts.h"
#include "book.h"
#include "test_decls.h"
#include <stdio.h>
#include <string.h>

int run_book_test(void) {
  int failures = 0;
  const char *sample = "tests/data/simple.book";
  /* Ensure starting clean */
  book_unload();
  TEST_ASSERT(book_load(sample) == 1);
  /* Known FEN from the sample book: startpos -> e2e4 */
  const char *move_str = book_get("startpos");
  TEST_ASSERT(move_str != NULL);
  if (move_str) {
    /* Accept either e2e4 or d2d4 as the preferred opening (book expanded) */
    TEST_ASSERT((strcmp(move_str, "e2e4") == 0) ||
                (strcmp(move_str, "d2d4") == 0));
  }
  /* Also test a non-startpos FEN -> move mapping present in the sample book */
  const char *fen_key =
      "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1";
  const char *move_str2 = book_get(fen_key);
  TEST_ASSERT(move_str2 != NULL);
  if (move_str2) {
    TEST_ASSERT(strcmp(move_str2, "e7e5") == 0);
  }
  /* Deterministic seeded sampling: same seed should return same move and
   * returned move must be one of the book moves for that FEN. */
  const char *samp1 = book_get_weighted_random_seeded(fen_key, 1U);
  const char *samp2 = book_get_weighted_random_seeded(fen_key, 1U);
  TEST_ASSERT(samp1 != NULL && samp2 != NULL);
  if (samp1 && samp2) {
    TEST_ASSERT(strcmp(samp1, samp2) == 0);
    TEST_ASSERT((strcmp(samp1, "e7e5") == 0) || (strcmp(samp1, "e7e6") == 0));
  }
  book_unload();
  return failures;
}
