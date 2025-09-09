/* Standalone smoke test: ensure order_moves code path runs without crashing.
 * This test constructs a starting board, gathers root moves and performs a
 * shallow search by calling find_best_move with depth=1 which will trigger
 * move ordering. The test passes if no crash occurs and a best move is
 * returned.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "search.h"

/* Prototype exported for run_one harness */
int run_order_moves_test(void);
#include "movegen.h"
#include <stdio.h>

int run_order_moves_test(void) {
  Board brd;
  board_init(&brd);
  /* Apply e2e4 to create a typical early-game move list */
  Move mv_e2e4 = {6,     4, 4, 4, PAWN,
                  EMPTY, 0, 0, 0, EP_NONE}; /* e2e4 (0-index rows) */
  board_make_move(&brd, &mv_e2e4);

  SearchOptions opts = {0};
  Move best = find_best_move(&brd, 1, &opts);
  if (best.from_row == -1) {
    printf("not ok - find_best_move returned no move\n");
    return 1;
  }
  printf("ok - order_moves exercised via find_best_move (best move present)\n");
  return 0;
}
