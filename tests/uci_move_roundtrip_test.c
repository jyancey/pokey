/* uci_move_roundtrip.c - tests for UCI move formatting and searchmoves_allows
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "search_helpers.h"
#include "test_decls.h"
#include "theft.h"
#include "uci_move.h"
#include <stdio.h>
#include <string.h>

static enum theft_trial_res uci_move_roundtrip_property(struct theft *t,
                                                        void *env) {
  (void)t;
  (void)env;
  int failures = 0;
  /* Construct e2e3: from e2 (row 6, col 4) to e3 (row 5, col 4) on 0-based rows
   */
  Move m = {.from_row = BOARD_SIZE - 2,
            .from_col = 4,
            .to_row = BOARD_SIZE - 3,
            .to_col = 4,
            .piece = WHITE_PAWN,
            .captured_piece = EMPTY,
            .promotion = 0,
            .is_en_passant = 0,
            .prev_castling_rights = 0,
            .prev_en_passant_sq = EP_NONE};
  char buf[8];
  format_uci_move(&m, buf, sizeof(buf));
  if (strcmp(buf, "e2e3") != 0) {
    printf("FAIL: uci_roundtrip expected e2e3 got %s\n", buf);
    failures++;
  }

  const char *searchmoves = "e2e3 e7e5";
  if (!searchmoves_allows(searchmoves, &m)) {
    printf("FAIL: searchmoves_allows rejected valid move e2e3\n");
    failures++;
  }
  /* Construct a second move not present in the searchmoves list: a1a2 */
  Move m2 = {.from_row = BOARD_SIZE - 2,
             .from_col = 0,
             .to_row = BOARD_SIZE - 3,
             .to_col = 0,
             .piece = WHITE_PAWN,
             .captured_piece = EMPTY,
             .promotion = 0,
             .is_en_passant = 0,
             .prev_castling_rights = 0,
             .prev_en_passant_sq = EP_NONE};
  if (searchmoves_allows(searchmoves, &m2)) {
    printf("FAIL: searchmoves_allows allowed move not in list\n");
    failures++;
  }
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_uci_move_roundtrip_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "uci_move_roundtrip_property";
  cfg.prop1 = uci_move_roundtrip_property;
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
