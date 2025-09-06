/* @(#)search_helpers.c - Helper functions for search.c
 *
 * These are pure helpers that operate using the public board/move APIs and do
 * not depend on internal search state.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "search_helpers.h"
#include "board.h"
#include "movegen.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Check whether a UCI-style space-separated `searchmoves` string allows
 * the supplied `move`.
 */
int searchmoves_allows(const char *searchmoves, const Move *move) {
  if (!searchmoves || searchmoves[0] == '\0') {
    return 1;
  }
  enum { UCI_MOVE_BUFSZ = 8 };
  char buf[UCI_MOVE_BUFSZ];
  int num_chars =
      snprintf(buf, sizeof(buf), "%c%c%c%c", 'a' + move->from_col,
               (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
               (char)('0' + (BOARD_SIZE - move->to_row)));
  if (num_chars <= 0) {
    return 0;
  }
  const char *ptr = searchmoves;
  size_t len = (size_t)num_chars;
  while (*ptr) {
    while (*ptr == ' ') {
      ptr++;
    }
    if (*ptr == '\0') {
      break;
    }
    const char *start = ptr;
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
    /* Use ptrdiff_t for the pointer difference and clamp to size_t to
     * avoid accidental negative-to-unsigned casts if inputs are malformed. */
    ptrdiff_t tdiff = ptr - start;
    size_t toklen;
    if (tdiff < 0) {
      toklen = 0;
    } else {
      toklen = (size_t)tdiff;
    }
    if (toklen == len && strncmp(start, buf, len) == 0) {
      return 1;
    }
    if (*ptr == ' ') {
      ptr++;
    }
  }
  return 0;
}

/**
 * @brief Collect root moves into `out_ml` and filter by `searchmoves` if
 * non-NULL.
 */
int collect_and_filter_root_moves(const Board *board, const char *searchmoves,
                                  MoveList *out_ml) {
  move_list_init(out_ml);
  if (!moves(board, out_ml)) {
    return 0;
  }
  if (!searchmoves || searchmoves[0] == '\0') {
    return 1;
  }
  int write_idx = 0;
  for (size_t i = 0; i < out_ml->count; i++) {
    if (searchmoves_allows(searchmoves, &out_ml->moves[i])) {
      out_ml->moves[write_idx++] = out_ml->moves[i];
    }
  }
  out_ml->count = (size_t)write_idx;
  return 1;
}

/**
 * @brief Build a space-separated PV string from a SearchResult into pvbuf.
 */
void build_pv_string(const SearchResult *res, char *pvbuf, size_t pvbufsz) {
  if (!res || !pvbuf || pvbufsz == 0) {
    return;
  }
  size_t pvpos = 0;
  pvbuf[0] = '\0';
  char tmpstr[32];
  /* Clamp pv_length to the PV_SIZE declared in the public header to avoid
   * reading beyond the array if a SearchResult is corrupted. */
  int max_moves = res->pv_length;
  if (max_moves < 0) {
    max_moves = 0;
  }
  if (max_moves > PV_SIZE) {
    max_moves = PV_SIZE;
  }
  for (int i = 0; i < max_moves; i++) {
    Move pv_move = res->pv[i];
    if (pv_move.from_row == -1) {
      break;
    }
    int nbytes = snprintf(
        tmpstr, sizeof(tmpstr), "%c%c%c%c", 'a' + pv_move.from_col,
        (char)('0' + (BOARD_SIZE - pv_move.from_row)), 'a' + pv_move.to_col,
        (char)('0' + (BOARD_SIZE - pv_move.to_row)));
    if (nbytes <= 0) {
      continue;
    }
    /* Sanitize tmpstr: only allow printable ASCII (space..~). Replace
     * non-printable bytes with '?' to avoid emitting invalid UTF-8. */
    for (int t = 0; t < nbytes; t++) {
      unsigned char c = (unsigned char)tmpstr[t];
      if (c < 0x20 || c > 0x7e) {
        tmpstr[t] = '?';
      }
    }
    if (pvpos + (size_t)nbytes + 2 >= pvbufsz) {
      break;
    }
    memcpy(pvbuf + pvpos, tmpstr, (size_t)nbytes);
    pvpos += (size_t)nbytes;
    if (i < res->pv_length - 1) {
      pvbuf[pvpos++] = ' ';
    }
    pvbuf[pvpos] = '\0';
  }
}

/**
 * @brief Choose a fallback move (first legal move) from `search_board` or an
 * invalid Move if none.
 */
Move fallback_select_move(Board *search_board) {
  Move fallback = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, 0, EP_NONE};
  MoveList move_list_local;
  move_list_init(&move_list_local);
  if (moves(search_board, &move_list_local)) {
    if (move_list_local.count > 0) {
      fallback = move_list_local.moves[0];
    }
  }
  move_list_free(&move_list_local);
  return fallback;
}
