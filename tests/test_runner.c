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
#include <stdlib.h>
#include <string.h>

int main(void) {
  /* Define the ordered list of test groups and their runner functions. */
  typedef int (*test_fn)(void);
  struct test_entry {
    const char *name;
    test_fn fn;
  } tests[] = {
      {"attack", run_attack_test},
      {"board", run_board_test},
      {"fen_malformed", run_fen_malformed_test},
      {"fen_extra", run_fen_extra_test},
      {"uci_move_roundtrip", run_uci_move_roundtrip_test},
      {"uci", run_uci_test},
      {"legal", run_legal_test},
      {"castling_rights", run_castling_rights_test},
      {"copy_into_engine_board", run_copy_into_engine_board_test},
      {"search_helpers", run_search_helpers_test},
      {"move_list_allocator", run_move_list_allocator_test},
      {"move_list_realloc", run_move_list_realloc_test},
      {"move_list_dealloc", run_move_list_dealloc_test},
      {"make_unmake", run_make_unmake_test},
      {"precise", run_precise_test},
      {"extra_precise", run_extra_precise_test},
      {"extended", run_extended_test},
      {"mcts", run_mcts_test},
      {"ponder", run_ponder_test},
      {"integration_ponder", run_integration_ponder_test},
  };

  const int total = (int)(sizeof(tests) / sizeof(tests[0]));
  /* Output mode selection:
   *  - Default: TAP (for CI friendliness and easier parsing)
   *  - Set TEST_OUTPUT=plain to force legacy human-readable mode.
   *  - TEST_OUTPUT=tap explicitly also works (backwards compatible).
   */
  const char *outmode = getenv("TEST_OUTPUT");
  int use_tap = 1; /* default */
  if (outmode && strcmp(outmode, "plain") == 0) {
    use_tap = 0;
  } else if (outmode && strcmp(outmode, "tap") == 0) {
    use_tap = 1; /* explicit */
  }
  const char *results_path = getenv("RESULTS");
  if (!results_path) {
    results_path = "tests/results.tap";
  }

  FILE *results_fp = NULL;
  if (use_tap) {
    /* Open results file for CI artifact; also print TAP to stdout. */
    results_fp = fopen(results_path, "w");
    if (!results_fp) {
      /* Fall back to stdout-only if file can't be created. */
      results_fp = stdout;
    }
    /* TAP header and plan */
    fprintf(stdout, "TAP version 13\n");
    fprintf(stdout, "1..%d\n", total);
    if (results_fp != stdout) {
      fprintf(results_fp, "TAP version 13\n");
      fprintf(results_fp, "1..%d\n", total);
    }
  }

  int failures = 0;
  for (int i = 0; i < total; ++i) {
    const char *name = tests[i].name;
    if (!use_tap) {
      printf("=== Running %s tests ===\n", name);
    }
    int r = tests[i].fn();
    if (r != 0) {
      failures += 1;
    }
    if (use_tap) {
      if (r == 0) {
        fprintf(stdout, "ok %d - %s\n", i + 1, name);
        if (results_fp != stdout) {
          fprintf(results_fp, "ok %d - %s\n", i + 1, name);
        }
      } else {
        fprintf(stdout, "not ok %d - %s # failures=%d\n", i + 1, name, r);
        if (results_fp != stdout) {
          fprintf(results_fp, "not ok %d - %s # failures=%d\n", i + 1, name, r);
        }
      }
    } else {
      if (r) {
        printf("FAILED: %s (%d)\n", name, r);
      }
    }
  }

  if (results_fp && results_fp != stdout) {
    fclose(results_fp);
  }

  if (!use_tap) {
    if (failures == 0) {
      printf("ALL TESTS PASSED\n");
      return 0;
    }
    printf("FAILURES: %d\n", failures);
    return 1;
  }

  /* In TAP mode, exit non-zero if any test failed so CI can detect failures. */
  return (failures == 0) ? 0 : 1;
}
