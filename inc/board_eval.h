/**
 * @file board_eval.h
 * @brief Evaluation helpers for the Pokey engine
 *
 * Exposes score_of_piece to compute piece value + PST contribution.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_EVAL_H
#define POKEY_BOARD_EVAL_H

#include "board.h"

/**
 * @brief Return signed contribution of a piece on square_index
 *
 * @param brd pointer to Board containing PST and piece info
 * @param piece piece value
 * @param square_index linear square index (0..SQUARE_COUNT-1)
 * @return signed contribution (positive for white pieces, negative for black)
 */
int score_of_piece(const Board *brd, int piece, int square_index);

#endif /* POKEY_BOARD_EVAL_H */
