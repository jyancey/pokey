/* @(#)make_unmake_tests.c - Make/unmake move test
 *
 * Tests that exercise the make/unmake move logic to ensure the board state is
 * correctly modified and restored. Important for search correctness and
 * incremental state updates.
 *
 * Copyright (C) 2025 John
 */
#include "asserts.h"
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"
#include "vendor/theft_gen.h"
#include <stdio.h>
#include <string.h>

/* Property: for a random legal position, pick a legal move, make and
 * unmake it and ensure the board equals the original copy. */
static enum theft_trial_res make_unmake_property(struct theft *t, void *arg) {
  (void)t;
  (void)arg;
  Board b;
  if (!theft_gen_random_position(t, &b, 8)) {
    return THEFT_TRIAL_PASS;
  }
  Board copy;
  board_copy(&copy, &b);
  Move mv;
  if (!theft_gen_random_move(t, &b, &mv)) {
    return THEFT_TRIAL_PASS;
  }
  board_make_move(&b, &mv);
  board_unmake_move(&b, &mv);
  for (int r = 0; r < BOARD_SIZE; ++r) {
    for (int c = 0; c < BOARD_SIZE; ++c) {
      if (b.squares[r][c] != copy.squares[r][c]) {
        /* Print board and write a small repro file for CI */
        char buf[1024] = {0};
        sprint_board(&copy, buf, sizeof(buf));
        printf("make_unmake_property: mismatch at %d,%d expected %d got %d\n",
               r, c, copy.squares[r][c], b.squares[r][c]);
        printf("make_unmake_property: BOARD:\n%s\n", buf);
        return THEFT_TRIAL_FAIL;
      }
    }
  }
  if (b.current_player != copy.current_player) {
    char buf[1024] = {0};
    sprint_board(&copy, buf, sizeof(buf));
    printf("make_unmake_property: current_player mismatch expected %d got %d\n",
           copy.current_player, b.current_player);
    printf("make_unmake_property: BOARD:\n%s\n", buf);
    return THEFT_TRIAL_FAIL;
  }
  return THEFT_TRIAL_PASS;
}

int run_make_unmake_tests(void) {
  int failures = 0;

  /* Debug shortcut: if DEBUG_PROP env matches this property name, run it
   * directly once (in-process) to surface diagnostics and write a repro file.
   */
  const char *dbg = getenv("DEBUG_PROP");
  if (dbg && strcmp(dbg, "make_unmake_property") == 0) {
    struct theft_run_config cfg = {0};
    cfg.name = "make_unmake_property-debug";
    cfg.prop1 = make_unmake_property;
    static struct theft_type_info ti_copy = {0};
    theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
    cfg.type_info[0] = &ti_copy;
    cfg.hooks.counterexample = theft_print_counterexample;
    cfg.hooks.trial_post = theft_hook_trial_post_print_result;
    cfg.fork.enable = 0;
    cfg.trials = 1;
    enum theft_run_res r = theft_run(&cfg);
    printf("DEBUG_DIRECT: make_unmake_property -> %s\n",
           r == THEFT_RUN_PASS ? "PASS" : "FAIL");
    return (r == THEFT_RUN_PASS) ? 0 : 1;
  }

  /* Debug search: run the property across a small range of seeds to find
   * a reproducible failing seed. Trigger with DEBUG_PROP=make_unmake_search
   * (keeps run time bounded). */
  if (dbg && strcmp(dbg, "make_unmake_search") == 0) {
    for (unsigned long long s = 1; s <= 5000; ++s) {
      struct theft_run_config cfg = {0};
      cfg.name = "make_unmake_property-search";
      cfg.prop1 = make_unmake_property;
      cfg.seed = (theft_seed)s;
      static struct theft_type_info ti_copy2 = {0};
      theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy2);
      cfg.type_info[0] = &ti_copy2;
      cfg.hooks.counterexample = theft_print_counterexample;
      cfg.hooks.trial_post = theft_hook_trial_post_print_result;
      cfg.fork.enable = 0;
      cfg.trials = 1;
      enum theft_run_res r = theft_run(&cfg);
      if (r != THEFT_RUN_PASS) {
        printf("FOUND FAILING SEED: %llu\n", s);
        FILE *f = fopen("tests/last_repro.txt", "w");
        if (f) {
          fprintf(f, "REPRO: seed=%llu\n", s);
          fclose(f);
        }
        return 1;
      }
    }
    printf("No failing seed found in 1..5000\n");
    return 0;
  }

  /* Original deterministic checks (castling/en-passant/promotion) */
  Board b;
  board_from_fen(&b,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move mov = {.from_row = BOARD_SIZE - 1,
              .from_col = 4,
              .to_row = BOARD_SIZE - 1,
              .to_col = BOARD_SIZE - 2,
              .piece = WHITE_KING,
              .captured_piece = EMPTY,
              .promotion = 0};
  board_make_move(&b, &mov);
  TEST_ASSERT(b.squares[7][6] == WHITE_KING && b.squares[7][5] == WHITE_ROOK &&
              b.squares[7][4] == EMPTY && b.squares[7][7] == EMPTY);
  board_unmake_move(&b, &mov);
  TEST_ASSERT(b.squares[7][4] == WHITE_KING && b.squares[7][7] == WHITE_ROOK);

  board_from_fen(&b, "3r4/8/8/3pP3/8/8/3K4 w - d6 0 1");
  Move ep_move = {.from_row = 3,
                  .from_col = 4,
                  .to_row = 2,
                  .to_col = 3,
                  .piece = WHITE_PAWN,
                  .captured_piece = BLACK_PAWN,
                  .promotion = 0};
  board_make_move(&b, &ep_move);
  TEST_ASSERT(b.squares[3][3] == EMPTY);
  board_unmake_move(&b, &ep_move);
  TEST_ASSERT(b.squares[3][3] != EMPTY);

  board_from_fen(&b, "4k3/7P/8/8/8/8/8/4K3 w - - 0 1");
  Move promo = {.from_row = 1,
                .from_col = BOARD_SIZE - 1,
                .to_row = 0,
                .to_col = BOARD_SIZE - 1,
                .piece = WHITE_PAWN,
                .captured_piece = EMPTY,
                .promotion = QUEEN};
  board_make_move(&b, &promo);
  TEST_ASSERT(b.squares[0][BOARD_SIZE - 1] == WHITE_QUEEN &&
              b.squares[1][BOARD_SIZE - 1] == EMPTY);
  board_unmake_move(&b, &promo);
  TEST_ASSERT(b.squares[1][BOARD_SIZE - 1] == WHITE_PAWN);

  /* Run the Theft property for extra randomized coverage. */
  struct theft_run_config cfg = {0};
  cfg.name = "make_unmake_property";
  cfg.prop1 = make_unmake_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = 0; /* run in-process so hooks output is visible */
  cfg.trials = 128;
  enum theft_run_res res = theft_run(&cfg);
  if (res != THEFT_RUN_PASS)
    failures++;

  return failures;
}
