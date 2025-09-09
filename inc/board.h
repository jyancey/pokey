/* @(#)board.h - Board data structures and constants.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_H
#define BOARD_H

#include "constants.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_SIZE 8
#define SQUARE_COUNT (BOARD_SIZE * BOARD_SIZE)
#define SQUARE_LAST_INDEX (SQUARE_COUNT - 1)
#define EMPTY 0
#define KNIGHT_DIRS 8

/* Piece-square table size for board-eval arrays */
#define PST_SIZE (BOARD_SIZE * BOARD_SIZE)

/* Mask to extract the piece type from a piece value (low 3 bits) */
#define PIECE_TYPE_MASK 0x07

/* Piece values for evaluation */
#define PAWN_VALUE 100
#define KNIGHT_VALUE 320
#define BISHOP_VALUE 330
#define ROOK_VALUE 500
#define QUEEN_VALUE 900
#define KING_VALUE 20000
#define WHITE 0x08
#define BLACK 0x10
#define PAWN 1
#define KNIGHT 2
#define BISHOP 3
#define ROOK 4
#define QUEEN 5
#define KING 6

#define WHITE_PAWN (PAWN | WHITE)
#define WHITE_KNIGHT (KNIGHT | WHITE)
#define WHITE_BISHOP (BISHOP | WHITE)
#define WHITE_ROOK (ROOK | WHITE)
#define WHITE_QUEEN (QUEEN | WHITE)
#define WHITE_KING (KING | WHITE)

#define BLACK_PAWN (PAWN | BLACK)
#define BLACK_KNIGHT (KNIGHT | BLACK)
#define BLACK_BISHOP (BISHOP | BLACK)
#define BLACK_ROOK (ROOK | BLACK)
#define BLACK_QUEEN (QUEEN | BLACK)
#define BLACK_KING (KING | BLACK)

/* Castling rights bit masks */
#define CASTLE_WHITE_KING 1  /* white king-side */
#define CASTLE_WHITE_QUEEN 2 /* white queen-side */
#define CASTLE_BLACK_KING 4  /* black king-side */
#define CASTLE_BLACK_QUEEN 8 /* black queen-side */

/* En-passant sentinel */
#define EP_NONE (-1)

/* Castling target column constants (file indices) for an 8x8 board. */
#define KING_SIDE_KING_TO_COL (BOARD_SIZE - 2)   /* g-file -> 6 */
#define KING_SIDE_ROOK_TO_COL (BOARD_SIZE - 3)   /* f-file -> 5 */
#define QUEEN_SIDE_KING_TO_COL (BOARD_SIZE - 6)  /* c-file -> 2 */
#define QUEEN_SIDE_ROOK_TO_COL (BOARD_SIZE - 5)  /* d-file -> 3 */
#define KING_SIDE_ROOK_FROM_COL (BOARD_SIZE - 1) /* h-file -> 7 */
#define QUEEN_SIDE_ROOK_FROM_COL (0)             /* a-file -> 0 */

/**
 * @brief Board structure representing a game state.
 * @details This structure holds the current state of the chess board,
 * including the positions of all pieces, the current player, and
 * additional game state information.
 * @note The board is represented as an 8x8 array, with each square
 * corresponding to a specific position on the chessboard.
  * Piece values are encoded as integers, with specific bits representing
  * the piece type and color.
  *
  @see constants.h for piece value definitions.
 */
typedef struct Baord {
  int squares[BOARD_SIZE][BOARD_SIZE];
  int current_player;
  int castling_rights;
  int en_passant_sq;
  int halfmove_clock;
  int fullmove_number;
} Board;

/**
 * @brief Move representation.
 */
typedef struct Move {
  int from_row, from_col;
  int to_row, to_col;
  int piece;
  int captured_piece;
  int promotion;
  int is_en_passant;
  int prev_castling_rights;
  int prev_en_passant_sq;
} Move;

extern Board engine_board;
void board_init(Board *brd);
int board_from_fen(Board *brd, const char *fen);
void board_copy(Board *dst, const Board *src);
void board_make_move(Board *brd, Move *move);
void board_unmake_move(Board *brd, Move *move);
void load_fen(const char *fen);
void print_board(const Board *brd);
void sprint_board(const Board *brd, char *buffer, size_t buffer_size);
int evaluate_position(void);
int evaluate_board(const Board *brd);
int is_valid_position(int row, int col);
int is_empty(const Board *brd, int row, int col);
int get_piece_color(int piece);
int get_piece_type(int piece);
int is_white_piece(int piece);
int is_black_piece(int piece);
int is_square_attacked_board(const Board *brd, int row, int col,
                             int attacker_color);
int find_king_position_board(const Board *brd, int color, int *row, int *col);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOARD_H */
