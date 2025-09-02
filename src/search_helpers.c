/**
 * @file search_helpers.c
 * @brief Helper implementations extracted from search.c
 *
 * These are pure helpers that operate using the public board/move APIs and do
 * not depend on internal search state such as alphabeta.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#include "search_helpers.h"
#include "movegen.h"
#include "board.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Check whether a UCI-style space-separated `searchmoves` string allows
 * the supplied `move`.
 *
 * @param searchmoves space-separated UCI moves or NULL
 * @param move pointer to Move to test
 * @return 1 if allowed, 0 otherwise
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
    size_t toklen = (size_t)(ptr - start);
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
 *
 * @param board pointer to Board to generate moves for
 * @param searchmoves NULL or space-separated UCI moves to filter by
 * @param out_ml pointer to MoveList to populate (initialized by caller)
 * @return 1 on success, 0 on failure (allocation error)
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
  for (int i = 0; i < out_ml->count; i++) {
    if (searchmoves_allows(searchmoves, &out_ml->moves[i])) {
      out_ml->moves[write_idx++] = out_ml->moves[i];
    }
  }
  out_ml->count = write_idx;
  return 1;
}

/**
 * @brief Build a space-separated PV string from a SearchResult into pvbuf.
 *
 * @param res pointer to SearchResult containing PV
 * @param pvbuf output buffer to receive the PV string
 * @param pvbufsz size of pvbuf in bytes
 */
void build_pv_string(const SearchResult *res, char *pvbuf, size_t pvbufsz) {
  if (!res || !pvbuf || pvbufsz == 0) {
    return;
  }
  size_t pvpos = 0;
  pvbuf[0] = '\0';
  char tmpstr[32];
  for (int i = 0; i < res->pv_length; i++) {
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
 *
 * @param search_board pointer to Board to inspect for legal moves
 * @return Move representing the fallback or an invalid Move if none
 */
Move fallback_select_move(Board *search_board) {
  Move fallback = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, 0, EP_NONE};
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
