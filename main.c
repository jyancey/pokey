/* main.c - Entry point for the chess engine
 *
 * This file initializes the chess board and starts the UCI loop.
 */
#include "board.h"
#include "uci.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  /* init_board(); */
  uci_loop();
  return 0;
}
