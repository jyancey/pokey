/* uci_move_roundtrip.c - tests for UCI move formatting and searchmoves_allows
 */
#include "board.h"
#include "search_helpers.h"
#include "test_decls.h"
#include "uci_move.h"
#include <stdio.h>
#include <string.h>

int run_uci_move_roundtrip_tests(void) {
  int failures = 0;
  Move m = {.from_row = BOARD_SIZE - 2,
            .from_col = 4,
            .to_row = BOARD_SIZE - 2,
            .to_col = 3,
            .piece = WHITE_PAWN,
            .captured_piece = EMPTY,
            .promotion = 0,
            .is_en_passant = 0,
            .prev_castling_rights = 0,
            .prev_en_passant_sq = EP_NONE};
  char buf[8];
  format_uci_move(&m, buf, sizeof(buf));
  if (strcmp(buf, "e2e3") != 0) {
    printf("FAIL: uci_roundtrip expected e2e3 got %s\n", buf);
    failures++;
  }

  /* Test searchmoves_allows */
  const char *searchmoves = "e2e3 e7e5";
  if (!searchmoves_allows(searchmoves, &m)) {
    printf("FAIL: searchmoves_allows rejected valid move e2e3\n");
    failures++;
  }
  Move m2 = {.from_row = BOARD_SIZE - 2,
             .from_col = 0,
             .to_row = BOARD_SIZE - 2,
             .to_col = 1,
             .piece = WHITE_PAWN,
             .captured_piece = EMPTY,
             .promotion = 0,
             .is_en_passant = 0,
             .prev_castling_rights = 0,
             .prev_en_passant_sq = EP_NONE};
  if (searchmoves_allows(searchmoves, &m2)) {
    printf("FAIL: searchmoves_allows allowed move not in list\n");
    failures++;
  }
  return failures;
}
