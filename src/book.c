/* @(#)book.c - Minimal opening book loader
 *
 * This file implements a minimal opening book loader for the chess engine.
 * Text format (one entry per non-empty line):
 *   <FEN> <UCI_MOVE> [WEIGHT]
 * Lines beginning with '#' are comments. Optional WEIGHT defaults to 1.
 * Piece-placement-only FEN prefixes are supported (match any full FEN
 * beginning with that piece placement + a space). Simple chained hash
 * table; suitable for tiny hobby books. All strings heap-allocated and
 * freed on unload.
 *
 * For more information on opening books in chess engines, see:
 * https://www.chessprogramming.org/Opening_Books
 *
 * Copyright (c) 2025 by John Yancey
 */

#include "book.h"
#include "constants.h"
#include "move_list.h"
#include "uci_move.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
  size_t stored_len = strlen(stored_fen);
  if (strcmp(stored_fen, query_fen) == 0) {
    return 1;
  }
  if (strncmp(stored_fen, query_fen, stored_len) == 0 &&
      query_fen[stored_len] == ' ') {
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

/* Small helpers to reduce parsing complexity in book_process_line. */
static char *skip_leading_ws(char *src) {
  while (*src == ' ' || *src == '\t') {
    ++src;
  }
  return src;
}

static void trim_trailing_ws(char *strbuf) {
  if (!strbuf || *strbuf == '\0') {
    return;
  }
  char *endp = strbuf + strlen(strbuf) - 1;
  while (endp >= strbuf &&
         (*endp == '\n' || *endp == '\r' || *endp == ' ' || *endp == '\t')) {
    *endp = '\0';
    --endp;
  }
}

static int is_numeric_str(const char *str) {
  if (!str || *str == '\0') {
    return 0;
  }
  for (const char *iter = str; *iter; ++iter) {
    if (*iter < '0' || *iter > '9') {
      return 0;
    }
  }
  return 1;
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
  const char *space_ptr = strchr(fen, ' ');
  if (!space_ptr) {
    return NULL;
  }
  size_t plen = (size_t)(space_ptr - fen);
  unsigned pref_idx = fnv1a_hash_len(fen, plen) % BOOK_BUCKETS;
  /* First, exact-match pass over prefix bucket (defensive: should rarely hit
   * because full FENs hash differently, but supports future normalization). */
  iter = buckets[pref_idx];
  BookEntry *scan = iter;
  while (scan) {
    if (strcmp(scan->fen, fen) == 0) {
      return scan; /* exact match wins */
    }
    scan = scan->next;
  }
  /* Second pass: allow stored piece-placement prefixes to match full FEN. */
  while (iter) {
    if (fen_equal_prefix(iter->fen, fen)) {
      return iter;
    }
    iter = iter->next;
  }
  return NULL;
}

/* Parse a single non-empty line into fen/move/weight; returns 1 on success */
static int split_line_into_fen_move_weight(char *line_buf, char **fen_out,
                                           char **move_out, char **weight_out) {
  if (!line_buf || !fen_out || !move_out || !weight_out) {
    return 0;
  }
  char *ptr = skip_leading_ws(line_buf);
  if (*ptr == '\0' || *ptr == '\n' || *ptr == '#') {
    return 0;
  }
  trim_trailing_ws(ptr);
  if (*ptr == '\0') {
    return 0;
  }
  char *end = ptr + strlen(ptr) - 1;
  char *last_space = NULL;
  for (char *scan = end; scan >= ptr; --scan) {
    if (*scan == ' ' || *scan == '\t') {
      last_space = scan;
      break;
    }
  }
  if (!last_space) {
    return 0;
  }
  char *last_tok = last_space + 1;
  *last_space = '\0';
  if (is_numeric_str(last_tok)) {
    *weight_out = last_tok;
    char *prev_space = strrchr(ptr, ' ');
    if (!prev_space) {
      return 0;
    }
    *move_out = prev_space + 1;
    *prev_space = '\0';
    *fen_out = ptr;
  } else {
    *weight_out = NULL;
    *move_out = last_tok;
    *fen_out = ptr;
  }
  *fen_out = skip_leading_ws(*fen_out);
  if ((*fen_out)[0] == '\0' || (*move_out)[0] == '\0') {
    return 0;
  }
  return 1;
}

/* helper: process a single non-empty line (returns 1 on inserted, 0 otherwise)
 */
/* NOTE: Cognitive complexity is above desired threshold; kept as-is for now
 * to prioritize functional repair after previous file corruption. Future
 * refactor can split weight update vs entry creation paths. */
static int book_process_line(char *line) {
  char *fen = NULL;
  char *move = NULL;
  char *weight_tok = NULL;
  if (!split_line_into_fen_move_weight(line, &fen, &move, &weight_tok)) {
    return 0;
  }
  unsigned idx = fnv1a_hash(fen) % BOOK_BUCKETS;
  BookEntry *iter = buckets[idx];
  while (iter) {
    if (fen_equal_prefix(iter->fen, fen)) {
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
      struct MoveWeight *new_mw = (struct MoveWeight *)malloc(sizeof *new_mw);
      if (!new_mw) {
        return 0;
      }
      new_mw->move = strdup(move);
      if (!new_mw->move) {
        free(new_mw);
        return 0;
      }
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
  BookEntry *entry = (BookEntry *)malloc(sizeof *entry);
  if (!entry) {
    return 0;
  }
  entry->fen = strdup(fen);
  if (!entry->fen) {
    free(entry);
    return 0;
  }
  entry->moves = NULL;
  entry->next = buckets[idx];
  buckets[idx] = entry;
  struct MoveWeight *firstmw = (struct MoveWeight *)malloc(sizeof *firstmw);
  if (!firstmw) {
    free(entry->fen);
    free(entry);
    return 0;
  }
  firstmw->move = strdup(move);
  if (!firstmw->move) {
    free(firstmw);
    free(entry->fen);
    free(entry);
    return 0;
  }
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
  char line[BOOK_LINE_MAX];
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
  struct MoveWeight *mwptr = iter->moves;
  if (!mwptr) {
    return NULL;
  }
  /* Return highest weight move (stable tie: first encountered). */
  struct MoveWeight *best = mwptr;
  mwptr = mwptr->next;
  while (mwptr) {
    if (mwptr->weight > best->weight) {
      best = mwptr;
    }
    mwptr = mwptr->next;
  }
  return best->move;
}

const char *book_get_weighted_random(const char *fen) {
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
  /* Use arc4random_uniform for uniform distribution without modulo bias */
  int pick = (int)arc4random_uniform((uint32_t)total);
  mwptr = iter->moves;
  int acc = 0;
  while (mwptr) {
    acc += mwptr->weight;
    if (pick < acc) {
      return mwptr->move;
    }
    mwptr = mwptr->next;
  }
  return NULL;
}

/* Helper: parse a UCI move string into a Move and compare against MoveList
 * entries. Returns 1 if move_str matches children->moves[i], writing the
 * corresponding index into out_index. Uses format_uci_move to compare.
 * This helper is conservative: returns 0 on parse failures. */
static int uci_move_to_child_index(const char *move_str,
                                   const MoveList *children, int *out_index) {
  if (!move_str || !children || !out_index) {
    return 0;
  }
  /* Accept optional leading piece letter before coordinate move, e.g.,
   * "Qe2e4" or "qe7e1q" (promotion). Strip a single leading [KQBNRkqbnr] */
  const char *cmp_str = move_str;
  if ((*cmp_str >= 'A' && *cmp_str <= 'Z') ||
      (*cmp_str >= 'a' && *cmp_str <= 'z')) {
    switch (*cmp_str) {
    case 'K':
    case 'Q':
    case 'B':
    case 'N':
    case 'R':
    case 'k':
    case 'q':
    case 'b':
    case 'n':
    case 'r':
      cmp_str++;
      break;
    default:
      /* leave cmp_str as-is */
      break;
    }
  }
  enum { UCI_BUF_SZ = 8 };
  char uci_buf[UCI_BUF_SZ];
  for (size_t ci = 0; ci < children->count; ++ci) {
    format_uci_move(&children->moves[ci], uci_buf, sizeof uci_buf);
    if (strcmp(uci_buf, cmp_str) == 0) {
      *out_index = (int)ci;
      return 1;
    }
  }
  return 0;
}

int book_get_weights_for_children(const char *fen, const MoveList *children,
                                  int *out_weights) {
  if (!fen || !children || !out_weights) {
    return 0;
  }
  BookEntry *iter = find_entry_for_fen(fen);
  if (!iter) {
    return 0; /* No entry: caller can treat as all zero */
  }
  for (size_t i = 0; i < children->count; ++i) {
    out_weights[i] = 0;
  }
  struct MoveWeight *mwptr = iter->moves;
  while (mwptr) {
    int child_idx = -1;
    if (uci_move_to_child_index(mwptr->move, children, &child_idx)) {
      if (child_idx >= 0 && (size_t)child_idx < children->count) {
        out_weights[child_idx] += mwptr->weight;
      }
    }
    mwptr = mwptr->next;
  }
  return 1;
}

/* Seeded weighted selection: use a simple xorshift32 on seed to pick an index
 * deterministically for tests. */
static unsigned xorshift32_seed(unsigned *state_ptr) {
  enum { XOR_A = 13U, XOR_B = 17U, XOR_C = 5U };
  const unsigned GOLDEN_RATIO = 0x9E3779B9U;
  unsigned state_val = *state_ptr;
  state_val ^= state_val << XOR_A;
  state_val ^= state_val >> XOR_B;
  state_val ^= state_val << XOR_C;
  *state_ptr = state_val ? state_val : GOLDEN_RATIO;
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
  const unsigned DEFAULT_SEED = 0xC0FFEEU;
  unsigned state = seed ? seed : DEFAULT_SEED;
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
}

void book_unload(void) {
  for (size_t i = 0; i < BOOK_BUCKETS; ++i) {
    BookEntry *iter = buckets[i];
    while (iter) {
      BookEntry *next = iter->next;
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
