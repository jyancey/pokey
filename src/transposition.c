/* @(#)transposition.c - Minimal transposition table implementation.
 *
 * Provides a simple fixed-size transposition table with a basic
 * replacement policy (prefer deeper entries) and a deterministic
 * zobrist-like key generator suitable for initial integration and tests.
 *
 * Copyright (C) 2025 John Yancey
 */

#include "transposition.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Named constants to avoid magic numbers in hashing and indexing logic. */
static const uint64_t HASH_MIX_CONST1 =
    0xff51afd7ed558ccdULL; /* MurmurHash3 mix const */
static const uint64_t HASH_MIX_CONST2 =
    0xc4ceb9fe1a85ec53ULL;            /* MurmurHash3 mix const */
static const int HASH_MIX_SHIFT = 33; /* right shift distance */
static const uint64_t FNV64_OFFSET_BASIS =
    1469598103934665603ULL; /* FNV-1a offset */
static const uint64_t GOLDEN_RATIO_64 = 0x9e3779b97f4a7c15ULL; /* 2^64 / phi */
static const uint64_t BYTE_MASK_8 = 0xFFULL;                   /* 8-bit mask */
static const uint64_t EN_PASSANT_SALT = 0x7fULL;               /* small salt */
static const size_t TT_INDEX_MASK = (size_t)(TT_SIZE - 1); /* mask for index */

static TTEntry *tt_table = NULL;
static const uint32_t TT_INITIAL_AGE = 1U;
static const uint64_t TT_EMPTY_KEY = 0ULL;
static uint32_t tt_age = TT_INITIAL_AGE;

/**
 * @brief Initializes the transposition table.
 */
void tt_init(void) {
  if (tt_table) {
    return;
  }
  tt_table = calloc(TT_SIZE, sizeof(TTEntry));
  tt_age = TT_INITIAL_AGE;
}

/**
 * @brief Frees the transposition table.
 */
void tt_free(void) {
  free(tt_table);
  tt_table = NULL;
}

/**
 * @brief Mixes a 64-bit integer using a series of bitwise operations.
 *
 * @param value The input integer to mix.
 * @return uint64_t The mixed output integer.
 */
static inline uint64_t mix_u64(uint64_t value) {
  value ^= value >> HASH_MIX_SHIFT;
  value *= HASH_MIX_CONST1;
  value ^= value >> HASH_MIX_SHIFT;
  value *= HASH_MIX_CONST2;
  value ^= value >> HASH_MIX_SHIFT;
  return value;
}

/**
 * @brief Computes a Zobrist key for the given board position.
 * @details This function generates a Zobrist hash key for the provided
 * board position by mixing piece placements and state information. The key
 * is designed to be reasonably unique for different board states to help
 * with transposition table lookups.
 *
 * @param board The board to compute the key for.
 * @return hash The computed uint64_t Zobrist key.
 */
uint64_t board_zobrist_key(const Board *board) {
  /* Minimal but deterministic key: mix piece values and state bits */
  uint64_t hash = FNV64_OFFSET_BASIS; /* FNV offset basis */
  for (int row = 0; row < BOARD_SIZE; ++row) {
    for (int col = 0; col < BOARD_SIZE; ++col) {
      int piece_value = board->squares[row][col];
      /* Avoid precedence warnings by computing components explicitly. */
      const int square_index = (row * BOARD_SIZE) + col;
      const uint64_t index_component = (uint64_t)square_index;
      const uint64_t piece_component = ((uint64_t)piece_value) & BYTE_MASK_8;
      uint64_t mixed = GOLDEN_RATIO_64 + index_component + piece_component;
      hash ^= mixed;
      hash = mix_u64(hash);
    }
  }
  hash ^= (uint64_t)board->current_player;
  hash = mix_u64(hash);
  hash ^= (uint64_t)board->castling_rights;
  hash = mix_u64(hash);
  hash ^= (uint64_t)((uint64_t)board->en_passant_sq + EN_PASSANT_SALT);
  hash = mix_u64(hash);
  return hash;
}

/**
 * @brief Probes the transposition table for a given Zobrist key.
 * @details This function looks up the transposition table using the provided
 * Zobrist key and returns a pointer to the matching entry if found. If no
 * matching entry exists, it returns NULL.
 *
 * @param key The Zobrist key to probe.
 * @return TTEntry* A pointer to the matching transposition table entry, or NULL
 * if not found.
 */
TTEntry *tt_probe(uint64_t key) {
  if (!tt_table) {
    return NULL;
  }
  size_t entry_index = (size_t)(key & TT_INDEX_MASK);
  TTEntry *entry = &tt_table[entry_index];
  if (entry->key == key && entry->depth >= 0) {
    return entry;
  }
  return NULL;
}

/**
 * @brief Stores a transposition table entry.
 * @details This function stores an entry in the transposition table
 * using the provided parameters. It uses a simple replacement strategy
 * that prefers deeper entries and updates the age of the entry.
 *
 * @param key The Zobrist key for the entry.
 * @param depth The search depth of the entry.
 * @param score The evaluation score of the entry.
 * @param type The type of the entry (e.g., exact, lower bound, upper bound).
 * @param from_idx The starting square index for the best move.
 * @param to_idx The ending square index for the best move.
 */
void tt_store(uint64_t key, int depth, int score, TTEntryType type,
              int from_idx, int to_idx) {
  if (!tt_table) {
    return;
  }
  size_t entry_index = (size_t)(key & TT_INDEX_MASK);
  TTEntry *entry = &tt_table[entry_index];
  /* Replace if slot empty or new depth is >= stored depth or age mismatch */
  if (entry->key == TT_EMPTY_KEY || depth >= entry->depth ||
      entry->age != tt_age) {
    entry->key = key;
    entry->depth = depth;
    entry->score = score;
    entry->type = (uint8_t)type;
    entry->best_move_from = (uint16_t)from_idx;
    entry->best_move_to = (uint16_t)to_idx;
    entry->age = tt_age;
  }
}
