/* @(#)uci_move.h - helper to format Move as UCI string
 *
 * Provides a single utility used by the UCI module to convert a Move
 * structure into the short UCI move string (e.g. "e2e4" or "e7e8q").
 */
#ifndef UCI_MOVE_H
#define UCI_MOVE_H

#include "board.h"
#include <stddef.h>

void format_uci_move(const Move *move, char *buf, size_t bufsize);

#endif /* UCI_MOVE_H */
