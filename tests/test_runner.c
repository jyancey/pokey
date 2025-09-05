/* @(#)test_runner.c - Simple test runner that aggregates unit tests
 *
 * Calls each test group in sequence and reports a simple pass/fail summary
 * suitable for CI and local verification. This file is intentionally small
 * and calls into the test modules that implement the actual checks.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_decls.h"
#include <stdio.h>
#include "vendor/theft.h"

int main(void) {
  int failures = 0;
  printf("=== Running legal tests ===\n");
  failures += run_legal_tests();
  printf("=== Running extended tests ===\n");
  failures += run_extended_tests();
  printf("=== Running precise tests ===\n");
  failures += run_precise_tests();
  printf("=== Running extra precise tests ===\n");
  failures += run_extra_precise_tests();
  printf("=== Running board tests ===\n");
  failures += run_board_tests();
  printf("=== Running copy_into_engine_board test ===\n");
  failures += run_copy_into_engine_board_test();
  printf("=== Running castling-rights tests ===\n");
  failures += run_castling_rights_tests();
  printf("=== Running FEN malformed tests ===\n");
  failures += run_fen_malformed_tests();
  printf("=== Running make/unmake tests ===\n");
  failures += run_make_unmake_tests();
  printf("=== Running ponder tests ===\n");
  failures += run_ponder_tests();
  printf("=== Running integration ponder tests ===\n");
  failures += run_integration_ponder();
  printf("=== Running search_helpers tests ===\n");
  failures += run_search_helpers_tests();
  printf("=== Running uci tests ===\n");
  failures += run_uci_tests();
  printf("=== Running mcts tests ===\n");
  failures += run_mcts_tests();
  printf("=== Running move_list_allocator test ===\n");
  failures += run_move_list_allocator_test();
  printf("=== Running move_list_allocator variants ===\n");
  failures += run_move_list_realloc_test();
  failures += run_move_list_dealloc_test();

  if (failures == 0) {
    printf("ALL TESTS PASSED\n");
    unsigned long long seed = theft_used_seed();
    if (seed != 0) {
      printf("THEFT SEED: %llu\n", seed);
    }
    return 0;
  }
  printf("FAILURES: %d\n", failures);
  unsigned long long seed = theft_used_seed();
  if (seed != 0) {
    printf("THEFT SEED: %llu\n", seed);
  }
  return 1;
}
