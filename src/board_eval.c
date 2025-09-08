/**
 * @file board_eval.c
 * @brief Piece-square tables and scoring helper
 *
 * This file centralizes evaluation data (PSTs) and the small
 * score_of_piece helper to keep board.c focused on board state and
 * move logic.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board_eval.h"
#include <stddef.h>

/* Piece-Square Tables (from white's perspective) */
static const int pawn_pst[64] = {
    0,  0,  0,  0,   0,   0,  0,  0,  50, 50, 50,  50, 50, 50,  50, 50,
    10, 10, 20, 30,  30,  20, 10, 10, 5,  5,  10,  25, 25, 10,  5,  5,
    0,  0,  0,  20,  20,  0,  0,  0,  5,  -5, -10, 0,  0,  -10, -5, 5,
    5,  10, 10, -20, -20, 10, 10, 5,  0,  0,  0,   0,  0,  0,   0,  0};

static const int knight_pst[64] = {
    -50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,   0,   0,
    0,   -20, -40, -30, 0,   10,  15,  15,  10,  0,   -30, -30, 5,
    15,  20,  20,  15,  5,   -30, -30, 0,   15,  20,  20,  15,  0,
    -30, -30, 5,   10,  15,  15,  10,  5,   -30, -40, -20, 0,   5,
    5,   0,   -20, -40, -50, -40, -30, -30, -30, -30, -40, -50};

static const int bishop_pst[64] = {
    -20, -10, -10, -10, -10, -10, -10, -20, -10, 0,   0,   0,   0,
    0,   0,   -10, -10, 0,   5,   10,  10,  5,   0,   -10, -10, 5,
    5,   10,  10,  5,   5,   -10, -10, 0,   10,  10,  10,  10,  0,
    -10, -10, 10,  10,  10,  10,  10,  10,  -10, -10, 5,   0,   0,
    0,   0,   5,   -10, -20, -10, -10, -10, -10, -10, -10, -20};

static const int rook_pst[64] = {
    0,  0, 0, 0, 0, 0, 0, 0,  5,  10, 10, 10, 10, 10, 10, 5,
    -5, 0, 0, 0, 0, 0, 0, -5, -5, 0,  0,  0,  0,  0,  0,  -5,
    -5, 0, 0, 0, 0, 0, 0, -5, -5, 0,  0,  0,  0,  0,  0,  -5,
    -5, 0, 0, 0, 0, 0, 0, -5, 0,  0,  0,  5,  5,  0,  0,  0};

static const int queen_pst[64] = {
    -20, -10, -10, -5, -5, -10, -10, -20, -10, 0,   0,   0,  0,  0,   0,   -10,
    -10, 0,   5,   5,  5,  5,   0,   -10, -5,  0,   5,   5,  5,  5,   0,   -5,
    0,   0,   5,   5,  5,  5,   0,   -5,  -10, 5,   5,   5,  5,  5,   0,   -10,
    -10, 0,   5,   0,  0,  0,   0,   -10, -20, -10, -10, -5, -5, -10, -10, -20};

static const int king_pst[64] = {
    -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50,
    -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30, -30, -40,
    -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40,
    -30, -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50,
    -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30};

/**
 * @brief Return signed contribution of a piece on square_index
 *
 * @param brd pointer to Board containing PST and piece info
 * @param piece piece value
 * @param square_index linear square index (0..SQUARE_COUNT-1)
 * @return signed contribution (positive for white pieces, negative for black)
 */
int score_of_piece(const Board *brd, int piece, int square_index) {
  (void)brd; /* brd unused today but kept for potential future use */
  if (piece == EMPTY) {
    return 0;
  }
  int piece_value = 0;
  int pst_value = 0;

  switch (get_piece_type(piece)) {
  case PAWN:
    piece_value = PAWN_VALUE;
    pst_value =
        pawn_pst[is_white_piece(piece) ? square_index
                                       : SQUARE_LAST_INDEX - square_index];
    break;
  case KNIGHT:
    piece_value = KNIGHT_VALUE;
    pst_value =
        knight_pst[is_white_piece(piece) ? square_index
                                         : SQUARE_LAST_INDEX - square_index];
    break;
  case BISHOP:
    piece_value = BISHOP_VALUE;
    pst_value =
        bishop_pst[is_white_piece(piece) ? square_index
                                         : SQUARE_LAST_INDEX - square_index];
    break;
  case ROOK:
    piece_value = ROOK_VALUE;
    pst_value =
        rook_pst[is_white_piece(piece) ? square_index
                                       : SQUARE_LAST_INDEX - square_index];
    break;
  case QUEEN:
    piece_value = QUEEN_VALUE;
    pst_value =
        queen_pst[is_white_piece(piece) ? square_index
                                        : SQUARE_LAST_INDEX - square_index];
    break;
  case KING:
    piece_value = KING_VALUE;
    pst_value =
        king_pst[is_white_piece(piece) ? square_index
                                       : SQUARE_LAST_INDEX - square_index];
    break;
  default:
    return 0;
  }

  int signed_val = piece_value + pst_value;

  return is_white_piece(piece) ? signed_val : -signed_val;
}
