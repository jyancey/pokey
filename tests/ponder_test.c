/**
 * @file ponder_test.c
 * @brief Unit test for ponder hit handling.
 *
 * Lightweight test that calls the `handle_ponderhit()` hook and verifies
 * `ponder_hit` is set. The full integration of ponder behavior is covered
 * by the integration tests that exercise the real `uci.c` loop.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_decls.h"
#include "theft.h"
#include "uci.h"
#include <stdbool.h>
#include <stdio.h>

static enum theft_trial_res ponder_property(struct theft *ctx, void *env) {
  (void)ctx;
  (void)env;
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
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_ponder_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "ponder_property";
  cfg.prop1 = ponder_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = false;
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
