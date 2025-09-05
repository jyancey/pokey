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

const char *piece_char(int piece_code) {
  if (piece_code == EMPTY) {
    return ".";
  }
  switch (get_piece_type(piece_code)) {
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
  MoveList move_list;
  move_list_init(&move_list);
  load_fen(fen);
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("Failed to build moves list for FEN (alloc failure): %s\n", fen);
      return;
    }
  }
  printf("FEN: %s\n", fen);
  printf("Generated %zu moves:\n", move_list.count);
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    printf("%d: %c%d -> %c%d  promo=%d captured=%s\n", i, 'a' + mov.from_col,
           BOARD_SIZE - mov.from_row, 'a' + mov.to_col, BOARD_SIZE - mov.to_row,
           mov.promotion,
           mov.captured_piece == EMPTY ? "." : piece_char(mov.captured_piece));
  }
  printf("\n");
  move_list_free(&move_list);
}

int main(void) {
  print_moves_for_fen("3r4/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  print_moves_for_fen("4r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  print_moves_for_fen("r7/P7/8/8/8/8/8/4K3 w - - 0 1");
  print_moves_for_fen("4r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
  return 0;
}
