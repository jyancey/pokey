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

static TTEntry *tt_table = NULL;
static uint32_t tt_age = 1;

void tt_init(void) {
  if (tt_table) {
    return;
  }
  tt_table = calloc(TT_SIZE, sizeof(TTEntry));
  tt_age = 1;
}

void tt_free(void) {
  free(tt_table);
  tt_table = NULL;
}

static inline uint64_t mix_u64(uint64_t x) {
  x ^= x >> 33;
  x *= 0xff51afd7ed558ccdULL;
  x ^= x >> 33;
  x *= 0xc4ceb9fe1a85ec53ULL;
  x ^= x >> 33;
  return x;
}

uint64_t board_zobrist_key(const Board *brd) {
  /* Minimal but deterministic key: mix piece values and state bits */
  uint64_t h = 1469598103934665603ULL; /* FNV offset basis */
  for (int r = 0; r < BOARD_SIZE; ++r) {
    for (int c = 0; c < BOARD_SIZE; ++c) {
      int v = brd->squares[r][c];
      uint64_t mix = 0x9e3779b97f4a7c15ULL + (uint64_t)((r << 3) + c) +
                     (uint64_t)(v & 0xFF);
      h ^= mix;
      h = mix_u64(h);
    }
  }
  h ^= (uint64_t)brd->current_player;
  h = mix_u64(h);
  h ^= (uint64_t)brd->castling_rights;
  h = mix_u64(h);
  h ^= (uint64_t)(brd->en_passant_sq + 0x7f);
  h = mix_u64(h);
  return h;
}

TTEntry *tt_probe(uint64_t key) {
  if (!tt_table) {
    return NULL;
  }
  size_t idx = (size_t)(key & (TT_SIZE - 1));
  TTEntry *e = &tt_table[idx];
  if (e->key == key && e->depth >= 0) {
    return e;
  }
  return NULL;
}

void tt_store(uint64_t key, int depth, int score, TTEntryType type,
              int from_idx, int to_idx) {
  if (!tt_table) {
    return;
  }
  size_t idx = (size_t)(key & (TT_SIZE - 1));
  TTEntry *e = &tt_table[idx];
  /* Replace if slot empty or new depth is >= stored depth or age mismatch */
  if (e->key == 0 || depth >= e->depth || e->age != tt_age) {
    e->key = key;
    e->depth = depth;
    e->score = score;
    e->type = (uint8_t)type;
    e->best_move_from = (uint16_t)from_idx;
    e->best_move_to = (uint16_t)to_idx;
    e->age = tt_age;
  }
}

/* Note: age advancement can be added if multiple searches reuse the table.
 * For this minimal scaffold we omit the external API. */
