/**
 * @file main.c
 * @brief Entry point for the Pokey chess engine
 *
 * main.c contains the program entry point. It initializes any global or
 * process-wide resources and transfers control to the UCI protocol loop
 * implemented in `uci.c`. The file is intentionally small and delegates
 * most functionality to other modules (board, search, uci).
 *
 * @copyright Copyright (C) 2025 John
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
