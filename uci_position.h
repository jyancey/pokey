#ifndef UCI_POSITION_H
#define UCI_POSITION_H

#include "board.h"
#include <stddef.h>

/* Parse a UCI 'position' command. If a FEN is present, fill `out_board`
 * and copy any moves string into `moves_out` (moves_out_size must be >0).
 * Returns 0 on success, non-zero on parse failure or if no position found.
 * If the command contains 'startpos', `out_board` will be initialized to
 * the standard starting position and moves_out filled if moves exist.
 */
int uci_parse_position(const char *command, Board *out_board, char *moves_out, size_t moves_out_size);

/* Apply moves given as a whitespace-separated string to `engine_board`.
 * Returns 0 on success, non-zero on first error.
 */
int uci_apply_moves(Board *engine_board, const char *moves_str);

#endif /* UCI_POSITION_H */
