/* board_fen.h - FEN parsing helpers (internal)
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_FEN_H
#define POKEY_BOARD_FEN_H

#include "board.h"

/* Parse piece placement field; advances *ptrp past the field. Returns 0 on
 * success, non-zero on error. */
int board_fen_parse_piece_placement(const char **ptrp, Board *brd);

/* Parse castling rights field; advances *ptrp past the field. Returns 0 on
 * success, non-zero on error. */
int board_fen_parse_castling_rights(const char **ptrp, Board *brd);

/* Parse en-passant field; advances *ptrp past the field. Returns 0 on
 * success, non-zero on error. Sets brd->en_passant_sq accordingly. */
int board_fen_parse_en_passant(const char **ptrp, Board *brd);

/* Parse halfmove and fullmove counters (if present). Advances *ptrp past
 * the parsed tokens. Returns 0 on success (including when counters are
 * absent), non-zero on parse error. */
int board_fen_parse_move_counters(const char **ptrp, Board *brd);

#endif /* POKEY_BOARD_FEN_H */
