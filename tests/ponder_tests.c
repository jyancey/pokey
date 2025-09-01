/* @(#)ponder_tests.c - Unit test for ponder hit handling
 *
 * Lightweight test that calls the `handle_ponderhit()` hook and verifies
 * `ponder_hit` is set. The full integration of ponder behavior is covered
 * by the integration tests that exercise the real `uci.c` loop.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci.h"
#include <stdio.h>
#include <stdlib.h>

int run_ponder_tests(void) {
  /* Basic smoke test: ensure handle_ponderhit sets global ponder_hit and
   * does not crash when invoked. This is a lightweight unit test because
   * full threaded integration is covered by manual/integration tests. */
  extern volatile int ponder_hit;
  ponder_hit = 0;
  handle_ponderhit();
  if (ponder_hit != 1) {
    printf("FAIL: ponderhit not set\n");
    return 1;
  }
  printf("PASS: ponderhit handler sets flag\n");
  return 0;
}
