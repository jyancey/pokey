/* Extra precise tests for move generation and board state handling */
#include "board.h"
#include "movegen.h"
#include <stdio.h>

/* Helpers used by tests */
static int move_captures_own(Move m) {
  if (m.captured_piece == EMPTY)
    return 0;
  int moving_color = is_white_piece(m.piece) ? WHITE : BLACK;
  return ((moving_color == WHITE && is_white_piece(m.captured_piece)) ||
          (moving_color == BLACK && is_black_piece(m.captured_piece)));
}

static int king_moves_into_attacked_square_for_fen(const char *fen) {
  MoveList ml;
  move_list_init(&ml);
  load_fen(fen);
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      move_list_free(&ml);
      return 0; /* treat alloc failure as no such king-move */
    }
  }
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    if (get_piece_type(m.piece) == KING) {
      int tr = m.to_row, tc = m.to_col;
      /* After simulating the king move it's opponent to move; check if the king
       * square is attacked by opponent */
      /* Simulate move on a temporary Board to avoid touching globals */
      Board tmp;
      board_from_globals(&tmp);
      board_make_move(&tmp, &m);
      int attacked = is_square_attacked_board(&tmp, tr, tc, tmp.current_player);
      /* no need to unmake since we used a copy */
      if (attacked)
        return 1; /* found a king move that leads to attacked square */
    }
  }
  move_list_free(&ml);
  return 0;
}

int run_extra_precise_tests(void) {
  int failures = 0;
  MoveList ml;
  move_list_init(&ml);

  /* 1) Ensure no move captures a same-color piece in a mixed position */
  load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: no own-captures test (alloc failure)\n");
      failures++;
    }
  }
  for (int i = 0; i < ml.count; i++)
    if (move_captures_own(ml.moves[i])) {
      printf("FAIL: own-capture found in starting position\n");
      failures++;
      break;
    }
  if (failures == 0)
    printf("PASS: no own-captures in starting position\n");

  /* 2) No move should have from==to */
  load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: null-move test (alloc failure)\n");
      failures++;
    }
  }
  int bad = 0;
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    if (m.from_row == m.to_row && m.from_col == m.to_col) {
      bad = 1;
      break;
    }
  }
  if (!bad)
    printf("PASS: no null moves in starting position\n");
  else {
    printf("FAIL: null move detected\n");
    failures++;
  }

  /* 3) Promotions produced on h7->h8 (quiet) */
  load_fen("4k3/7P/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: h-pawn promotions test (alloc failure)\n");
      failures++;
    }
  }
  int had_promo = 0;
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    if (m.promotion != 0 && m.to_row == 0)
      had_promo = 1;
  }
  if (had_promo)
    printf("PASS: h-pawn promotions generated\n");
  else {
    printf("FAIL: h-pawn promotions missing\n");
    failures++;
  }

  /* 4) Promotion captures have promotion flag set (b7xa8) */
  load_fen("r7/1P6/8/8/8/8/8/4K3 w - - 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: promotion-capture test (alloc failure)\n");
      failures++;
    }
  }
  int had_promocap = 0;
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    if (m.promotion != 0 && m.from_row == 1 && m.from_col == 1 &&
        m.to_row == 0 && m.to_col == 0)
      had_promocap = 1;
  }
  if (had_promocap)
    printf("PASS: promotion-capture recorded\n");
  else {
    printf("FAIL: promotion-capture missing\n");
    failures++;
  }

  /* 5) En-passant captures must have captured_piece set to pawn and to-square
   * equal ep target (using earlier ep smoke FEN) */
  load_fen("3r4/8/8/3pP3/8/8/3K4 w - d6 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: en-passant candidate test (alloc failure)\n");
      failures++;
    }
  }
  int had_ep = 0;
  for (int i = 0; i < ml.count; i++) {
    Move m = ml.moves[i];
    if (m.to_row == 2 && m.to_col == 3 && m.captured_piece != EMPTY &&
        get_piece_type(m.captured_piece) == PAWN)
      had_ep = 1;
  }
  if (had_ep)
    printf("PASS: en-passant candidate recorded\n");
  else {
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
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: scholar mate test (alloc failure)\n");
      failures++;
    }
  }
  int king_r, king_c;
  /* Use a Board copy instead of touching board_ptr directly */
  Board g;
  board_from_globals(&g);
  int found = find_king_position_board(&g, BLACK, &king_r, &king_c);
  int in_check = 0;
  if (found)
    in_check = is_square_attacked_board(&g, king_r, king_c, WHITE);
  if (ml.count == 0 && in_check)
    printf("PASS: scholar mate detected as checkmate\n");
  else {
    printf("FAIL: scholar mate not detected (moves=%d in_check=%d)\n", ml.count,
           in_check);
    failures++;
  }

  /* 7) Stalemate detection (known stalemate) */
  load_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
  {
    Board tmpb;
    board_from_globals(&tmpb);
    if (!generate_moves_board(&tmpb, &ml)) {
      printf("FAIL: stalemate detection test (alloc failure)\n");
      failures++;
    }
  }
  board_from_globals(&g);
  found = find_king_position_board(&g, BLACK, &king_r, &king_c);
  int black_in_check = 0;
  if (found)
    black_in_check = is_square_attacked_board(&g, king_r, king_c, WHITE);
  if (ml.count == 0 && !black_in_check)
    printf("PASS: stalemate detected\n");
  else {
    printf("FAIL: stalemate not detected (moves=%d in_check=%d)\n", ml.count,
           black_in_check);
    failures++;
  }

  /* 8) King moves should not move into attacked squares for a foil position */
  load_fen("8/8/8/8/8/8/5r2/4K3 w - - 0 1");
  if (!king_moves_into_attacked_square_for_fen("8/8/8/8/8/8/5r2/4K3 w - - 0 1"))
    printf("PASS: king moves avoid attacked squares\n");
  else {
    printf("FAIL: king moves to attacked squares detected\n");
    failures++;
  }

  move_list_free(&ml);

  return failures;
}
