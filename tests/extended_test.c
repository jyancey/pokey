/**
 * @file extended_test.c
 * @brief Extended tests for special chess rules and scenarios.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>

/* Helper to check whether a move exists */
static int has_move(MoveList *move_list, int from_row, int from_col, int to_row,
                    int to_col) {
  for (size_t i = 0; i < move_list->count; i++) {
    Move move_item = move_list->moves[i];
    if (move_item.from_row == from_row && move_item.from_col == from_col &&
        move_item.to_row == to_row && move_item.to_col == to_col) {
      return 1;
    }
  }
  return 0;
}

static enum theft_trial_res extended_property(struct theft *t, void *env) {
  (void)t;
  (void)env;
  int failures = 0;
  MoveList move_list;
  move_list_init(&move_list);
  load_fen("8/8/8/3k4/2pP4/8/8/3K4 w - c6 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf(
          "FAIL: extended en-passant generation smoke test (alloc failure)\n");
      failures++;
    }
  }
  if (move_list.count > 0) {
    printf("PASS: extended en-passant generation smoke test\n");
  } else {
    printf("FAIL: extended en-passant generation smoke test\n");
    failures++;
  }
  load_fen("2k1r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: pinned-piece generation (alloc failure)\n");
      failures++;
    }
  }
  size_t had_moves = move_list.count;
  if (had_moves > 0) {
    printf("PASS: pinned-piece generation (no crash)\n");
  } else {
    printf("FAIL: pinned-piece generation\n");
    failures++;
  }
  load_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: promotion move generated (basic) (alloc failure)\n");
      failures++;
    }
  }
  if (has_move(&move_list, 1, 0, 0, 0)) {
    printf("PASS: promotion move generated (basic)\n");
  } else {
    printf("FAIL: promotion move generated (basic)\n");
    failures++;
  }
  load_fen("8/5k2/8/8/8/2q5/3P4/3K4 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: discovered-check smoke test (alloc failure)\n");
      failures++;
    }
  }
  if (move_list.count > 0) {
    printf("PASS: discovered-check smoke test\n");
  } else {
    printf("FAIL: discovered-check smoke test\n");
    failures++;
  }
  move_list_free(&move_list);
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_extended_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "extended_property";
  cfg.prop1 = extended_property;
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
