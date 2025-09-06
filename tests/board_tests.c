/* @(#)board_tests.c - Board unit tests
 *
 * Unit tests for board initialization, piece placement, and basic board
 * operations. These tests validate the board representation and helper
 * functions used throughout the engine.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <string.h>

static enum theft_trial_res board_property(struct theft *t, void *env) {
  (void)t;
  (void)env;
  Board b;
  const char *startfen =
      "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  if (board_from_fen(&b, startfen) != 0) {
    printf("board_from_fen failed for startpos\n");
    return THEFT_TRIAL_FAIL;
  }
  int row, col;
  if (!find_king_position_board(&b, WHITE, &row, &col) || row != 7 ||
      col != 4) {
    printf("White king not in expected square after FEN parse: %d,%d\n", row,
           col);
    return THEFT_TRIAL_FAIL;
  }
  if (!find_king_position_board(&b, BLACK, &row, &col) || row != 0 ||
      col != 4) {
    printf("Black king not in expected square after FEN parse: %d,%d\n", row,
           col);
    return THEFT_TRIAL_FAIL;
  }
  Board b2;
  board_copy(&b2, &b);
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      if (b.squares[r][c] != b2.squares[r][c]) {
        printf("board_copy mismatch at %d,%d\n", r, c);
        return THEFT_TRIAL_FAIL;
      }
    }
  }
  b2.squares[6][0] = EMPTY; /* remove a pawn in copy */
  if (b.squares[6][0] == EMPTY) {
    printf("board_copy appears to share storage with source\n");
    return THEFT_TRIAL_FAIL;
  }
  return THEFT_TRIAL_PASS;
}

int run_board_tests(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "board_property";
  cfg.prop1 = board_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = 0;
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
