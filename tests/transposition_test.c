/* Minimal transposition table test integrated into test runner
 *
 * Copyright (C) 2025 John Yancey
 */
#include "asserts.h"
#include "board.h"
#include "test_decls.h"
#include "transposition.h"
#include <stdio.h>

int run_transposition_test(void) {
  int failures = 0;
  Board brd = {0};
  board_init(&brd);
  brd.squares[0][0] = WHITE_ROOK;
  brd.current_player = WHITE;
  tt_init();
  uint64_t key = board_zobrist_key(&brd);
  tt_store(key, 5, 123, TT_EXACT, 0, 0);
  TTEntry *entry = tt_probe(key);
  TEST_ASSERT(entry != NULL);
  if (entry) {
    TEST_ASSERT(entry->score == 123);
    TEST_ASSERT(entry->depth == 5);
  }
  tt_free();
  return failures;
}
