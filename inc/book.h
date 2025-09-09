/* @(#)book.h - Minimal opening book API.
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

int book_load(const char *path);
const char *book_get(const char *fen);
const char *book_get_weighted_random(const char *fen);
int book_get_weights_for_children(const char *fen, const MoveList *children,
                                  int *out_weights);
const char *book_get_weighted_random_seeded(const char *fen, unsigned seed);
void book_unload(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOOK_H */
