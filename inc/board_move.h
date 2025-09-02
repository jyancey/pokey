/**
 * @file board_move.h
 * @brief Move application and undo helpers (board-local)
 *
 * Apply/undo helpers that operate on a specific Board instance. These are used by the public wrappers in board.c to keep instance-local semantics suitable for multithreaded testing and temporary board copies.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_MOVE_H
#define POKEY_BOARD_MOVE_H

#include "board.h"

/**
 * @brief Apply a move directly on a Board instance.
 *
 * This function mutates the supplied @c board_ptr according to the rules
 * encoded in @c move (including castling, en-passant and promotion).
 *
 * @param board_ptr pointer to Board to modify
 * @param move pointer to Move describing the move to apply
 */
void do_make_move_on(Board *board_ptr, Move *move);

/**
 * @brief Revert a previously applied move on a Board instance.
 *
 * Restores board state using fields stored inside @c move (for example
 * previous castling rights and en-passant square).
 *
 * @param board_ptr pointer to Board to modify
 * @param move pointer to Move containing undo metadata
 */
void do_unmake_move_on(Board *board_ptr, Move *move);

#endif /* POKEY_BOARD_MOVE_H */

