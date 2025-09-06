/* @(#)test_runner.c - Simple test runner that aggregates unit tests
 *
 * Calls each test group in sequence and reports a simple pass/fail summary
 * suitable for CI and local verification. This file is intentionally small
 * and calls into the test modules that implement the actual checks.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_decls.h"
#include "vendor/theft.h"
#include <stdio.h>

int main(void) {
  int failures = 0;
  int r;

  printf("=== Running attack tests ===\n");
  r = run_attack_test();
  failures += r;
  if (r) {
    printf("FAILED: attack tests (%d)\n", r);
  }

  printf("=== Running board tests ===\n");
  r = run_board_test();
  failures += r;
  if (r) {
    printf("FAILED: board tests (%d)\n", r);
  }

  printf("=== Running FEN malformed tests ===\n");
  r = run_fen_malformed_test();
  failures += r;
  if (r) {
    printf("FAILED: FEN malformed (%d)\n", r);
  }

  printf("=== Running FEN extra tests ===\n");
  r = run_fen_extra_test();
  failures += r;
  if (r) {
    printf("FAILED: FEN extra (%d)\n", r);
  }

  printf("=== Running UCI-move roundtrip tests ===\n");
  r = run_uci_move_roundtrip_test();
  failures += r;
  if (r) {
    printf("FAILED: uci-move roundtrip (%d)\n", r);
  }

  printf("=== Running UCI tests ===\n");
  r = run_uci_test();
  failures += r;
  if (r) {
    printf("FAILED: uci tests (%d)\n", r);
  }

  printf("=== Running legal tests ===\n");
  r = run_legal_test();
  failures += r;
  if (r) {
    printf("FAILED: legal tests (%d)\n", r);
  }

  printf("=== Running castling-rights tests ===\n");
  r = run_castling_rights_test();
  failures += r;
  if (r) {
    printf("FAILED: castling-rights (%d)\n", r);
  }

  printf("=== Running copy_into_engine_board test ===\n");
  r = run_copy_into_engine_board_test();
  failures += r;
  if (r) {
    printf("FAILED: copy_into_engine_board (%d)\n", r);
  }

  printf("=== Running search_helpers tests ===\n");
  r = run_search_helpers_test();
  failures += r;
  if (r) {
    printf("FAILED: search_helpers (%d)\n", r);
  }

  printf("=== Running move_list_allocator test ===\n");
  r = run_move_list_allocator_test();
  failures += r;
  if (r) {
    printf("FAILED: move_list_allocator (%d)\n", r);
  }

  printf("=== Running move_list_allocator variants ===\n");
  r = run_move_list_realloc_test();
  failures += r;
  if (r) {
    printf("FAILED: move_list_realloc (%d)\n", r);
  }
  r = run_move_list_dealloc_test();
  failures += r;
  if (r) {
    printf("FAILED: move_list_dealloc (%d)\n", r);
  }

  printf("=== Running make/unmake tests ===\n");
  r = run_make_unmake_test();
  failures += r;
  if (r) {
    printf("FAILED: make/unmake (%d)\n", r);
  }

  printf("=== Running precise tests ===\n");
  r = run_precise_test();
  failures += r;
  if (r) {
    printf("FAILED: precise tests (%d)\n", r);
  }

  printf("=== Running extra precise tests ===\n");
  r = run_extra_precise_test();
  failures += r;
  if (r) {
    printf("FAILED: extra precise tests (%d)\n", r);
  }

  printf("=== Running extended tests ===\n");
  r = run_extended_test();
  failures += r;
  if (r) {
    printf("FAILED: extended tests (%d)\n", r);
  }

  printf("=== Running mcts tests ===\n");
  r = run_mcts_test();
  failures += r;
  if (r) {
    printf("FAILED: mcts tests (%d)\n", r);
  }

  printf("=== Running ponder tests ===\n");
  r = run_ponder_test();
  failures += r;
  if (r) {
    printf("FAILED: ponder tests (%d)\n", r);
  }

  printf("=== Running integration ponder tests ===\n");
  r = run_integration_ponder_test();
  failures += r;
  if (r) {
    printf("FAILED: integration ponder (%d)\n", r);
  }

  if (failures == 0) {
    printf("ALL TESTS PASSED\n");
    return 0;
  }
  printf("FAILURES: %d\n", failures);
  /* `tests/last_repro.txt` will be written by the configured theft
   * counterexample hook when a failing trial is discovered. If present,
   * CI can collect that file as an artifact for reproducing failures.
   */
  return 1;
}
