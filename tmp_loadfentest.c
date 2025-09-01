#include "board.h"
#include "movegen.h"
#include <stdio.h>

int main(void) {
  MoveList move_list;
  move_list_init(&move_list);
  load_fen("4k3/8/8/3pP3/8/8/3K4 w - d6 0 1");
  Board tmpb;
  board_copy(&tmpb, &engine_board);
  if (!moves(&tmpb, &move_list)) {
    printf("moves failed\n");
    return 1;
  }
  printf("moves count=%d\n", move_list.count);
  for (int i = 0; i < move_list.count; i++) {
    Move mv = move_list.moves[i];
    printf("move %d: from %d,%d to %d,%d cap=%d\n", i, mv.from_row, mv.from_col,
           mv.to_row, mv.to_col, mv.captured_piece);
  }
  move_list_free(&move_list);
  return 0;
}
