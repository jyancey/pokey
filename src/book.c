/* @(#)book.c - Minimal opening book loader
 *
 * This file implements a minimal opening book loader for the chess engine.
 * The book is stored in a simple text format: FEN UCI_MOVE per non-empty line.
 * Not optimized for large books - simple chained hash table sufficient for
 * small hobby use. Stored strings are heap-allocated and freed on unload.
 *
 * Copyright (c) 2025 by John Yancey
 */

#include "book.h"
#include "movegen.h"
#include "uci_move.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Small fixed-size hash table for simplicity */
#define BOOK_BUCKETS 4096U
#define MAX_LINE 1024

typedef struct BookEntry {
  char *fen;
  /* For weighted moves we store a small list of MoveWeight entries per
   * FEN. For simplicity we keep them on the same BookEntry struct in a
   * linked-list of move nodes attached to the fen bucket. */
  struct MoveWeight {
    char *move;
    int weight;
    struct MoveWeight *next;
  } *moves;
  struct BookEntry *next;
} BookEntry;

static BookEntry *buckets[BOOK_BUCKETS];

/* FNV-1a constants named to avoid magic-number lint warnings */
static const unsigned FNV_OFFSET_BASIS = 2166136261U;
static const unsigned FNV_PRIME = 16777619U;

static unsigned fnv1a_hash(const char *str) {
  unsigned hash = FNV_OFFSET_BASIS;
  while (*str) {
    hash ^= (unsigned)(unsigned char)*str++;
    hash *= FNV_PRIME;
  }
  return hash;
}

/* Compare stored fen (which may be piece-placement only) to a queried fen.
 * Return 1 if they match exactly or if stored_fen matches the prefix of
 * queried_fen and the next character in queried_fen is a space. */
static int fen_equal_prefix(const char *stored_fen, const char *query_fen) {
  size_t sl = strlen(stored_fen);
  if (strcmp(stored_fen, query_fen) == 0) {
    return 1;
  }
  if (strncmp(stored_fen, query_fen, sl) == 0 && query_fen[sl] == ' ') {
    return 1;
  }
  return 0;
}

/* Hash a buffer of given length (non-NUL terminated region). */
static unsigned fnv1a_hash_len(const char *str, size_t len) {
  unsigned hash = FNV_OFFSET_BASIS;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (unsigned)(unsigned char)str[i];
    hash *= FNV_PRIME;
  }
  return hash;
}

/* Small helper: FNV-1a hash over a NUL-terminated UCI string. Kept at
 * file scope so it can be reused by multiple functions. */
static unsigned uci_hash_fn(const char *str_in) {
  unsigned hval = FNV_OFFSET_BASIS;
  const char *p = str_in;
  while (*p) {
    hval ^= (unsigned)(unsigned char)*p++;
    hval *= FNV_PRIME;
  }
  return hval;
}

/* Find a BookEntry matching fen; considers both the full-fen bucket and the
 * piece-placement-only prefix bucket (if fen contains spaces). Returns the
 * matching BookEntry or NULL. */
static BookEntry *find_entry_for_fen(const char *fen) {
  if (!fen) {
    return NULL;
  }
  unsigned full_idx = fnv1a_hash(fen) % BOOK_BUCKETS;
  BookEntry *iter = buckets[full_idx];
  while (iter) {
    if (fen_equal_prefix(iter->fen, fen)) {
      return iter;
    }
    iter = iter->next;
  }
  /* Try piece-placement prefix if present */
  const char *sp = strchr(fen, ' ');
  if (!sp) {
    return NULL;
  }
  size_t plen = (size_t)(sp - fen);
  unsigned pref_idx = fnv1a_hash_len(fen, plen) % BOOK_BUCKETS;
  iter = buckets[pref_idx];
  while (iter) {
    if (fen_equal_prefix(iter->fen, fen)) {
      return iter;
    }
    iter = iter->next;
  }
  return NULL;
}

/* helper: process a single non-empty line (returns 1 on inserted, 0 otherwise)
 */
static int book_process_line(char *line) {
  /* Trim leading space */
  char *ptr = line;
  while (*ptr == ' ' || *ptr == '\t') {
    ++ptr;
  }
  if (*ptr == '\0' || *ptr == '\n' || *ptr == '#') {
    return 0;
  }
  /* We'll parse tokens from the end so we can accept a full FEN (which
   * contains spaces) or a piece-placement-only key. Algorithm:
   *  - trim trailing whitespace/newline
   *  - find last token (could be weight or move)
   *  - if last token is numeric, treat it as weight and extract previous
   *    token as move; otherwise last token is move and no weight present
   *  - remaining prefix is the FEN key (may contain spaces)
   */
  /* Trim trailing whitespace/newline */
  char *end = ptr + strlen(ptr) - 1;
  while (end >= ptr &&
         (*end == '\n' || *end == '\r' || *end == ' ' || *end == '\t')) {
    *end = '\0';
    --end;
  }
  if (ptr[0] == '\0') {
    return 0;
  }
  /* Find last space to separate last token */
  char *last_space = NULL;
  for (char *q = end; q >= ptr; --q) {
    if (*q == ' ' || *q == '\t') {
      last_space = q;
      break;
    }
  }
  char *fen = NULL;
  char *move = NULL;
  char *weight_tok = NULL;
  if (!last_space) {
    /* Single token line (not useful) */
    return 0;
  }
  char *last_tok = last_space + 1;
  *last_space = '\0';
  /* Check if last_tok is numeric -> weight */
  int is_num = 1;
  for (char *c = last_tok; *c; ++c) {
    if (*c < '0' || *c > '9') {
      is_num = 0;
      break;
    }
  }
  if (is_num && last_tok[0] != '\0') {
    weight_tok = last_tok;
    /* find previous token (move) */
    char *prev_space = strrchr(ptr, ' ');
    if (!prev_space) {
      return 0;
    }
    move = prev_space + 1;
    *prev_space = '\0';
    fen = ptr;
  } else {
    /* last_tok is move */
    move = last_tok;
    fen = ptr;
  }
  /* Trim leading spaces of fen */
  while (*fen == ' ' || *fen == '\t') {
    fen++;
  }
  if (fen[0] == '\0' || move[0] == '\0') {
    return 0;
  }
  unsigned idx = fnv1a_hash(fen) % BOOK_BUCKETS;
  BookEntry *iter = buckets[idx];
  /* Search for existing entry for this FEN */
  while (iter) {
    if (fen_equal_prefix(iter->fen, fen)) {
      /* Existing FEN: check if move already present and sum weights */
      struct MoveWeight *mwptr = iter->moves;
      while (mwptr) {
        if (strcmp(mwptr->move, move) == 0) {
          int addw = 1;
          if (weight_tok) {
            addw = atoi(weight_tok);
            if (addw <= 0) {
              addw = 1;
            }
          }
          mwptr->weight += addw;
          return 1;
        }
        mwptr = mwptr->next;
      }
      /* Move not found; append new MoveWeight */
      struct MoveWeight *new_mw = (struct MoveWeight *)malloc(sizeof *new_mw);
      if (!new_mw) {
        return 0;
      }
      new_mw->move = strdup(move);
      new_mw->weight = weight_tok ? atoi(weight_tok) : 1;
      if (new_mw->weight <= 0) {
        new_mw->weight = 1;
      }
      new_mw->next = iter->moves;
      iter->moves = new_mw;
      return 1;
    }
    iter = iter->next;
  }
  /* No existing FEN entry: create one and attach the first move */
  BookEntry *entry = (BookEntry *)malloc(sizeof *entry);
  if (!entry) {
    return 0;
  }
  entry->fen = strdup(fen);
  entry->moves = NULL;
  entry->next = buckets[idx];
  buckets[idx] = entry;
  /* Add the first move */
  struct MoveWeight *firstmw = (struct MoveWeight *)malloc(sizeof *firstmw);
  if (!firstmw) {
    return 0;
  }
  firstmw->move = strdup(move);
  firstmw->weight = weight_tok ? atoi(weight_tok) : 1;
  if (firstmw->weight <= 0) {
    firstmw->weight = 1;
  }
  firstmw->next = NULL;
  entry->moves = firstmw;
  return 1;
}

int book_load(const char *path) {
  if (!path) {
    return 0;
  }
  FILE *filep = fopen(path, "r");
  if (!filep) {
    return 0;
  }
  char line[MAX_LINE];
  while (fgets(line, (int)sizeof line, filep)) {
    book_process_line(line);
  }
  fclose(filep);
  return 1;
}

const char *book_get(const char *fen) {
  if (!fen) {
    return NULL;
  }
  BookEntry *iter = find_entry_for_fen(fen);
  if (!iter) {
    return NULL;
  }
  /* no-op debug removed */
  /* Select the move with the highest weight */
  struct MoveWeight *mwptr = iter->moves;
  if (!mwptr) {
    return NULL;
  }
  struct MoveWeight *best = mwptr;
  mwptr = mwptr->next;
  while (mwptr) {
    if (mwptr->weight > best->weight) {
      best = mwptr;
    }
    mwptr = mwptr->next;
  }
  return best->move;
  return NULL;
}

const char *book_get_weighted_random(const char *fen) {
  if (!fen) {
    return NULL;
  }
  BookEntry *iter = find_entry_for_fen(fen);
  if (!iter) {
    return NULL;
  }
  /* Compute total weight */
  struct MoveWeight *mwptr = iter->moves;
  if (!mwptr) {
    return NULL;
  }
  int total = 0;
  while (mwptr) {
    total += mwptr->weight;
    mwptr = mwptr->next;
  }
  if (total <= 0) {
    return NULL;
  }
  uint32_t pick = arc4random_uniform((uint32_t)total);
  mwptr = iter->moves;
  int acc = 0;
  while (mwptr) {
    acc += mwptr->weight;
    if (pick < (uint32_t)acc) {
      return mwptr->move;
    }
    mwptr = mwptr->next;
  }
  return NULL;
  return NULL;
}

/* uci_move_to_child_index removed: mapping is done via a temporary hash
 * in book_get_weights_for_children to avoid repeated formatting loops. */

int book_get_weights_for_children(const char *fen, const MoveList *children,
                                  int *out_weights) {
  if (!fen || !children || !out_weights) {
    return 0;
  }
  BookEntry *iter = find_entry_for_fen(fen);
  if (!iter) {
    return 0;
  }
  /* Initialize all weights to zero */
  for (size_t i = 0; i < children->count; ++i) {
    out_weights[i] = 0;
  }
  /* Build a temporary hash map from UCI move string -> child index so we
   * can map book moves to children in roughly O(children + book_moves).
   * For small branching factors this is cheap and faster than repeated
   * formatting comparisons. */
  size_t tbl_size = 1;
  while (tbl_size < children->count * 2 + 1) {
    tbl_size <<= 1;
  }
  /* Each bucket stores index into children or -1 for empty */
  int *tbl_idx = (int *)malloc(sizeof(int) * tbl_size);
  if (!tbl_idx) {
    return 0;
  }
  for (size_t ii = 0; ii < tbl_size; ++ii) {
    tbl_idx[ii] = -1;
  }

  /* helper: use file-scope FNV-1a hash for the small UCI string */

  /* fill table */
  enum { UCI_BUF_SZ = 8 };
  char uci_buf[UCI_BUF_SZ];
  for (size_t i = 0; i < children->count; ++i) {
    format_uci_move(&children->moves[i], uci_buf, sizeof uci_buf);
    unsigned hash_val = uci_hash_fn(uci_buf);
    size_t pos = (size_t)(hash_val & (tbl_size - 1));
    /* linear probing */
    while (tbl_idx[pos] != -1) {
      pos = (pos + 1) & (tbl_size - 1);
    }
    tbl_idx[pos] = (int)i;
  }

  /* Now walk book moves and map into children via hash lookup */
  struct MoveWeight *mwptr = iter->moves;
  while (mwptr) {
    unsigned h2 = uci_hash_fn(mwptr->move);
    size_t pos2 = (size_t)(h2 & (tbl_size - 1));
    int found_index = -1;
    while (tbl_idx[pos2] != -1) {
      int child_index = tbl_idx[pos2];
      format_uci_move(&children->moves[child_index], uci_buf, sizeof uci_buf);
      if (strcmp(uci_buf, mwptr->move) == 0) {
        found_index = child_index;
        break;
      }
      pos2 = (pos2 + 1) & (tbl_size - 1);
    }
    if (found_index >= 0) {
      out_weights[found_index] += mwptr->weight;
    }
    mwptr = mwptr->next;
  }
  free(tbl_idx);
  return 1;
  return 0;
}

/* Seeded weighted selection: use a simple xorshift32 on seed to pick an index
 * deterministically for tests. */
static unsigned xorshift32_seed(unsigned *state_ptr) {
  unsigned v = *state_ptr;
  v ^= v << 13U;
  v ^= v >> 17U;
  v ^= v << 5U;
  *state_ptr = v ? v : 0x9E3779B9U;
  return *state_ptr;
}

const char *book_get_weighted_random_seeded(const char *fen, unsigned seed) {
  if (!fen) {
    return NULL;
  }
  BookEntry *iter = find_entry_for_fen(fen);
  if (!iter) {
    return NULL;
  }
  struct MoveWeight *mwptr = iter->moves;
  if (!mwptr) {
    return NULL;
  }
  int total = 0;
  while (mwptr) {
    total += mwptr->weight;
    mwptr = mwptr->next;
  }
  if (total <= 0) {
    return NULL;
  }
  unsigned state = seed ? seed : 0xC0FFEEU;
  uint32_t pick = xorshift32_seed(&state) % (uint32_t)total;
  mwptr = iter->moves;
  int acc = 0;
  while (mwptr) {
    acc += mwptr->weight;
    if (pick < (uint32_t)acc) {
      return mwptr->move;
    }
    mwptr = mwptr->next;
  }
  return NULL;
  return NULL;
}

void book_unload(void) {
  for (size_t i = 0; i < BOOK_BUCKETS; ++i) {
    BookEntry *iter = buckets[i];
    while (iter) {
      BookEntry *next = iter->next;
      /* free move weight list */
      struct MoveWeight *mwptr = iter->moves;
      while (mwptr) {
        struct MoveWeight *mnext = mwptr->next;
        free(mwptr->move);
        free(mwptr);
        mwptr = mnext;
      }
      free(iter->fen);
      free(iter);
      iter = next;
    }
    buckets[i] = NULL;
  }
}
