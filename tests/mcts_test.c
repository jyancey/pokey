/**
 * @file mcts_test.c
 * @brief Unit tests for lightweight MCTS ordering prioritization.
 *
 * Verifies basic behaviors:
 *  - Disabled mode yields zero scores
 *  - Enabled mode produces non-uniform scores and prefers obvious captures
 *
 * Copyright (C) 2025 John Yancey
 */

#include "board.h"
#include "mcts.h"
#include "move_list.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Helper to find a move by from/to coords */
static int find_move_index(const MoveList *mlist, int from_r, int from_c,
                           int to_r, int to_c) {
  for (int i = 0; i < (int)mlist->count; ++i) {
    const Move *move_ptr = &mlist->moves[i];
    if (move_ptr->from_row == from_r && move_ptr->from_col == from_c &&
        move_ptr->to_row == to_r && move_ptr->to_col == to_c) {
      return i;
    }
  }
  return -1;
}

/* Small helper: return non-zero if a > b + eps (approx greater). */
static int approx_gt(float a, float b, float eps) { return (a - b) > eps; }

/* Position: White to move, white pawn on e2 can capture a loose black queen on
 * d3. */
static const char *FEN_CAPTURE_QUEEN = "8/8/8/8/8/3q4/4P3/4K3 w - - 0 1";

static enum theft_trial_res mcts_property(struct theft *thr, void *arg) {
  (void)thr;
  (void)arg;
  int failures = 0;

  /* Build board from FEN */
  Board brd;
  if (board_from_fen(&brd, FEN_CAPTURE_QUEEN) != 0) {
    printf("FAIL: mcts_tests could not parse FEN\n");
    return THEFT_TRIAL_FAIL;
  }

  MoveList mlist;
  move_list_init(&mlist);
  if (!moves(&brd, &mlist)) {
    printf("FAIL: mcts_tests move generation failed\n");
    return THEFT_TRIAL_FAIL;
  }

  float *scores = (float *)mcts_arena_alloc(sizeof(float) * mlist.count);
  if (!scores) {
    printf("FAIL: mcts_tests alloc\n");
    move_list_free(&mlist);
    return THEFT_TRIAL_FAIL;
  }

  /* Case 1: disabled => all zeros */
  mcts_set_enabled(0);
  mcts_score_children(&brd, &mlist, 1, scores);
  int any_nonzero = 0;
  for (size_t i = 0; i < mlist.count; ++i) {
    if (scores[i] != 0.0F) {
      any_nonzero = 1;
      break;
    }
  }
  if (any_nonzero) {
    printf("FAIL: mcts disabled should yield zero scores\n");
    failures++;
  } else {
    printf("PASS: mcts disabled yields zero scores\n");
  }

  /* Case 2: enabled => non-uniform and capture preferred */
  mcts_set_enabled(1);
#define TEST_ROOT_BUDGET 64
#define TEST_NODE_BUDGET 32
#define TEST_PLAYOUT_DEPTH 8
  mcts_set_root_budget(TEST_ROOT_BUDGET);
  mcts_set_node_budget(TEST_NODE_BUDGET);
  mcts_set_playout_depth(TEST_PLAYOUT_DEPTH);
  mcts_reset_iteration();
  memset(scores, 0, sizeof(float) * mlist.count);
  mcts_score_children(&brd, &mlist, 1, scores);

  int any_diff = 0;
  for (size_t i = 1; i < mlist.count; ++i) {
    if (scores[i] != scores[0]) {
      any_diff = 1;
      break;
    }
  }
  if (!any_diff) {
    printf("FAIL: mcts enabled should produce non-uniform scores\n");
    failures++;
  } else {
    printf("PASS: mcts enabled non-uniform scores\n");
  }

#define RANK2_ROW 6
#define FILE_E_COL 4
#define RANK3_ROW 5
#define FILE_D_COL 3
  int e2_row = RANK2_ROW, e2_col = FILE_E_COL;
  int d3_row = RANK3_ROW, d3_col = FILE_D_COL;
  int e3_row = RANK3_ROW, e3_col = FILE_E_COL;
  int idx_cap = find_move_index(&mlist, e2_row, e2_col, d3_row, d3_col);
  int idx_quiet = find_move_index(&mlist, e2_row, e2_col, e3_row, e3_col);
  if (idx_cap >= 0 && idx_quiet >= 0) {
    float sc_cap = scores[idx_cap];
    float sc_quiet = scores[idx_quiet];
    if (!approx_gt(sc_cap, sc_quiet, 0.02F)) {
      printf("FAIL: capture score %.3f should exceed quiet %.3f\n",
             (double)sc_cap, (double)sc_quiet);
      failures++;
    } else {
      printf("PASS: capture score higher than quiet (%.3f > %.3f)\n",
             (double)sc_cap, (double)sc_quiet);
    }
  } else {
    printf("INFO: could not locate both capture and quiet pawn push; skipping "
           "preference check\n");
  }

  mcts_arena_reset();
  move_list_free(&mlist);

  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_mcts_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "mcts_tests_property";
  cfg.prop1 = mcts_property;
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
