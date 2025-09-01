#include "board.h"
#include "movegen.h"
#include <stdio.h>

int main(void) {
  Board b;
  const char *fen = "4k3/8/8/3pP3/8/8/3K4 w - d6 0 1";
  if (board_from_fen(&b, fen) != 0) {
    printf("board_from_fen failed\n");
    return 1;
  }
  printf("en_passant_sq=%d\n", b.en_passant_sq);
  MoveList ml;
  move_list_init(&ml);
  if (!moves(&b, &ml)) {
    printf("moves() failed\n");
    return 1;
  }
  printf("moves count=%d\n", ml.count);
  for (int i = 0; i < ml.count; i++) {
    Move mv = ml.moves[i];
    printf("move %d: from %d,%d to %d,%d promo=%d captured=%d\n", i,
           mv.from_row, mv.from_col, mv.to_row, mv.to_col, mv.promotion,
           mv.captured_piece);
  }
  move_list_free(&ml);
  return 0;
}
