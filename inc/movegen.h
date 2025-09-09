/**
 * @file movegen.h
 * @brief Move generation public API.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"
#include "move_list.h"

/**
 * @brief Generate all legal moves for the side to move in @c brd and append
 * them to @c move_list.
 *
 * @param brd Pointer to the Board to generate moves for.
 * @param move_list Pointer to an initialized MoveList to append moves into.
 * @return 1 on success, 0 on allocation failure.
 */
int moves(const Board *brd, MoveList *move_list);

#endif /* MOVEGEN_H */
