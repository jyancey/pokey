/* @(#)movegen.h - Move generation public API
 *
 * Public headers for move generation. This file defines the MoveList type
 * and declares the board-aware per-piece generators and the top-level
 * `moves` function. Generators append pseudo-legal moves into a MoveList
 * which callers can filter to create a final legal-move list.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

/**
 * @struct MoveList
 * @brief Dynamic container for Move objects produced by generators
 *
 * Members:
 * - moves: pointer to allocated Move array (may be NULL until first use)
 * - count: number of valid entries in `moves`
 * - capacity: allocated capacity of `moves`
 * - allocator: optional pointer to MoveListAllocator hooks (may be NULL)
 * If allocator is NULL, the default malloc/realloc/free are used.
 */
typedef struct {
  Move *moves;
  int count;
  int capacity;
  struct MoveListAllocator *allocator;
} MoveList;

/**
 * @struct MoveListAllocator
 * @brief Allocator hooks structure for MoveList transient allocations.
 * Members:
 * - alloc: function pointer to allocate memory
 * - realloc: function pointer to resize allocation (may be NULL)
 * - dealloc: function pointer to free memory (may be NULL)
 * If all hooks are NULL, the default malloc/realloc/free are used.
 */
typedef struct MoveListAllocator {
  void *(*alloc)(size_t size);
  void *(*realloc)(void *ptr, size_t size);
  void (*dealloc)(void *ptr);
} MoveListAllocator;

/**
 * @brief Initialize an existing MoveList to an empty state.
 *
 * @param mlist pointer to MoveList to initialize (NULL accepted as no-op)
 */
void move_list_init(MoveList *mlist);
/** Initialize with custom allocator hooks (allocator may be NULL). */
void move_list_init_with_allocator(MoveList *mlist,
                                   MoveListAllocator *allocator);

/**
 * @brief Free any internal storage of a MoveList and reset to empty.
 *
 * @param mlist pointer to MoveList to free (NULL accepted as no-op)
 */
void move_list_free(MoveList *mlist);

/**
 * @brief Reset a MoveList for reuse without freeing its backing storage.
 *
 * Useful when the MoveList is backed by an arena allocator; callers can
 * clear the count and reuse storage without triggering deallocation.
 */
void move_list_reset(MoveList *mlist);

/* Test helper: trigger internal growth logic for a MoveList. Returns 1 on
  success, 0 on allocation failure. Exposed for unit tests. */
/* move_list_grow_for_test is a test-only helper implemented in src/movegen.c
  and intentionally not exposed in the public header. Tests should declare
  it locally if they need to call it. */

/**
 * @brief Generate all legal moves for the side to move in @c brd and append
 * them to @c move_list.
 *
 * @param brd pointer to Board to generate moves for
 * @param move_list pointer to initialized MoveList to append moves into
 * @return 1 on success, 0 on allocation failure
 */
int moves(const Board *brd, MoveList *move_list);

#endif
