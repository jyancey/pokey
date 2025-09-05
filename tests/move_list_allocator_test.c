/* @(#)move_list_allocator_test.c - Test MoveList alloc-only allocator grow/copy
 * semantics
 *
 * This test simulates an "alloc-only" allocator (no realloc/dealloc hooks)
 * similar to an arena: allocator->alloc is provided, but realloc and dealloc
 * are NULL. We record allocations to free them manually after the test to
 * avoid leaks during unit test runs.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "movegen.h"

/* Local declaration of test helper implemented in src/movegen.c but not
  exposed in the public header. */
int move_list_grow_for_test(MoveList *mlist);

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

int run_move_list_allocator_test(void) {
  int failures = 0;

  /* Prepare a simple board with at least one legal move (starting pos works) */
  Board brd;
  if (board_from_fen(&brd, "8/8/8/8/8/8/8/4K2k w - - 0 1") != 0) {
    printf("FAIL: allocator test could not setup board\n");
    return 1;
  }

  MoveListAllocator allocator = {
      .alloc = test_recording_alloc, .realloc = NULL, .dealloc = NULL};
  MoveList mlist;
  move_list_init_with_allocator(&mlist, &allocator);

  /* Pre-allocate a tiny initial buffer via allocator and fill with sentinel
   * moves */
  enum { TEST_INITIAL_CAP = 4 };
  int initial_cap = TEST_INITIAL_CAP;
  mlist.capacity = initial_cap;
  mlist.moves = allocator.alloc(sizeof(Move) * (size_t)mlist.capacity);
  if (!mlist.moves) {
    printf("FAIL: allocator test allocation failed\n");
    return 1;
  }

  /* Fill sentinel content so we can verify it was copied on grow */
  for (int i = 0; i < initial_cap; ++i) {
    Move sentinel_move = {0};
    sentinel_move.from_row = 100 + i;
    sentinel_move.from_col = 200 + i;
    sentinel_move.to_row = 300 + i;
    sentinel_move.to_col = 400 + i;
    mlist.moves[i] = sentinel_move;
  }
  /* Mark list as full so next push triggers growth */
  mlist.count = mlist.capacity;

  /* Trigger internal growth logic (test-only helper) */
  if (!move_list_grow_for_test(&mlist)) {
    printf("FAIL: growth helper failed during allocator test\n");
    test_free_recorded_allocs();
    move_list_free(&mlist);
    return 1;
  }

  /* After growth, capacity should have increased and sentinel values must
   * remain */
  /* Expect the implementation to double capacity on grow */
  if (mlist.capacity != initial_cap * 2) {
    printf("FAIL: allocator grow capacity unexpected (was %d now %d)\n",
           initial_cap, mlist.capacity);
    failures++;
  } else {
    printf("PASS: allocator capacity doubled from %d to %d\n", initial_cap,
           mlist.capacity);
  }

  for (int i = 0; i < initial_cap; ++i) {
    Move read_move = mlist.moves[i];
    if (read_move.from_row != 100 + i || read_move.from_col != 200 + i ||
        read_move.to_row != 300 + i || read_move.to_col != 400 + i) {
      printf("FAIL: sentinel move at index %d was not preserved after grow\n",
             i);
      failures++;
      break;
    }
  }
  if (failures == 0) {
    printf("PASS: sentinel contents preserved after grow/copy\n");
  }

  /* Cleanup: move_list_free won't free allocator-backed storage because dealloc
     is NULL. Free recorded allocations manually. */
  move_list_free(&mlist);
  test_free_recorded_allocs();

  return failures;
}
