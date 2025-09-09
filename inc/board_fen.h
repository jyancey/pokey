/* @(#)board_fen.h - Board FEN (Forsyth-Edwards Notation) helpers.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_FEN_H
#define BOARD_FEN_H

#include "board.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int board_to_fen(const Board *brd, char *out_buf, size_t out_bufsz);
int board_fen_parse_piece_placement(const char **ptrp, Board *brd);
int board_fen_parse_castling_rights(const char **ptrp, Board *brd);
int board_fen_parse_en_passant(const char **ptrp, Board *brd);
int board_fen_parse_move_counters(const char **ptrp, Board *brd);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOARD_FEN_H */
