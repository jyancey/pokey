/**
 * @file uci_test.c
 * @brief Unit tests for UCI position parsing and ucinewgame handling.
 *
 * Tests for uci_parse_position, uci_apply_moves, and handle_ucinewgame.
 * These are lightweight checks following existing test conventions.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include "uci.h"
#include "uci_position.h"
#include <stdio.h>
#include <string.h>

static enum theft_trial_res uci_property(struct theft *thr, void *env) {
  (void)thr;
  (void)env;
  Board b;
  char moves[MOVES_BUF_SIZE];
  if (uci_parse_position("position startpos", &b, moves, sizeof(moves)) != 0) {
    printf("uci_parse_position(startpos) failed\n");
    return THEFT_TRIAL_FAIL;
  }
  int kr, kc;
  if (!find_king_position_board(&b, WHITE, &kr, &kc) || kr != 7 || kc != 4) {
    printf("startpos king position unexpected: %d,%d\n", kr, kc);
    return THEFT_TRIAL_FAIL;
  }
  if (uci_parse_position("position startpos moves e2e4 e7e5", &b, moves,
                         sizeof(moves)) != 0) {
    printf("uci_parse_position(startpos moves) failed\n");
    return THEFT_TRIAL_FAIL;
  }
  if (moves[0] == '\0') {
    printf("uci_parse_position did not return moves string\n");
    return THEFT_TRIAL_FAIL;
  }
  if (uci_apply_moves(&b, moves) != 0) {
    printf("uci_apply_moves failed on e2e4 e7e5\n");
    return THEFT_TRIAL_FAIL;
  }
  int piece_on_e4 = b.squares[BOARD_SIZE - 4][4];
  if (!is_white_piece(piece_on_e4) || get_piece_type(piece_on_e4) != PAWN) {
    printf("expected white pawn on e4 after moves, got %d\n", piece_on_e4);
    return THEFT_TRIAL_FAIL;
  }
  Board saved;
  board_copy(&saved, &engine_board);
  engine_board.squares[6][4] = EMPTY;
  handle_ucinewgame();
  int post_piece = engine_board.squares[6][4];
  if (post_piece == EMPTY) {
    printf("handle_ucinewgame did not reset engine_board\n");
    return THEFT_TRIAL_FAIL;
  }
  return THEFT_TRIAL_PASS;
}

int run_uci_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "uci_property";
  cfg.prop1 = uci_property;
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
