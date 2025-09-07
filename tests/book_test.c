/* Simple unit test for the minimal book loader */
#include "../inc/book.h"
#include "asserts.h"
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
    TEST_ASSERT(strcmp(move_str, "e2e4") == 0);
  }
  /* Also test a non-startpos FEN -> move mapping present in the sample book */
  const char *fen_key =
      "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1";
  const char *move_str2 = book_get(fen_key);
  TEST_ASSERT(move_str2 != NULL);
  if (move_str2) {
    TEST_ASSERT(strcmp(move_str2, "e7e5") == 0);
  }
  book_unload();
  return failures;
}
