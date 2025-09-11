/* Simple unit test for material_balance() helper */
#include "board.h"
#include "search_ordering.h"
#include "test_decls.h"
#include <stdio.h>

int run_material_balance_test(void) {
  int failures = 0;

  /* Starting position should be opening-ish and material balanced (0) */
  Board board_inst;
  board_init(&board_inst);
  int mat = material_balance(&board_inst);
  if (mat != 0) {
    printf("FAIL: expected material_balance(startpos)==0, got %d\n", mat);
    failures++;
  }

  /* Remove white queen to create a -900 imbalance */
  int white_back_rank = BOARD_SIZE - 1;
  int queen_file = 'd' - 'a';
  board_inst.squares[white_back_rank][queen_file] = EMPTY; /* white queen d1 */
  int mat2 = material_balance(&board_inst);
  if (mat2 != -QUEEN_VALUE) {
    printf("FAIL: expected material_balance after Q drop == -%d, got %d\n",
           QUEEN_VALUE, mat2);
    failures++;
  }

  return failures;
}
