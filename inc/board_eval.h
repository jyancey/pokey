/* @(#)board_eval.h - Board evaluation and scoring helpers.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_EVAL_H
#define BOARD_EVAL_H

#include "board.h"
#include "constants.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

int score_of_piece(const Board *brd, int piece, int square_index);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOARD_EVAL_H */
