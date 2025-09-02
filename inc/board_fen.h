/**
 * @file board_fen.h
 * @brief FEN parsing helpers (internal)
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_BOARD_FEN_H
#define POKEY_BOARD_FEN_H

#include "board.h"

/**
 * @brief Parse piece placement field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to populate piece placement
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_piece_placement(const char **ptrp, Board *brd);

/**
 * @brief Parse castling rights field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set castling rights
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_castling_rights(const char **ptrp, Board *brd);

/**
 * @brief Parse en-passant field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set en-passant square
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_en_passant(const char **ptrp, Board *brd);

/**
 * @brief Parse halfmove and fullmove counters (if present).
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set move counters
 * @return 0 on success, non-zero on parse error
 */
int board_fen_parse_move_counters(const char **ptrp, Board *brd);

#endif /* POKEY_BOARD_FEN_H */
