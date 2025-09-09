/* Lightweight test helpers: do not touch engine globals.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "test_helpers.h"
#include "board_fen.h"

int board_from_fen_local(Board *out, const char *fen) {
  if (!out || !fen) {
    return -1;
  }
  return board_from_fen(out, fen);
}

void copy_board_local(Board *dst, const Board *src) {
  if (!dst || !src) {
    return;
  }
  board_copy(dst, src);
}
