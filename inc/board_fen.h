/**
 * @file board_fen.h
 * @brief Board FEN (Forsyth-Edwards Notation) helpers.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_FEN_H
#define BOARD_FEN_H

#include "board.h"
#include "constants.h"
#include <stddef.h>

/* Board FEN helpers - board_fen.c */
int board_fen_parse_piece_placement(const char **ptrp, Board *brd);
int board_fen_parse_castling_rights(const char **ptrp, Board *brd);
int board_fen_parse_en_passant(const char **ptrp, Board *brd);
int board_fen_parse_move_counters(const char **ptrp, Board *brd);
/* Serialize a Board into a FEN string (snprintf-like semantics).
 * Return value:
 *   Number of characters that would have been written (excluding the
 *   terminating NUL) if the buffer were sufficiently large.
 * Buffer handling:
 *   If out_buf != NULL and out_bufsz > 0 a NUL-terminated string is written;
 *   if the return value >= out_bufsz the output was truncated but is still
 *   NUL-terminated.
 * Dry-run:
 *   If out_buf == NULL and out_bufsz == 0 no data is written; only the
 *   required length is computed and returned.
 * Truncation detection:
 *   Compare the return value to out_bufsz; truncation occurred when
 *   (out_bufsz > 0 && return_value >= out_bufsz).
 * Example usage:
 *   int need = board_to_fen(b, NULL, 0);            // query required size
 *   char buf[256];
 *   int wrote = board_to_fen(b, buf, sizeof buf);   // write (maybe truncate)
 *   int truncated = (wrote >= (int)sizeof buf);     // non-zero if truncated
 */
int board_to_fen(const Board *brd, char *out_buf, size_t out_bufsz);

#endif /* BOARD_FEN_H */
