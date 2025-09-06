/* @(#)castling_rights_tests.c - Unit tests for castling-rights edge cases
 *
 * Tests focus on ensuring castling rights are updated correctly when kings
 * or rooks move, and when rooks are captured on their starting squares.
 */

#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>
#include <string.h>

#define ROW_1 7
#define ROW_2 6
#define ROW_7 1
#define ROW_8 0
#define COL_A 0
#define COL_E 4
#define COL_F 5
#define COL_G 6
#define COL_H 7

/* Property that consolidates the deterministic castling-rights checks.
 * Runs deterministically with one trial via theft_run. */
static enum theft_trial_res castling_rights_property(struct theft *t,
                                                     void *arg) {
  (void)t;
  (void)arg;
  Board test_board;
  /* 1) Moving white king should clear both white castling rights */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move move_kingside_castle = {.from_row = ROW_1,
                               .from_col = COL_E,
                               .to_row = ROW_1,
                               .to_col = COL_F,
                               .piece = WHITE_KING,
                               .captured_piece = EMPTY,
                               .promotion = 0};
  test_board.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN |
                               CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&test_board, &move_kingside_castle);
  if ((test_board.castling_rights & (CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN)) !=
      0) {
    char buf[1024] = {0};
    sprint_board(&test_board, buf, sizeof(buf));
    printf("castling_rights_property: king move did not clear white castling "
           "rights: %d\n",
           test_board.castling_rights);
    printf("castling_rights_property: BOARD:\n%s\n", buf);
    unsigned long long s = theft_used_seed();
    FILE *out = fopen("tests/last_repro.txt", "w");
    if (out) {
      fprintf(out, "REPRO: castling king move failure seed=%llu\nBOARD:\n%s\n",
              s, buf);
      fclose(out);
    }
    return THEFT_TRIAL_FAIL;
  }
  board_unmake_move(&test_board, &move_kingside_castle);

  /* 2) Moving white rook from a1 should clear white queen-side right */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  Move move_king_forward = {.from_row = ROW_1,
                            .from_col = COL_A,
                            .to_row = ROW_2,
                            .to_col = COL_A,
                            .piece = WHITE_ROOK,
                            .captured_piece = EMPTY,
                            .promotion = 0};
  test_board.castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN;
  board_make_move(&test_board, &move_king_forward);
  if (test_board.castling_rights & CASTLE_WHITE_QUEEN) {
    char buf[1024] = {0};
    sprint_board(&test_board, buf, sizeof(buf));
    printf("castling_rights_property: rook move did not clear white queen-side "
           "right: %d\n",
           test_board.castling_rights);
    printf("castling_rights_property: BOARD:\n%s\n", buf);
    unsigned long long s = theft_used_seed();
    FILE *out = fopen("tests/last_repro.txt", "w");
    if (out) {
      fprintf(out, "REPRO: rook move failure seed=%llu\nBOARD:\n%s\n", s, buf);
      fclose(out);
    }
    return THEFT_TRIAL_FAIL;
  }
  board_unmake_move(&test_board, &move_king_forward);

  /* 3) Capturing black rook on h8 should clear black king-side right */
  board_from_fen(&test_board,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  test_board.squares[ROW_7][COL_G] = WHITE_QUEEN;
  Move move_white_queen = {.from_row = ROW_7,
                           .from_col = COL_G,
                           .to_row = ROW_8,
                           .to_col = COL_H,
                           .piece = WHITE_QUEEN,
                           .captured_piece = BLACK_ROOK,
                           .promotion = 0};
  test_board.castling_rights = CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
  board_make_move(&test_board, &move_white_queen);
  if (test_board.castling_rights & CASTLE_BLACK_KING) {
    char buf[1024] = {0};
    sprint_board(&test_board, buf, sizeof(buf));
    printf("castling_rights_property: capture did not clear black king-side "
           "right: %d\n",
           test_board.castling_rights);
    printf("castling_rights_property: BOARD:\n%s\n", buf);
    unsigned long long s = theft_used_seed();
    FILE *out = fopen("tests/last_repro.txt", "w");
    if (out) {
      fprintf(out, "REPRO: capture failure seed=%llu\nBOARD:\n%s\n", s, buf);
      fclose(out);
    }
    return THEFT_TRIAL_FAIL;
  }
  board_unmake_move(&test_board, &move_white_queen);

  return THEFT_TRIAL_PASS;
}

int run_castling_rights_tests(void) {
  /* Debug shortcut: run property directly when
   * DEBUG_PROP=castling_rights_property */
  const char *dbg = getenv("DEBUG_PROP");
  if (dbg && strcmp(dbg, "castling_rights_property") == 0) {
    unsigned long long seed = theft_seed_from_env();
    if (seed == 0)
      pokey_theft_seed((uint64_t)314159);
    enum theft_trial_res tret = castling_rights_property(NULL, NULL);
    printf("DEBUG_DIRECT: castling_rights_property -> %s\n",
           tret == THEFT_TRIAL_PASS ? "PASS" : "FAIL");
    return (tret == THEFT_TRIAL_PASS) ? 0 : 1;
  }

  struct theft_run_config cfg = {0};
  cfg.name = "castling_rights_checks";
  cfg.prop1 = castling_rights_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = 0; /* run in-process so hooks output is visible */
  cfg.trials = 1;      /* deterministic checks run once */
  enum theft_run_res r = theft_run(&cfg);
  return (r == THEFT_RUN_PASS) ? 0 : 1;
}
