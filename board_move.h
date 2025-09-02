/* @(#)board_move.h - Move application and undo helpers (board-local)
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_MOVE_H
#define POKEY_BOARD_MOVE_H

#include "board.h"

/* Apply/undo a move directly on a Board instance. These are used by the
 * public wrappers in board.c to keep instance-local semantics. */
void do_make_move_on(Board *board_ptr, Move *move);
void do_unmake_move_on(Board *board_ptr, Move *move);

#endif /* POKEY_BOARD_MOVE_H */
