/**
 * @file transposition.h
 * @brief Minimal transposition table API for Pokey.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef TRANSPOSITION_H
#define TRANSPOSITION_H

#include "board.h"
#include <stdint.h>

#define TT_SIZE (1 << 20) /* 1M entries; tune as needed */

typedef enum { TT_EXACT = 0, TT_LOWER = 1, TT_UPPER = 2 } TTEntryType;

typedef struct {
  uint64_t key;
  int depth;
  int score;
  uint32_t age;
  uint16_t best_move_from; /* compact move hint: from square index */
  uint16_t best_move_to;   /* compact move hint: to square index */
  uint8_t type;            /* TTEntryType stored as uint8_t */
} TTEntry;

/* Initialize and free the table */
void tt_init(void);
void tt_free(void);

/* Probe the table for a given key. Returns pointer to entry or NULL. */
TTEntry *tt_probe(uint64_t key);

/* Store an entry (simple replacement: prefer deeper entries) */
void tt_store(uint64_t key, int depth, int score, TTEntryType type,
              int from_idx, int to_idx);

/* Generate a zobrist key for a board - minimal, deterministic mix */
uint64_t board_zobrist_key(const Board *brd);

#endif /* TRANSPOSITION_H */
