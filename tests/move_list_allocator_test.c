/**
 * @file move_list_allocator_test.c
 * @brief Tests for MoveList alloc-only allocator growth and copy behavior.
 *
 * This test simulates an "alloc-only" allocator (no realloc/dealloc hooks)
 * similar to an arena: allocator->alloc is provided, but realloc and dealloc
 * are NULL. We record allocations to free them manually after the test to
 * avoid leaks during unit test runs.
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

/* This test no longer relies on the internal test-only helper. We trigger
  growth using the public API `moves()` so the test exercises only
  exported behavior. */

/* Simple recording allocator context */
/* Recording allocator buffer */
#define REC_MAX 64
static void *rec_ptrs[REC_MAX];
static int rec_count_global = 0;

static void *test_recording_alloc(size_t size) {
  void *alloc_ptr = malloc(size);
  if (alloc_ptr && rec_count_global < REC_MAX) {
    rec_ptrs[rec_count_global++] = alloc_ptr;
  }
  return alloc_ptr;
}

static void test_free_recorded_allocs(void) {
  for (int i = 0; i < rec_count_global; ++i) {
    free(rec_ptrs[i]);
    rec_ptrs[i] = NULL;
  }
  rec_count_global = 0;
}

static enum theft_trial_res move_list_allocator_property(struct theft *thr,
                                                         void *arg) {
  (void)thr;
  (void)arg;

  /* Prepare a simple board with at least one legal move (starting pos works) */
  Board brd;
  if (board_from_fen(&brd, "8/8/8/8/8/8/8/4K2k w - - 0 1") != 0) {
    printf("FAIL: allocator test could not setup board\n");
    return THEFT_TRIAL_FAIL;
  }

  MoveListAllocator allocator = {
      .alloc = test_recording_alloc, .realloc = NULL, .dealloc = NULL};
  MoveList mlist;
  move_list_init_with_allocator(&mlist, &allocator);

  enum { TEST_INITIAL_CAP = 4 };
  int initial_cap = TEST_INITIAL_CAP;
  mlist.capacity = (size_t)initial_cap;
  mlist.moves = allocator.alloc(sizeof(Move) * mlist.capacity);
  if (!mlist.moves) {
    printf("FAIL: allocator test allocation failed\n");
    return THEFT_TRIAL_FAIL;
  }

  for (int i = 0; i < initial_cap; ++i) {
    Move sentinel_move = {0};
    sentinel_move.from_row = 100 + i;
    sentinel_move.from_col = 200 + i;
    sentinel_move.to_row = 300 + i;
    sentinel_move.to_col = 400 + i;
    mlist.moves[i] = sentinel_move;
  }
  mlist.count = mlist.capacity;

  if (!moves(&brd, &mlist)) {
    printf("FAIL: moves() failed during allocator test\n");
    test_free_recorded_allocs();
    move_list_free(&mlist);
    return THEFT_TRIAL_FAIL;
  }

  if (mlist.capacity != (size_t)initial_cap * 2) {
    printf("FAIL: allocator grow capacity unexpected (was %d now %zu)\n",
           initial_cap, mlist.capacity);
    move_list_free(&mlist);
    test_free_recorded_allocs();
    return THEFT_TRIAL_FAIL;
  } else {
    printf("PASS: allocator capacity doubled from %d to %zu\n", initial_cap,
           mlist.capacity);
  }

  if (rec_count_global < 2) {
    printf("FAIL: allocator did not record growth allocation\n");
    move_list_free(&mlist);
    test_free_recorded_allocs();
    return THEFT_TRIAL_FAIL;
  } else {
    printf("PASS: allocator recorded allocation during grow\n");
  }

  move_list_free(&mlist);
  test_free_recorded_allocs();
  return THEFT_TRIAL_PASS;
}

int run_move_list_allocator_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "move_list_allocator_property";
  cfg.prop1 = move_list_allocator_property;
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
