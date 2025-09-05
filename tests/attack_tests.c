/* attack_tests.c - Unit tests for attack detection helpers
 *
 * Exercises attack detection: pawn, knight, slider (rook/bishop/queen), and
 * king adjacency. Uses board_from_fen to construct positions and the
 * is_square_attacked_board public API to validate results.
 */

#include "board.h"
#include "test_decls.h"
#include <stdio.h>

int run_attack_tests(void) {
  Board board_inst;
  int attacked;

  /* Simple pawn attack: white pawn at e5 attacks d6 */
  board_from_fen(&board_inst, "8/8/3P4/8/8/8/8/8 w - - 0 1");
  /* white pawn at row=2,col=3 (e5) should attack d6 (row=1,col=2) */
  attacked = is_square_attacked_board(&board_inst, 1, 2, WHITE);
  if (!attacked) {
    printf("FAIL: pawn attack not detected\n");
    return 1;
  }

  /* Knight attack: white knight at g5 attacks e4 */
  board_from_fen(&board_inst, "8/8/6N1/8/8/8/8/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, 4, 4, WHITE); /* e4 */
  if (!attacked) {
    printf("FAIL: knight attack not detected\n");
    return 2;
  }

  /* Rook attack: rook on a4 attacks a1 */
  board_from_fen(&board_inst, "8/8/8/8/R7/8/8/8 w - - 0 1");
  attacked =
      is_square_attacked_board(&board_inst, BOARD_SIZE - 1, 0, WHITE); /* a1 */
  if (!attacked) {
    printf("FAIL: rook attack not detected\n");
    return 3;
  }

  /* Bishop attack: bishop on c1 attacks f4 */
  board_from_fen(&board_inst, "8/8/8/8/8/8/2B5/8 w - - 0 1");
  attacked = is_square_attacked_board(&board_inst, 4, 5, WHITE); /* f4 */
  if (!attacked) {
    printf("FAIL: bishop attack not detected\n");
    return 4;
  }

  /* King adjacency: black king adjacent to square should count */
  board_from_fen(&board_inst, "8/8/8/8/8/8/8/7k b - - 0 1");
  attacked =
      is_square_attacked_board(&board_inst, BOARD_SIZE - 1, BOARD_SIZE - 2,
                               BLACK); /* g1 adjacent to h1 */
  if (!attacked) {
    printf("FAIL: king adjacency not detected\n");
    return 5;
  }

  printf("attack_tests: OK\n");
  return 0;
}
