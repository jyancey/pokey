/* @(#)uci_position.h - UCI position parsing public API
 *
 * Declarations for parsing UCI `position` commands and applying move lists to
 * a Board instance. The implementation supports FEN input and whitespace-
 * separated move sequences.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef UCI_POSITION_H
#define UCI_POSITION_H

#include "board.h"
#include <stddef.h>

int uci_parse_position(const char *command, Board *out_board, char *moves_out,
                       size_t moves_out_size);
int uci_apply_moves(Board *engine_board, const char *moves_str);

#endif /* UCI_POSITION_H */
