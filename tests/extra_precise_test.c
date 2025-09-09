/* Extra precise tests for move generation and board state handling (normalized)
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "movegen.h"
#include "test_decls.h"
#include "theft.h"
#include <stdio.h>

/* Helpers used by tests */
static int move_captures_own(Move mov) {
  if (mov.captured_piece == EMPTY) {
    return 0;
  }
  int moving_color = is_white_piece(mov.piece) ? WHITE : BLACK;
  return ((moving_color == WHITE && is_white_piece(mov.captured_piece)) ||
          (moving_color == BLACK && is_black_piece(mov.captured_piece)));
}

static int king_moves_into_attacked_square_for_fen(const char *fen) {
  MoveList move_list;
  move_list_init(&move_list);
  load_fen(fen);
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      move_list_free(&move_list);
      return 0; /* treat alloc failure as no such king-move */
    }
  }
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    if (get_piece_type(mov.piece) == KING) {
      int to_row = mov.to_row;
      int to_col = mov.to_col;
      /* After simulating the king move it's opponent to move; check if the king
       * square is attacked by opponent */
      /* Simulate move on a temporary Board to avoid touching globals */
      Board tmp;
      board_copy(&tmp, &engine_board);
      board_make_move(&tmp, &mov);
      int attacked =
          is_square_attacked_board(&tmp, to_row, to_col, tmp.current_player);
      /* no need to unmake since we used a copy */
      if (attacked) {
        move_list_free(&move_list);
        return 1; /* found a king move that leads to attacked square */
      }
    }
  }
  move_list_free(&move_list);
  return 0;
}

static enum theft_trial_res extra_precise_property(struct theft *ctx,
                                                   void *env) {
  (void)ctx;
  (void)env;
  int failures = 0;
  MoveList move_list;
  move_list_init(&move_list);

  /* 1) Ensure no move captures a same-color piece in a mixed position */
  load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: no own-captures test (alloc failure)\n");
      failures++;
    }
  }
  for (size_t i = 0; i < move_list.count; i++) {
    if (move_captures_own(move_list.moves[i])) {
      printf("FAIL: own-capture found in starting position\n");
      failures++;
      break;
    }
  }
  if (failures == 0) {
    printf("PASS: no own-captures in starting position\n");
  }

  /* 2) No move should have from==to */
  load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: null-move test (alloc failure)\n");
      failures++;
    }
  }
  int bad = 0;
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    if (mov.from_row == mov.to_row && mov.from_col == mov.to_col) {
      bad = 1;
      break;
    }
  }
  if (!bad) {
    printf("PASS: no null moves in starting position\n");
  } else {
    printf("FAIL: null move detected\n");
    failures++;
  }

  /* 3) Promotions produced on h7->h8 (quiet) */
  load_fen("4k3/7P/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: h-pawn promotions test (alloc failure)\n");
      failures++;
    }
  }
  int had_promo = 0;
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    if (mov.promotion != 0 && mov.to_row == 0) {
      had_promo = 1;
    }
  }
  if (had_promo) {
    printf("PASS: h-pawn promotions generated\n");
  } else {
    printf("FAIL: h-pawn promotions missing\n");
    failures++;
  }

  /* 4) Promotion captures have promotion flag set (b7xa8) */
  load_fen("r7/1P6/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: promotion-capture test (alloc failure)\n");
      failures++;
    }
  }
  int had_promocap = 0;
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    if (mov.promotion != 0 && mov.from_row == 1 && mov.from_col == 1 &&
        mov.to_row == 0 && mov.to_col == 0) {
      had_promocap = 1;
    }
  }
  if (had_promocap) {
    printf("PASS: promotion-capture recorded\n");
  } else {
    printf("FAIL: promotion-capture missing\n");
    failures++;
  }

  /* 5) En-passant captures must have captured_piece set to pawn and to-square
   * equal ep target (using earlier ep smoke FEN) */
  load_fen("3r4/8/8/3pP3/8/8/3K4 w - d6 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: en-passant candidate test (alloc failure)\n");
      failures++;
    }
  }
  int had_ep = 0;
  for (size_t i = 0; i < move_list.count; i++) {
    Move mov = move_list.moves[i];
    if (mov.to_row == 2 && mov.to_col == 3 && mov.captured_piece != EMPTY &&
        get_piece_type(mov.captured_piece) == PAWN) {
      had_ep = 1;
    }
  }
  if (had_ep) {
    printf("PASS: en-passant candidate recorded\n");
  } else {
    printf("FAIL: en-passant candidate missing or malformed\n");
    failures++;
  }

  /* 6) Checkmate detection (scholar's mate position - black to move and in
   * mate) */
  /* Verified scholar's mate final position after 1.e4 e5 2.Bc4 Nc6 3.Qh5
   * Nf6 4.Qxf7# */
  load_fen(
      "r1bqkbnr/pppp1Qpp/2n2n2/4p3/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 0 4");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: scholar mate test (alloc failure)\n");
      failures++;
    }
  }
  int king_r;
  int king_c;
  /* Use a Board copy instead of touching board_ptr directly */
  Board local_board;
  board_copy(&local_board, &engine_board);
  int found = find_king_position_board(&local_board, BLACK, &king_r, &king_c);
  int in_check = 0;
  if (found) {
    in_check = is_square_attacked_board(&local_board, king_r, king_c, WHITE);
  }
  if (move_list.count == 0 && in_check) {
    printf("PASS: scholar mate detected as checkmate\n");
  } else {
    printf("FAIL: scholar mate not detected (moves=%zu in_check=%d)\n",
           move_list.count, in_check);
    failures++;
  }

  /* 7) Stalemate detection (known stalemate) */
  load_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
  {
    Board tmpb;
    board_copy(&tmpb, &engine_board);
    if (!moves(&tmpb, &move_list)) {
      printf("FAIL: stalemate detection test (alloc failure)\n");
      failures++;
    }
  }
  board_copy(&local_board, &engine_board);
  found = find_king_position_board(&local_board, BLACK, &king_r, &king_c);
  int black_in_check = 0;
  if (found) {
    black_in_check =
        is_square_attacked_board(&local_board, king_r, king_c, WHITE);
  }
  if (move_list.count == 0 && !black_in_check) {
    printf("PASS: stalemate detected\n");
  } else {
    printf("FAIL: stalemate not detected (moves=%zu in_check=%d)\n",
           move_list.count, black_in_check);
    failures++;
  }

  /* 8) King moves should not move into attacked squares for a foil position */
  load_fen("8/8/8/8/8/8/5r2/4K3 w - - 0 1");
  if (!king_moves_into_attacked_square_for_fen(
          "8/8/8/8/8/8/5r2/4K3 w - - 0 1")) {
    printf("PASS: king moves avoid attacked squares\n");
  } else {
    printf("FAIL: king moves to attacked squares detected\n");
    failures++;
  }

  move_list_free(&move_list);

  return (failures == 0) ? THEFT_TRIAL_PASS : THEFT_TRIAL_FAIL;
}

int run_extra_precise_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "extra_precise_property";
  cfg.prop1 = extra_precise_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = false;
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
