// ...existing code...
/* @(#)copy_into_engine_board_test.c - Test copying a local Board into globals
 *
 * Validates that the compatibility helper which copies a local Board into the
 * engine-global `engine_board` produces the expected result.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <string.h>

static enum theft_trial_res copy_into_engine_board_property(struct theft *thr,
                                                            void *arg) {
  (void)thr;
  (void)arg;
  Board test_board;
  board_init(&test_board);
  /* Make a small random change */
  test_board.squares[4][4] = WHITE_QUEEN;
  test_board.current_player = BLACK;
  test_board.castling_rights = 0;
  test_board.en_passant_sq = EP_NONE;

  board_copy(&engine_board, &test_board);

  if (engine_board.squares[4][4] != WHITE_QUEEN)
    return THEFT_TRIAL_FAIL;
  if (engine_board.current_player != BLACK)
    return THEFT_TRIAL_FAIL;
  if (engine_board.castling_rights != 0)
    return THEFT_TRIAL_FAIL;
  if (engine_board.en_passant_sq != EP_NONE)
    return THEFT_TRIAL_FAIL;
  return THEFT_TRIAL_PASS;
}

int run_copy_into_engine_board_test(void) {
  const char *dbg = getenv("DEBUG_PROP");
  if (dbg && strcmp(dbg, "copy_into_engine_board_property") == 0) {
    struct theft_run_config cfg = {0};
    cfg.name = "copy_into_engine_board_property-debug";
    cfg.prop1 = copy_into_engine_board_property;
    static struct theft_type_info ti_copy = {0};
    theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
    cfg.type_info[0] = &ti_copy;
    cfg.hooks.counterexample = theft_print_counterexample;
    cfg.hooks.trial_post = theft_hook_trial_post_print_result;
    cfg.fork.enable = 0;
    cfg.trials = 1;
    enum theft_run_res res = theft_run(&cfg);
    printf("DEBUG_DIRECT: copy_into_engine_board_property -> %s\n",
           res == THEFT_RUN_PASS ? "PASS" : "FAIL");
    return (res == THEFT_RUN_PASS) ? 0 : 1;
  }

  struct theft_run_config cfg = {0};
  cfg.name = "copy_into_engine_board_property";
  cfg.prop1 = copy_into_engine_board_property;
  /* Upstream Theft infers arity from cfg.type_info; provide a minimal
   * builtin type_info for a single-argument property. */
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = 0; /* run in-process so hooks output is visible */
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
