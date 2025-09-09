/**
 * @file precise_test.c
 * @brief Precise tests for special chess rules and scenarios.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>

static int has_move_with_promo(MoveList *move_list, int from_row, int from_col,
                               int to_row, int to_col, int promo_type) {
  for (size_t i = 0; i < move_list->count; i++) {
    Move move_item = move_list->moves[i];
    if (move_item.from_row == from_row && move_item.from_col == from_col &&
        move_item.to_row == to_row && move_item.to_col == to_col &&
        move_item.promotion == promo_type) {
      return 1;
    }
  }
  return 0;
}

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

static enum theft_trial_res precise_property(struct theft *t, void *env) {
  (void)t;
  (void)env;
  int failures = 0;
  MoveList move_list;
  move_list_init(&move_list);
  load_fen("4k3/8/8/3pP3/8/8/3K4 w - d6 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: en-passant allowed (alloc failure)\n");
      failures++;
    }
  }
  if (has_move(&move_list, 3, 4, 2, 3)) {
    printf("PASS: en-passant allowed (e5xd6)\n");
  } else {
    printf("FAIL: en-passant allowed (e5xd6)\n");
    failures++;
  }
  load_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: promotion types test (alloc failure)\n");
      failures++;
    }
  }
  int got_q = has_move_with_promo(&move_list, 1, 0, 0, 0, QUEEN);
  int got_r = has_move_with_promo(&move_list, 1, 0, 0, 0, ROOK);
  int got_b = has_move_with_promo(&move_list, 1, 0, 0, 0, BISHOP);
  int got_n = has_move_with_promo(&move_list, 1, 0, 0, 0, KNIGHT);
  if (got_q && got_r && got_b && got_n) {
    printf("PASS: promotion types Q/R/B/N generated\n");
  } else {
    printf("FAIL: missing promotion types (Q=%d R=%d B=%d N=%d)\n", got_q,
           got_r, got_b, got_n);
    failures++;
  }
  load_fen("r7/1P6/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: promotion-capture to queen (alloc failure)\n");
      failures++;
    }
  }
  if (has_move_with_promo(&move_list, 1, 1, 0, 0, QUEEN)) {
    printf("PASS: promotion-capture to queen generated\n");
  } else {
    printf("FAIL: promotion-capture to queen not generated\n");
    failures++;
  }
  load_fen("4r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
  {
    Board tmp_board;
    board_copy(&tmp_board, &engine_board);
    if (!moves(&tmp_board, &move_list)) {
      printf("FAIL: pinned rook test (alloc failure)\n");
      failures++;
      if (!has_move(&move_list, BOARD_SIZE - 2, 4, BOARD_SIZE - 2, 3)) {
        printf("PASS: pinned rook move correctly absent\n");
      }
      move_list_free(&move_list);
      if (!has_move(&move_list, BOARD_SIZE - 2, 4, BOARD_SIZE - 2, 3)) {
        printf("PASS: pinned rook move correctly absent\n");
      } else {
        printf("FAIL: pinned rook move present when it should be illegal\n");
        failures++;
      }
      return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
    }
  }
  move_list_free(&move_list);
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_precise_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "precise_property";
  cfg.prop1 = precise_property;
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
