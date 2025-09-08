/**
 * @file board_move.h
 * @brief Move application and undo helpers (board-local).
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_MOVE_H
#define BOARD_MOVE_H

#include "board.h"
#include "constants.h"
#include <stdio.h>

/* Board Moves - board_move.c */
void do_make_move_on(Board *board_ptr, Move *move);
void do_unmake_move_on(Board *board_ptr, Move *move);

#endif /* BOARD_MOVE_H */
