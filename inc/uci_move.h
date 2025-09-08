/**
 * @file uci_move.h
 * @brief Helper to format Move as UCI string
 *
 * Provides a single utility used by the UCI module to convert a Move
 * structure into the short UCI move string (e.g. "e2e4" or "e7e8q").
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef UCI_MOVE_H
#define UCI_MOVE_H

#include "board.h"
#include <stddef.h>

/**
 * @brief Format a Move into a short UCI move string (e.g. "e2e4").
 *
 * @param move pointer to Move to format
 * @param buf output buffer
 * @param bufsize size of output buffer
 */
void format_uci_move(const Move *move, char *buf, size_t bufsize);

#endif /* UCI_MOVE_H */
