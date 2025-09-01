#ifndef UCI_TIME_H
#define UCI_TIME_H

#include "board.h"

/* Parse depth from a full UCI command string. Returns parsed depth or
 * default_depth on failure/absence. */
int uci_parse_depth(const char *command, int default_depth);

/* Parse time for move in milliseconds from UCI command using the provided
 * canonical board to determine side-to-move. Returns -1 if not specified. */
long uci_parse_time_for_move_ms(const char *command, const Board *engine_board);

#endif /* UCI_TIME_H */
