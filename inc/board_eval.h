/**
 * @file board_eval.h
 * @brief Board evaluation and scoring helpers.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_EVAL_H
#define BOARD_EVAL_H

#include "board.h"
#include "constants.h"
#include <stdio.h>

/* Piece Scoring - board_eval.c */
int score_of_piece(const Board *brd, int piece, int square_index);

#endif /* BOARD_EVAL_H */
