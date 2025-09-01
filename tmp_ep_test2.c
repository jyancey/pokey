#include "board.h"
#include <stdio.h>

int main(void) {
  Board b;
  const char *fen = "4k3/8/8/3pP3/8/8/3K4 w - d6 0 1";
  int r = board_from_fen(&b, fen);
  printf("board_from_fen returned=%d en_passant_sq=%d\n", r, b.en_passant_sq);
  return 0;
}
