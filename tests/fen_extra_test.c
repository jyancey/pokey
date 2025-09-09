/* fen_extra_test.c - Additional FEN edge-case tests (normalized)
 *
 * Adapted from fen_extra_test.c and exposes run_fen_extra_test().
 *
 * Copyright (C) 2025 John Yancey
 */

#include "board.h"
#include "board_fen.h"
#include "test_decls.h"
#include "vendor/theft.h"
#include <stdio.h>

static int fen_extra_body(void) {
  int failures = 0;
  Board board_tmp;

  /* Malformed: too many ranks */
  if (board_from_fen(&board_tmp, "8/8/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: fen_extra - too many ranks accepted\n");
    failures++;
  }

  /* Malformed: rank sum less than 8 (too few squares in a rank) */
  if (board_from_fen(&board_tmp, "7/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: fen_extra - short rank accepted\n");
    failures++;
  }

  /* Malformed: invalid en-passant coordinate (file out of range) */
  if (board_from_fen(&board_tmp, "8/8/8/8/8/8/8/8 w - i9 0 1") == 0) {
    printf("FAIL: fen_extra - invalid ep file accepted\n");
    failures++;
  }

  /* Valid minimal FEN without move counters */
  if (board_from_fen(&board_tmp, "8/8/8/8/8/8/8/8 w - -") != 0) {
    printf("FAIL: fen_extra - minimal fen rejected\n");
    failures++;
  }

  /* Valid FEN with extra spaces should be accepted */
  if (board_from_fen(&board_tmp, " 8/8/8/8/8/8/8/8  w  -  -  ") != 0) {
    printf("FAIL: fen_extra - fen with spaces rejected\n");
    failures++;
  }

  return failures;
}

static enum theft_trial_res fen_extra_property(struct theft *ctx, void *env) {
  (void)ctx;
  (void)env;
  int failures = fen_extra_body();
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_fen_extra_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "fen_extra_property";
  cfg.prop1 = fen_extra_property;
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
