/* fen_malformed_tests.c - Tests for malformed/partial FEN handling
 *
 * These tests exercise the FEN parsing helpers to ensure that malformed or
 * partial FEN strings are rejected (non-zero return) and that permissible
 * minimal FEN forms are accepted.
 */

#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <string.h>

static enum theft_trial_res fen_malformed_property(struct theft *t, void *env) {
  (void)t;
  (void)env;
  int failures = 0;
  Board b;
  if (board_from_fen(&b, "") == 0) {
    printf("FAIL: empty FEN should be rejected\n");
    failures++;
  } else {
    printf("PASS: empty FEN rejected\n");
  }
  if (board_from_fen(&b, "8/8/8 w - - 0 1") == 0) {
    printf("FAIL: truncated piece placement should be rejected\n");
    failures++;
  } else {
    printf("PASS: truncated piece placement rejected\n");
  }
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPX/RNBQKBNR w KQkq - 0 1") ==
      0) {
    printf("FAIL: invalid piece char should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid piece char rejected\n");
  }
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w AXkq - 0 1") ==
      0) {
    printf("FAIL: invalid castling field should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid castling field rejected\n");
  }
  if (board_from_fen(
          &b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq i9 0 1") ==
      0) {
    printf("FAIL: invalid en-passant square should be rejected\n");
    failures++;
  } else {
    printf("PASS: invalid en-passant rejected\n");
  }
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8 w - -") != 0) {
    printf("FAIL: minimal FEN without counters should be accepted\n");
    failures++;
  } else {
    printf("PASS: minimal FEN without counters accepted\n");
  }
  if (board_from_fen(&b, "8/8/8/8/8/8/8/8  w  -  -  0  1") != 0) {
    printf("FAIL: FEN with extra spaces should be accepted\n");
    failures++;
  } else {
    printf("PASS: FEN with extra spaces accepted\n");
  }
  if (board_from_fen(&b, "9/8/8/8/8/8/8/8 w - - 0 1") == 0) {
    printf("FAIL: rank sum >8 should be rejected\n");
    failures++;
  } else {
    printf("PASS: rank sum >8 rejected\n");
  }
  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_fen_malformed_tests(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "fen_malformed_property";
  cfg.prop1 = fen_malformed_property;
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
