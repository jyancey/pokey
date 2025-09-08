#ifndef TEST_HELPERS_H
#define TEST_HELPERS_H

#include "board.h"

int board_from_fen_local(Board *out, const char *fen);
void copy_board_local(Board *dst, const Board *src);

#endif /* TEST_HELPERS_H */
