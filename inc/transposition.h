/* @(#)transposition.h - Minimal transposition table API for Pokey.
 *
 * This file defines the API for a minimal transposition table used in the
 * Pokey chess engine. The transposition table stores previously evaluated board
 * positions to speed up the search process.
 *
 * For more information, see:
 * https://www.chessprogramming.org/Transposition_Table
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef TRANSPOSITION_H
#define TRANSPOSITION_H

#include "board.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TT_INDEX_BITS 20              /* log2(TT_SIZE) */
#define TT_SIZE (1u << TT_INDEX_BITS) /* 1M entries; tune as needed */

typedef enum { TT_EXACT = 0, TT_LOWER = 1, TT_UPPER = 2 } TTEntryType;

/**
 * @brief Represents a single entry in the transposition table.
 *
 * @details Each entry stores a Zobrist hash key, search depth, evaluation
 * score, age (for replacement strategies), best move hints, and the type of
 * entry (exact, lower bound, upper bound).
 *
 * @param key The Zobrist hash key for the board position.
 * @param depth The search depth at which this entry was recorded.
 * @param score The evaluation score for the position.
 * @param age An age counter to help with replacement strategies.
 * @param best_move_from The 'from' square index of the best move (if
 * available).
 * @param best_move_to The 'to' square index of the best move (if available).
 * @param type The type of entry (exact, lower bound, upper bound).
 */
typedef struct {
  uint64_t key;
  int depth;
  int score;
  uint32_t age;
  uint16_t best_move_from; /* compact move hint: from square index */
  uint16_t best_move_to;   /* compact move hint: to square index */
  uint8_t type;            /* TTEntryType stored as uint8_t */
} TTEntry;

void tt_init(void);
void tt_free(void);
TTEntry *tt_probe(uint64_t key);
void tt_store(uint64_t key, int depth, int score, TTEntryType type,
              int from_idx, int to_idx);
uint64_t board_zobrist_key(const Board *board);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* TRANSPOSITION_H */
