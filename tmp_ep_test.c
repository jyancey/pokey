#include "board.h"
#include <stdio.h>

int main(void) {
  Board b;
  const char *fen = "3r4/8/8/3pP3/8/8/3K4 w - d6 0 1";
  int res = board_from_fen(&b, fen);
  printf("board_from_fen returned %d\n", res);
  printf("en_passant_sq=%d\n", b.en_passant_sq);
  printf("square at from_row=3 col=3 = %d\n", b.squares[3][3]);
  printf("square at from_row=3 col=4 = %d\n", b.squares[3][4]);
  return 0;
}
