/* @(#)mcts_tests.c - Unit tests for lightweight MCTS ordering prior
 *
 * Verifies basic behaviors:
 *  - Disabled mode yields zero scores
 *  - Enabled mode produces non-uniform scores and prefers obvious captures
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "mcts.h"
#include "movegen.h"
#include "test_decls.h"

static int approx_gt(float lhs, float rhs, float eps) {
  return (lhs - rhs) > eps;
}

/* Helper to find a move by from/to coords */
static int find_move_index(const MoveList *mlist, int from_r, int from_c,
                           int to_r, int to_c) {
  for (size_t i = 0; i < mlist->count; ++i) {
    const Move *move_ptr = &mlist->moves[i];
    if (move_ptr->from_row == from_r && move_ptr->from_col == from_c &&
        move_ptr->to_row == to_r && move_ptr->to_col == to_c) {
      return i;
    }
  }
  return -1;
}

/* Position: White to move, white pawn on e2 can capture a loose black queen on
 * d3. */
static const char *FEN_CAPTURE_QUEEN = "8/8/8/8/8/3q4/4P3/4K3 w - - 0 1";

int run_mcts_tests(void) {
  int failures = 0;

  /* Build board from FEN */
  Board brd;
  if (board_from_fen(&brd, FEN_CAPTURE_QUEEN) != 0) {
    printf("FAIL: mcts_tests could not parse FEN\n");
    return 1;
  }

  MoveList mlist;
  move_list_init(&mlist);
  if (!moves(&brd, &mlist)) {
    printf("FAIL: mcts_tests move generation failed\n");
    return 1;
  }

  /* Allocate score buffer from MCTS arena (transient) */

  float *scores = (float *)mcts_arena_alloc(sizeof(float) * mlist.count);
  if (!scores) {
    printf("FAIL: mcts_tests alloc\n");
    move_list_free(&mlist);
    return 1;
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

/* Identify capture e2xd3 vs quiet e2e3 (if present) */
#define RANK2_ROW 6
#define FILE_E_COL 4
#define RANK3_ROW 5
#define FILE_D_COL 3
  int e2_row = RANK2_ROW;
  int e2_col = FILE_E_COL;
  int d3_row = RANK3_ROW;
  int d3_col = FILE_D_COL;
  int e3_row = RANK3_ROW;
  int e3_col = FILE_E_COL;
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

  /* Reset arena to free any fallbacks and reclaim buffer */
  mcts_arena_reset();
  move_list_free(&mlist);

  return failures;
}
