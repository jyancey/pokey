/**
 * @file move_list.h
 * @brief Minimal MoveList API and allocator hooks.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef MOVE_LIST_H
#define MOVE_LIST_H

#include "board.h"
#include <stddef.h>

/**
 * @brief Allocator hooks for MoveList backing storage.
 *
 * Callers may provide custom allocation functions (for example, arena
 * allocators) or leave the allocator pointer NULL to use the system
 * malloc/realloc/free.
 */
typedef struct MoveListAllocator {
  void *(*alloc)(size_t size);
  void *(*realloc)(void *ptr, size_t size);
  void (*dealloc)(void *ptr);
} MoveListAllocator;

/**
 * @brief Container for an array of moves.
 */
typedef struct {
  Move *moves;
  size_t count;
  size_t capacity;
  MoveListAllocator *allocator;
} MoveList;

/* Lifecycle */
void move_list_init(MoveList *mlist);
void move_list_init_with_allocator(MoveList *mlist,
                                   MoveListAllocator *allocator);
void move_list_free(MoveList *mlist);
void move_list_reset(MoveList *mlist);

#endif /* MOVE_LIST_H */
