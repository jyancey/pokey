/**
 * @file book.h
 * @brief Minimal opening book API.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef BOOK_H
#define BOOK_H

#include "move_list.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Small fixed-size hash table for simplicity */
#define BOOK_BUCKETS 4096U
#define MAX_LINE 1024

/**
 * @brief Book entry storing a FEN and associated weighted moves.
 */
typedef struct BookEntry {
  char *fen;
  struct MoveWeight {
    char *move;
    int weight;
    struct MoveWeight *next;
  } *moves;
  struct BookEntry *next;
} BookEntry;

/**
 * @brief Load a book file. Returns 1 on success, 0 on failure.
 */
int book_load(const char *path);

/**
 * @brief Return a pointer to a nul-terminated UCI move string for the given
 * FEN, or NULL if no book move is found. The returned pointer is owned by the
 * book module and remains valid until book_unload() is called.
 */
const char *book_get(const char *fen);

/**
 * @brief Return a randomly selected UCI move for the given FEN, weighted by the
 * configured weights in the loaded book. Returns NULL if no entry found.
 * The returned pointer is owned by the book module. Uses the C library
 * rand() for randomness; callers may seed srand() for deterministic tests.
 */
const char *book_get_weighted_random(const char *fen);

/**
 * @brief Fill an integer array `out_weights` with per-child weights for the
 * given FEN where `children` is the engine MoveList for the current node. The
 * caller must provide an array at least `children->count` long. Returns 1 on
 * success (weights written, zero for missing moves) or 0 on error/no entry.
 */
int book_get_weights_for_children(const char *fen, const MoveList *children,
                                  int *out_weights);

/**
 * @brief Deterministic, seeded weighted selection for tests: like
 * book_get_weighted_random but uses a caller-provided 32-bit seed so tests
 * can assert deterministic outcomes. Returns NULL if no entry found.
 */
const char *book_get_weighted_random_seeded(const char *fen, unsigned seed);

/**
 * @brief Unload and free any book data. Safe to call multiple times.
 */
void book_unload(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOK_H */
