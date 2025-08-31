/* @(#)print_moves.c - Test helper: print moves
 *
 * Small utility used by test suites to pretty-print moves and move lists to
 * stdout. Kept minimal and used only by test code.
 *
 * Copyright (C) 2025 John
 */
#include "board.h"
#include "movegen.h"
#include <stdio.h>

const char *piece_char(int p) {
  if (p == EMPTY)
    return ".";
  switch (get_piece_type(p)) {
  case PAWN:
    return "P";
  case KNIGHT:
    return "N";
  case BISHOP:
    return "B";
  case ROOK:
    return "R";
  case QUEEN:
    return "Q";
  case KING:
    return "K";
  }
  return "?";
}

void print_moves_for_fen(const char *fen) {
  MoveList ml;
  move_list_init(&ml);
  load_fen(fen);
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!moves(&tmpb, &ml)) {
      printf("Failed to build moves list for FEN (alloc failure): %s\n", fen);
      return;
    }
  }
  printf("FEN: %s\n", fen);
  printf("Generated %d moves:\n", ml.count);
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    printf("%d: %c%d -> %c%d  promo=%d captured=%s\n", i, 'a' + m.from_col,
           8 - m.from_row, 'a' + m.to_col, 8 - m.to_row, m.promotion,
           m.captured_piece == EMPTY ? "." : piece_char(m.captured_piece));
  }
  printf("\n");
  move_list_free(&ml);
}

int main(void) {
  print_moves_for_fen("3r4/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  print_moves_for_fen("4r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  print_moves_for_fen("r7/P7/8/8/8/8/8/4K3 w - - 0 1");
  print_moves_for_fen("4r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
  return 0;
}
