/**
 * @file uci_time.h
 * @brief UCI time parsing helpers
 *
 * Declarations for helpers that interpret UCI time control fields (wtime,
 * btime, movetime, movestogo, etc.) and compute milliseconds-per-move
 * estimates used by the search controller.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef UCI_TIME_H
#define UCI_TIME_H

#include "board.h"

/**
 * @brief Parse depth from a full UCI command string.
 *
 * @param command full UCI command string
 * @param default_depth fallback depth to return if absent
 * @return parsed depth or default_depth on failure/absence
 */
int uci_parse_depth(const char *command, int default_depth);

/**
 * @brief Parse time for move in milliseconds from UCI command using the
 * provided canonical board to determine side-to-move.
 *
 * @param command full UCI 'go' command string
 * @param board_ctx pointer to Board used to determine side-to-move
 * @return milliseconds allocated for the move, or -1 if not specified
 */
long uci_parse_time_for_move_ms(const char *command, const Board *board_ctx);

#endif /* UCI_TIME_H */
