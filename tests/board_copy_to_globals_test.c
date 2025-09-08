/**
 * @file board_copy_to_globals_test.c
 * @brief Test: copy board into engine globals
 *
 * Exercises the board_copy_into_globals helper (compatibility shim) to
 * ensure a locally-built Board can be copied into the global `engine_board`
 * used by legacy code paths. Keeps test small and focused.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "theft.h"
#include <stdio.h>

static enum theft_trial_res board_copy_to_globals_property(struct theft *t,
                                                           void *env) {
  (void)t;
  (void)env;
  Board test_board;
  board_init(&test_board);
  test_board.squares[4][4] = WHITE_QUEEN;
  test_board.current_player = BLACK;
  test_board.castling_rights = 0;
  test_board.en_passant_sq = EP_NONE;

  board_copy(&engine_board, &test_board);

  if (engine_board.squares[4][4] != WHITE_QUEEN) {
    return THEFT_TRIAL_FAIL;
  }
  if (engine_board.current_player != BLACK) {
    return THEFT_TRIAL_FAIL;
  }
  if (engine_board.castling_rights != 0) {
    return THEFT_TRIAL_FAIL;
  }
  if (engine_board.en_passant_sq != EP_NONE) {
    return THEFT_TRIAL_FAIL;
  }
  return THEFT_TRIAL_PASS;
}

int run_board_copy_to_globals_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "board_copy_to_globals_property";
  cfg.prop1 = board_copy_to_globals_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = 0;
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
