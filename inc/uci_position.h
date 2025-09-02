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
 * @brief Parse a UCI 'position' command into a Board and extract moves
 *
 * @param command full 'position' command string
 * @param out_board pointer to Board to populate
 * @param moves_out buffer to receive whitespace-separated moves (may be NULL)
 * @param moves_out_size size of moves_out buffer in bytes
 * @return 1 on success, 0 on parse error
 */
int uci_parse_position(const char *command, Board *out_board, char *moves_out,
                       size_t moves_out_size);

/**
 * @brief Apply a whitespace-separated moves string to a board
 *
 * @param target_board pointer to Board to apply moves to
 * @param moves_str whitespace-separated UCI moves (e.g. "e2e4 e7e5")
 * @return 1 on success, 0 on failure
 */
int uci_apply_moves(Board *target_board, const char *moves_str);

#endif /* UCI_POSITION_H */
