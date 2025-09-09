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

#ifdef __cplusplus
extern "C" {
#endif

int uci_parse_depth(const char *command, int default_depth);
long uci_parse_time_for_move_ms(const char *command, const Board *board_ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* UCI_TIME_H */
