/* Tests for search_helpers.c parsing/formatting helpers
 *
 * Copyright (C) 2025 John Yancey
 */
#include "../inc/board.h"
#include "../inc/search_helpers.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <string.h>

static Move make_move_from_uci(const char *uci) {
  /* uci: e.g. "e2e4" */
  Move mov = {0};
  if (!uci || strlen(uci) < 4) {
    mov.from_row = -1;
    return mov;
  }
  int from_col = uci[0] - 'a';
  int from_rank = uci[1] - '0';
  int to_col = uci[2] - 'a';
  int to_rank = uci[3] - '0';
  mov.from_col = from_col;
  mov.from_row = BOARD_SIZE - from_rank;
  mov.to_col = to_col;
  mov.to_row = BOARD_SIZE - to_rank;
  mov.piece = 0;
  mov.captured_piece = 0;
  mov.promotion = 0;
  mov.prev_castling_rights = 0;
  mov.prev_en_passant_sq = EP_NONE;
  return mov;
}

static enum theft_trial_res search_helpers_property(struct theft *ctx,
                                                    void *env) {
  (void)ctx;
  (void)env;
  int failures = 0;

  /* searchmoves_allows tests */
  Move mv1 = make_move_from_uci("e2e4");
  if (!searchmoves_allows(NULL, &mv1)) {
    printf("FAIL: searchmoves_allows(NULL) should allow\n");
    failures++;
  }
  if (!searchmoves_allows("", &mv1)) {
    printf("FAIL: searchmoves_allows(\"\") should allow empty string\n");
    failures++;
  }
  if (!searchmoves_allows("e2e4 e7e5", &mv1)) {
    printf("FAIL: searchmoves_allows should find e2e4\n");
    failures++;
  }
  if (searchmoves_allows("e7e5", &mv1)) {
    printf("FAIL: searchmoves_allows should not find e2e4 in e7e5\n");
    failures++;
  }

  /* build_pv_string tests */
  SearchResult res = {0};
  res.pv_length = 2;
  res.pv[0] = mv1;
  res.pv[1] = make_move_from_uci("e7e5");
  enum { PV_STR_MULT = 6 };
  char pvbuf[PV_SIZE * PV_STR_MULT] = {0};
  build_pv_string(&res, pvbuf, sizeof(pvbuf));
  if (strcmp(pvbuf, "e2e4 e7e5") != 0) {
    printf("FAIL: build_pv_string expected 'e2e4 e7e5', got '%s'\n", pvbuf);
    failures++;
  }

  /* Edge-case tests: collect_and_filter_root_moves and fallback_select_move */
  Board brd;
  board_init(&brd);
  MoveList move_list_local;
  move_list_init(&move_list_local);
  if (!collect_and_filter_root_moves(&brd, "e2e4", &move_list_local)) {
    printf(
        "FAIL: collect_and_filter_root_moves returned failure on startpos\n");
    failures++;
  } else {
    if (move_list_local.count == 0) {
      printf("FAIL: collect_and_filter_root_moves filtered out all moves for "
             "e2e4\n");
      failures++;
    }
  }
  move_list_free(&move_list_local);

  Board mate_board;
  board_init(&mate_board);
  const char *moves_seq[] = {"f2f3", "e7e5", "g2g4", "d8h4"};
  for (size_t i = 0; i < sizeof(moves_seq) / sizeof(moves_seq[0]); ++i) {
    Move move_local = make_move_from_uci(moves_seq[i]);
    move_local.piece =
        mate_board.squares[move_local.from_row][move_local.from_col];
    move_local.captured_piece =
        mate_board.squares[move_local.to_row][move_local.to_col];
    board_make_move(&mate_board, &move_local);
  }
  Move fallback_after_mate = fallback_select_move(&mate_board);
  if (fallback_after_mate.from_row != -1) {
    printf("FAIL: fallback_select_move should return invalid move on "
           "constructed mate\n");
    failures++;
  }

  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_search_helpers_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "search_helpers_property";
  cfg.prop1 = search_helpers_property;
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
