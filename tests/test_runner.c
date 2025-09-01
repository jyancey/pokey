#include <stdio.h>

int run_legal_tests(void);
int run_extended_tests(void);
int run_precise_tests(void);
int run_extra_precise_tests(void);
int run_make_unmake_tests(void);
int run_board_tests(void);
int run_copy_into_engine_board_test(void);
int run_castling_rights_tests(void);
int run_fen_malformed_tests(void);

int main(void) {
  int failures = 0;
  printf("=== Running legal tests ===\n");
  failures += run_legal_tests();
  printf("=== Running extended tests ===\n");
  failures += run_extended_tests();
  printf("=== Running precise tests ===\n");
  failures += run_precise_tests();
  printf("=== Running extra precise tests ===\n");
  failures += run_extra_precise_tests();
  printf("=== Running board tests ===\n");
  failures += run_board_tests();
  printf("=== Running copy_into_engine_board test ===\n");
  failures += run_copy_into_engine_board_test();
  printf("=== Running castling-rights tests ===\n");
  failures += run_castling_rights_tests();
  printf("=== Running FEN malformed tests ===\n");
  failures += run_fen_malformed_tests();
  printf("=== Running make/unmake tests ===\n");
  failures += run_make_unmake_tests();

  if (failures == 0) {
    printf("ALL TESTS PASSED\n");
    return 0;
  } else {
    printf("FAILURES: %d\n", failures);
    return 1;
  }
}
