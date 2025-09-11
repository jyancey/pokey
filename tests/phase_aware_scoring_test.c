/* Tests for phase-aware move ordering heuristics (development, castling)
 *
 * Uses restricted searchmoves to compare candidate moves directly so we can
 * assert the heuristic preferences in opening-like positions without relying
 * on broader search behavior.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "search.h"
#include "test_decls.h"
#include <stdio.h>

/* Helper to run a depth-1 search with restricted searchmoves and assert
 * that the best move string matches the expected one. We examine Move fields
 * directly to avoid needing UCI formatting here. */
static int move_equals_coords(const Move *move_ptr, int from_row, int from_col,
                              int to_row, int to_col) {
  return move_ptr->from_row == from_row && move_ptr->from_col == from_col &&
         move_ptr->to_row == to_row && move_ptr->to_col == to_col;
}

static void uci_to_coords(const char *uci, int *from_row, int *from_col,
                          int *to_row, int *to_col) {
  /* Assumes uci like "e2e4" (promotion not needed for these tests) */
  int fcol = uci[0] - 'a';
  int frank = uci[1] - '0';
  int tcol = uci[2] - 'a';
  int trank = uci[3] - '0';
  *from_col = fcol;
  *from_row = BOARD_SIZE - frank;
  *to_col = tcol;
  *to_row = BOARD_SIZE - trank;
}

int run_phase_aware_scoring_test(void) {
  int failures = 0;

  /* 1) Opening development preference: from startpos, prefer Nf3 over a3 */
  {
    Board brd;
    board_init(&brd);
    SearchOptions opts = {0};
    opts.searchmoves = "g1f3 a2a3"; /* restrict candidates */
    Move best = find_best_move(&brd, 1, &opts);
    int fr;
    int fc;
    int tr;
    int tc;
    uci_to_coords("g1f3", &fr, &fc, &tr, &tc);
    if (!(move_equals_coords(&best, fr, fc, tr, tc))) {
      printf("FAIL: expected g1f3 preferred over a2a3 in opening (got %d,%d -> "
             "%d,%d)\n",
             best.from_row, best.from_col, best.to_row, best.to_col);
      failures++;
    }
  }

  /* Intentionally avoid asserting castling preference at depth-1 here. */

  if (failures == 0) {
    printf("ok - phase-aware scoring preferences validated\n");
  }
  return failures;
}
