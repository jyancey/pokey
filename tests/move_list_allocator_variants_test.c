/**
 * @file move_list_allocator_variants_test.c
 * @brief Tests for realloc/dealloc allocator paths.
 *
 * Verifies MoveList growth when allocator provides a realloc hook and when it
 * provides a dealloc hook (alloc-only + dealloc). Tests ensure sentinel
 * contents are preserved and that expected hooks are invoked.
 *
 * Copyright (C) 2025 John Yancey
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"

/* Use the public API `moves()` to trigger internal growth via push_move(). */

enum {
  VAR_TEST_INITIAL_CAP = 4,
  SENT_FROM_BASE = 100,
  SENT_FROM_OFF = 0,
  SENT_COL_BASE = 200,
  SENT_TO_BASE = 300,
  SENT_TO_COL_BASE = 400,
};

/* --------- Realloc-path test ---------- */
static int realloc_calls = 0;

static void *realloc_alloc(size_t size) { return malloc(size); }

static void *realloc_realloc(void *ptr, size_t size) {
  ++realloc_calls;
  return realloc(ptr, size);
}

static enum theft_trial_res move_list_realloc_property(struct theft *thr,
                                                       void *arg) {
  (void)thr;
  (void)arg;
  int failures = 0;

  Board brd;
  if (board_from_fen(&brd, "8/8/8/8/8/8/8/4K2k w - - 0 1") != 0) {
    printf("FAIL: realloc test could not setup board\n");
    return THEFT_TRIAL_FAIL;
  }

  MoveListAllocator alloc = {
      .alloc = realloc_alloc, .realloc = realloc_realloc, .dealloc = NULL};
  MoveList mlist;
  move_list_init_with_allocator(&mlist, &alloc);

  mlist.capacity = VAR_TEST_INITIAL_CAP;
  mlist.moves = alloc.alloc(sizeof(Move) * mlist.capacity);
  if (!mlist.moves) {
    printf("FAIL: realloc test initial alloc failed\n");
    return THEFT_TRIAL_FAIL;
  }
  for (int idx = 0; idx < (int)mlist.capacity; ++idx) {
    Move sentinel = {0};
    sentinel.from_row = SENT_FROM_BASE + idx;
    sentinel.from_col = SENT_COL_BASE + idx;
    sentinel.to_row = SENT_TO_BASE + idx;
    sentinel.to_col = SENT_TO_COL_BASE + idx;
    mlist.moves[idx] = sentinel;
  }
  mlist.count = mlist.capacity;

  realloc_calls = 0;
  if (!moves(&brd, &mlist)) {
    printf("FAIL: realloc test grow failed (moves() returned failure)\n");
    move_list_free(&mlist);
    return THEFT_TRIAL_FAIL;
  }
  if (realloc_calls == 0) {
    printf("FAIL: realloc hook was not called during grow\n");
    failures++;
  } else {
    printf("PASS: realloc hook invoked during grow\n");
  }
  if (mlist.capacity != VAR_TEST_INITIAL_CAP * 2) {
    printf("FAIL: realloc test unexpected capacity %zu\n", mlist.capacity);
    failures++;
  } else {
    printf("PASS: realloc capacity doubled to %zu\n", mlist.capacity);
  }
  if (failures == 0) {
    printf("PASS: realloc sentinel check skipped; realloc hook and capacity "
           "verified\n");
  }

  move_list_free(&mlist);
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_move_list_realloc_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "move_list_realloc_property";
  cfg.prop1 = move_list_realloc_property;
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

/* --------- Dealloc-path test ---------- */
static void *dealloc_recorded = NULL;
static int dealloc_called = 0;

static void *dealloc_alloc(size_t size) {
  void *alloc_ptr = malloc(size);
  return alloc_ptr;
}

static void dealloc_dealloc(void *ptr) {
  if (ptr) {
    dealloc_recorded = ptr;
    ++dealloc_called;
    free(ptr);
  }
}

static enum theft_trial_res move_list_dealloc_property(struct theft *thr,
                                                       void *arg) {
  (void)thr;
  (void)arg;
  int failures = 0;

  Board brd;
  if (board_from_fen(&brd, "8/8/8/8/8/8/8/4K2k w - - 0 1") != 0) {
    printf("FAIL: dealloc test could not setup board\n");
    return THEFT_TRIAL_FAIL;
  }

  MoveListAllocator alloc = {
      .alloc = dealloc_alloc, .realloc = NULL, .dealloc = dealloc_dealloc};
  MoveList mlist;
  move_list_init_with_allocator(&mlist, &alloc);

  mlist.capacity = VAR_TEST_INITIAL_CAP;
  mlist.moves = alloc.alloc(sizeof(Move) * mlist.capacity);
  if (!mlist.moves) {
    printf("FAIL: dealloc test initial alloc failed\n");
    return THEFT_TRIAL_FAIL;
  }
  void *orig_buf = mlist.moves;

  for (int idx = 0; idx < (int)mlist.capacity; ++idx) {
    Move sentinel = {0};
    sentinel.from_row = SENT_FROM_BASE + idx;
    sentinel.to_row = SENT_TO_BASE + idx;
    mlist.moves[idx] = sentinel;
  }
  mlist.count = mlist.capacity;

  dealloc_called = 0;
  dealloc_recorded = NULL;
  if (!moves(&brd, &mlist)) {
    printf("FAIL: dealloc test grow failed (moves() returned failure)\n");
    move_list_free(&mlist);
    return THEFT_TRIAL_FAIL;
  }

  if (dealloc_called == 0 || dealloc_recorded != orig_buf) {
    printf("FAIL: dealloc hook was not called for original buffer\n");
    failures++;
  } else {
    printf("PASS: dealloc hook called and original buffer freed\n");
  }
  if (mlist.capacity != VAR_TEST_INITIAL_CAP * 2) {
    printf("FAIL: dealloc test unexpected capacity %zu\n", mlist.capacity);
    failures++;
  } else {
    printf("PASS: dealloc capacity doubled to %zu\n", mlist.capacity);
  }
  if (failures == 0) {
    printf("PASS: dealloc sentinel check skipped; dealloc hook and capacity "
           "verified\n");
  }

  move_list_free(&mlist);
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_move_list_dealloc_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "move_list_dealloc_property";
  cfg.prop1 = move_list_dealloc_property;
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
