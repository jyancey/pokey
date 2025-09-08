/**
 * @file uci_position.h
 * @brief UCI position parsing public API
 *
 * Declarations for parsing UCI `position` commands and applying move lists to
 * a Board instance. The implementation supports FEN input and whitespace-
 * separated move sequences.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef UCI_POSITION_H
#define UCI_POSITION_H

#include "board.h"
#include <stddef.h>

/**
 * @brief Parse a UCI 'position' command and populate a Board.
 *
 * Extracts an optional moves list into the provided buffer.
 *
 * @return 1 on success, 0 on parse error.
 */
int uci_parse_position(const char *command, Board *out_board, char *moves_out,
                       size_t moves_out_size);

/**
 * @brief Apply a whitespace-separated moves string to a board.
 *
 * Returns 1 on success, 0 on failure.
 */
int uci_apply_moves(Board *target_board, const char *moves_str);

#endif /* UCI_POSITION_H */
