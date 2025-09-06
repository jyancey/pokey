/* attack_tests.c - Unit tests for attack detection helpers
 *
 * Exercises attack detection: pawn, knight, slider (rook/bishop/queen), and
 * king adjacency. Uses board_from_fen to construct positions and the
 * is_square_attacked_board public API to validate results.
 */

#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>

static enum theft_trial_res attack_property(struct theft *t, void *env) {
  (void)t;
  (void)env;
  Board board_inst;
  int attacked;
  board_from_fen(&board_inst, "8/8/3P4/8/8/8/8/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, 1, 2, WHITE);
  if (!attacked) {
    printf("FAIL: pawn attack not detected\n");
    return THEFT_TRIAL_FAIL;
  }
  board_from_fen(&board_inst, "8/8/6N1/8/8/8/8/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, 4, 4, WHITE);
  if (!attacked) {
    printf("FAIL: knight attack not detected\n");
    return THEFT_TRIAL_FAIL;
  }
  board_from_fen(&board_inst, "8/8/8/8/R7/8/8/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, BOARD_SIZE - 1, 0, WHITE);
  if (!attacked) {
    printf("FAIL: rook attack not detected\n");
    return THEFT_TRIAL_FAIL;
  }
  board_from_fen(&board_inst, "8/8/8/8/8/8/2B5/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, 4, 5, WHITE);
  if (!attacked) {
    printf("FAIL: bishop attack not detected\n");
    return THEFT_TRIAL_FAIL;
  }
  board_from_fen(&board_inst, "8/8/8/8/8/8/8/7k b - - 0 1");
  attacked = is_square_attacked_board(&board_inst, BOARD_SIZE - 1,
                                      BOARD_SIZE - 2, BLACK);
  if (!attacked) {
    printf("FAIL: king adjacency not detected\n");
    return THEFT_TRIAL_FAIL;
  }
  return THEFT_TRIAL_PASS;
}

int run_attack_tests(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "attack_property";
  cfg.prop1 = attack_property;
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
