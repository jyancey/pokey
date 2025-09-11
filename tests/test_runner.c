/**
 * @file test_runner.c
 * @brief Simple test runner that aggregates unit tests.
 *
 * Calls each test group in sequence and reports a simple pass/fail summary
 * suitable for CI and local verification. This file is intentionally small
 * and calls into the test modules that implement the actual checks.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_decls.h"
#include "vendor/theft.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Run a single test function, capturing stdout so verbose PASS lines are
 * suppressed unless the test fails. */
static int run_one_test_capture(int (*test_fn_ptr)(void)) {
  int result = 0;
  FILE *capture = tmpfile();
  if (!capture) {
    /* Fallback: no capture */
    return test_fn_ptr();
  }
  fflush(stdout);
  int saved_fd = dup(fileno(stdout));
  if (saved_fd == -1) {
    fclose(capture);
    return test_fn_ptr();
  }
  if (dup2(fileno(capture), fileno(stdout)) == -1) {
    dup2(saved_fd, fileno(stdout));
    close(saved_fd);
    fclose(capture);
    return test_fn_ptr();
  }
  result = test_fn_ptr();
  fflush(stdout);
  /* Restore stdout */
  dup2(saved_fd, fileno(stdout));
  close(saved_fd);
  if (result != 0) {
    /* Dump captured output for diagnostics */
    rewind(capture);
    int ch_value;
    while ((ch_value = fgetc(capture)) != EOF) {
      fputc(ch_value, stdout);
    }
  }
  fclose(capture);
  return result;
}

int main(void) {
  /* Define the ordered list of test groups and their runner functions. */
  typedef int (*test_fn)(void);
  static const struct test_entry {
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
      {"order_moves", run_order_moves_test},
      {"phase_helpers", run_phase_helpers_test},
      {"phase_thresholds", run_phase_thresholds_test},
      {"phase_aware_scoring", run_phase_aware_scoring_test},
      {"material_balance", run_material_balance_test},
      {"mcts", run_mcts_test},
      {"mcts_deadline", run_mcts_deadline_test},
      {"ponder", run_ponder_test},
      {"integration_ponder", run_integration_ponder_test},
      {"book", run_book_test},
      {"transposition", run_transposition_test},
  };

  const int total = (int)(sizeof(tests) / sizeof(tests[0]));
  const char *results_path = "tests/results.tap"; /* Always TAP */

  FILE *results_fp = fopen(results_path, "w");
  if (!results_fp) {
    results_fp = stdout; /* Fall back */
  }
  fprintf(stdout, "TAP version 13\n");
  fprintf(stdout, "1..%d\n", total);
  if (results_fp != stdout) {
    fprintf(results_fp, "TAP version 13\n");
    fprintf(results_fp, "1..%d\n", total);
  }

  int failures = 0;
  for (int i = 0; i < total; ++i) {
    const char *name = tests[i].name;
    int test_res = run_one_test_capture(tests[i].fn);
    if (test_res != 0) {
      failures += 1;
    }
    if (test_res == 0) {
      fprintf(stdout, "ok %d - %s\n", i + 1, name);
      if (results_fp != stdout) {
        fprintf(results_fp, "ok %d - %s\n", i + 1, name);
      }
    } else {
      fprintf(stdout, "not ok %d - %s # failures=%d\n", i + 1, name, test_res);
      if (results_fp != stdout) {
        fprintf(results_fp, "not ok %d - %s # failures=%d\n", i + 1, name,
                test_res);
      }
    }
  }

  if (results_fp && results_fp != stdout) {
    fclose(results_fp);
  }

  return (failures == 0) ? 0 : 1;
}
