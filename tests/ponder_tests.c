/* @(#)ponder_tests.c - Unit test for ponder hit handling
 *
 * Lightweight test that calls the `handle_ponderhit()` hook and verifies
 * `ponder_hit` is set. The full integration of ponder behavior is covered
 * by the integration tests that exercise the real `uci.c` loop.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_decls.h"
#include "uci.h"
#include <stdio.h>

int run_ponder_tests(void) {
  int failures = 0;
  /* Basic smoke test: ensure handle_ponderhit sets global ponder_hit and
   * does not crash when invoked. */
  extern volatile int ponder_hit;
  ponder_hit = 0;
  handle_ponderhit();
  if (ponder_hit != 1) {
    printf("FAIL: ponder_hit expected 1, got %d\n", ponder_hit);
    failures++;
  } else {
    printf("PASS: ponder hit flag set\n");
  }
  return failures;
}
