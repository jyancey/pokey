/* Test helpers for Pokey tests: board fixtures and simple helpers */
#ifndef TEST_HELPERS_H
#define TEST_HELPERS_H

#include "board.h"

/* Create a Board from a FEN into caller-provided Board. Returns 0 on success. */
int board_from_fen_local(Board *out, const char *fen);

/* Utility: safe wrapper to copy board state without touching engine globals */
void copy_board_local(Board *dst, const Board *src);

#endif /* TEST_HELPERS_H */
