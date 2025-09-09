/* @(#)board_move.h - Move application and undo helpers (board-local).
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_MOVE_H
#define BOARD_MOVE_H

#include "board.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

void do_make_move_on(Board *board_ptr, Move *move);
void do_unmake_move_on(Board *board_ptr, Move *move);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOARD_MOVE_H */
