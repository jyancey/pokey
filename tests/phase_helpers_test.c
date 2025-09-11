/* Unit tests for phase/development helper functions (public internal helpers)
 */
#include "board.h"
#include "search.h"
#include "search_ordering.h"
#include "test_decls.h"
#include <stdio.h>

int run_phase_helpers_test(void) {
  int failures = 0;

  /* Phase detection roughly opening at startpos */
  {
    Board board_opening;
    board_init(&board_opening);
    enum GamePhase phase = get_game_phase(&board_opening);
    if (phase != OPENING_PHASE) {
      printf("FAIL: expected opening phase at startpos, got %d\n", phase);
      failures++;
    }
  }

  /* Development detection: from startpos, g1f3 should be a dev move */
  {
    Board board_dev;
    board_init(&board_dev);
    /* g1f3 using coordinate conversion to avoid magic numbers */
    int from_row_idx;
    int from_col_idx;
    int to_row_idx;
    int to_col_idx;
    /* g1 -> f3 */
    from_row_idx = BOARD_SIZE - 1;
    from_col_idx = 'g' - 'a';
    to_row_idx = BOARD_SIZE - 3;
    to_col_idx = 'f' - 'a';
    Move move_dev = {from_row_idx,
                     from_col_idx,
                     to_row_idx,
                     to_col_idx,
                     board_dev.squares[from_row_idx][from_col_idx],
                     board_dev.squares[to_row_idx][to_col_idx],
                     0,
                     0,
                     board_dev.castling_rights,
                     board_dev.en_passant_sq};
    if (!is_development_move(&move_dev)) {
      printf("FAIL: expected g1f3 to be recognized as development\n");
      failures++;
    }
  }

  /* Castling detection: king move >1 file */
  {
    Move castle_move = {BOARD_SIZE - 1,
                        'e' - 'a',
                        BOARD_SIZE - 1,
                        'g' - 'a',
                        WHITE_KING,
                        EMPTY,
                        0,
                        0,
                        0,
                        EP_NONE}; /* e1->g1 */
    if (!is_castling_move(&castle_move)) {
      printf("FAIL: expected e1g1 to be recognized as castling\n");
      failures++;
    }
  }

  return failures;
}
