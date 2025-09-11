/* Unit tests for get_game_phase thresholds using material_balance */
#include "board.h"
#include "search_ordering.h"
#include "test_decls.h"
#include <stdio.h>

static void remove_piece_at(Board *brd, int row, int col) {
  brd->squares[row][col] = EMPTY;
}

int run_phase_thresholds_test(void) {
  int failures = 0;

  /* Startpos should be OPENING_PHASE */
  Board b_open;
  board_init(&b_open);
  enum GamePhase ph = get_game_phase(&b_open);
  if (ph != OPENING_PHASE) {
    printf("FAIL: expected OPENING_PHASE at startpos, got %d\n", ph);
    failures++;
  }

  /* Construct a middlegame by removing heavy pieces and one pawn to create
   * a non-zero material_balance while dropping total material below the
   * opening threshold. */
  Board b_mid;
  board_init(&b_mid);
  /* remove both queens and both rooks (sizable material) */
  remove_piece_at(&b_mid, BOARD_SIZE - 1, 'd' - 'a'); /* white Q d1 */
  remove_piece_at(&b_mid, 0, 'd' - 'a');              /* black Q d8 */
  remove_piece_at(&b_mid, BOARD_SIZE - 1, 'a' - 'a'); /* white rook a1 */
  remove_piece_at(&b_mid, 0, 'h' - 'a');              /* black rook h8 */
  /* remove one white pawn to introduce imbalance */
  remove_piece_at(&b_mid, BOARD_SIZE - 2, 'e' - 'a'); /* white pawn e2 */
  enum GamePhase ph2 = get_game_phase(&b_mid);
  if (ph2 != MIDDLEGAME_PHASE) {
    printf("FAIL: expected MIDDLEGAME_PHASE after piece removals, got %d\n",
           ph2);
    failures++;
  }
  /* Ensure material_balance reflects the removals (signed) */
  int bal_mid = material_balance(&b_mid);
  if (bal_mid == 0) {
    printf("FAIL: expected non-zero material_balance after removals, got 0\n");
    failures++;
  }

  /* Construct endgame by removing most pieces except kings and a couple pawns
   */
  Board b_end;
  board_init(&b_end);
  /* Create a near-empty board with only kings to ensure ENDGAME detection. */
  for (int row_idx = 0; row_idx < BOARD_SIZE; ++row_idx) {
    for (int col_idx = 0; col_idx < BOARD_SIZE; ++col_idx) {
      b_end.squares[row_idx][col_idx] = EMPTY;
    }
  }
  /* Place white king at e1 and black king at e8 */
  b_end.squares[BOARD_SIZE - 1][4] = WHITE_KING; /* e1 */
  b_end.squares[0][4] = BLACK_KING;              /* e8 */
  enum GamePhase ph3 = get_game_phase(&b_end);
  if (ph3 != ENDGAME_PHASE) {
    printf("FAIL: expected ENDGAME_PHASE after heavy piece removal, got %d\n",
           ph3);
    failures++;
  }

  return failures;
}
