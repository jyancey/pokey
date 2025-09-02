/**
 * @file board.h
 * @brief Board data structures and constants
 *
 * Declarations for the Board structure, Move type and core constants used
 * across the engine. This header centralizes board dimensions, piece and
 * castling constants, and the public API for board manipulation and
 * evaluation.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdio.h>

#define BOARD_SIZE 8
#include "constants.h"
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

typedef struct Board {
  int squares[BOARD_SIZE][BOARD_SIZE];
  int current_player;
  int castling_rights;
  int en_passant_sq;
  int halfmove_clock;
  int fullmove_number;
} Board;

typedef struct {
  int from_row, from_col;
  int to_row, to_col;
  int piece;
  int captured_piece;
  int promotion;
  /* Previous state for undo: castling rights and en-passant square */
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
void print_board(void);
// Legacy global sync functions removed; use `engine_board` and
// `board_copy()` directly.
void sprint_board(char *buffer, size_t buffer_size);
int evaluate_position(void);
int evaluate_board(const Board *brd);
int is_valid_position(int row, int col);
int is_empty(int row, int col);
int get_piece_color(int piece);
int get_piece_type(int piece);
int is_white_piece(int piece);
int is_black_piece(int piece);


int is_square_attacked_board(const Board *brd, int row, int col,
                             int attacker_color);
int find_king_position_board(const Board *brd, int color, int *row, int *col);

int is_square_attacked(int row, int col, int by_color);
int find_king_position(int color, int *row, int *col);

#endif
