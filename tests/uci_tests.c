/* @(#)uci_tests.c - Unit tests for UCI position parsing and ucinewgame
 *
 * Tests for uci_parse_position, uci_apply_moves, and handle_ucinewgame.
 * These are lightweight checks following existing test conventions.
 */
#include "board.h"
#include "test_decls.h"
#include "uci.h"
#include "uci_position.h"
#include <stdio.h>
#include <string.h>

int run_uci_tests(void) {
  Board b;
  char moves[MOVES_BUF_SIZE];

  /* Test startpos parsing with no moves */
  if (uci_parse_position("position startpos", &b, moves, sizeof(moves)) != 0) {
    printf("uci_parse_position(startpos) failed\n");
    return 1;
  }
  /* Ensure white king in expected square after startpos */
  int kr;
  int kc;
  if (!find_king_position_board(&b, WHITE, &kr, &kc) || kr != 7 || kc != 4) {
    printf("startpos king position unexpected: %d,%d\n", kr, kc);
    return 2;
  }

  /* Test startpos with moves applied */
  if (uci_parse_position("position startpos moves e2e4 e7e5", &b, moves,
                         sizeof(moves)) != 0) {
    printf("uci_parse_position(startpos moves) failed\n");
    return 3;
  }
  if (moves[0] == '\0') {
    printf("uci_parse_position did not return moves string\n");
    return 4;
  }
  /* Apply moves and verify the pawn moved from e2 to e4 (white pawn) */
  if (uci_apply_moves(&b, moves) != 0) {
    printf("uci_apply_moves failed on e2e4 e7e5\n");
    return 5;
  }
  /* e4 corresponds to row 4, col 4 (0-indexed: row = BOARD_SIZE - rank) */
  int piece_on_e4 = b.squares[BOARD_SIZE - 4][4];
  if (!is_white_piece(piece_on_e4) || get_piece_type(piece_on_e4) != PAWN) {
    printf("expected white pawn on e4 after moves, got %d\n", piece_on_e4);
    return 6;
  }

  /* Test ucinewgame handler resets engine_board: set some global then reset */
  /* Make a copy of engine_board, modify engine_board, call handler, and
   * ensure engine_board was reset to initial state. */
  Board saved;
  board_copy(&saved, &engine_board);
  /* Place an empty square to ensure change */
  engine_board.squares[6][4] = EMPTY; /* remove pawn on e2 */
  handle_ucinewgame();
  int post_piece = engine_board.squares[6][4];
  if (post_piece == EMPTY) {
    printf("handle_ucinewgame did not reset engine_board\n");
    return 7;
  }

  printf("uci_tests: OK\n");
  return 0;
}
