/* @(#)uci_time.h - UCI time parsing helpers
 *
 * Declarations for helpers that interpret UCI time control fields (wtime,
 * btime, movetime, movestogo, etc.) and compute milliseconds-per-move
 * estimates used by the search controller.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef UCI_TIME_H
#define UCI_TIME_H

#include "board.h"

/* Parse depth from a full UCI command string. Returns parsed depth or
 * default_depth on failure/absence. */
int uci_parse_depth(const char *command, int default_depth);

/* Parse time for move in milliseconds from UCI command using the provided
 * canonical board to determine side-to-move. Returns -1 if not specified. */
long uci_parse_time_for_move_ms(const char *command,
								const Board *board_ctx);

#endif /* UCI_TIME_H */
