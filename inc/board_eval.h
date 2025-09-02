/* board_eval.h - Evaluation helpers for the Pokey engine
 *
 * Exposes score_of_piece to compute piece value + PST contribution.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_EVAL_H
#define POKEY_BOARD_EVAL_H

#include "board.h"

/* Return signed contribution of a piece on square_index (positive for
 * white pieces, negative for black pieces). */
int score_of_piece(const Board *brd, int piece, int square_index);

#endif /* POKEY_BOARD_EVAL_H */
