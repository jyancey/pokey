#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

typedef struct {
  Move moves[256];
  int count;
} MoveList;

/* Backwards-compatible wrappers (operate on the active/global board) */
void generate_moves(MoveList *move_list);
void generate_pawn_moves(int row, int col, MoveList *move_list);
void generate_knight_moves(int row, int col, MoveList *move_list);
void generate_bishop_moves(int row, int col, MoveList *move_list);
void generate_rook_moves(int row, int col, MoveList *move_list);
void generate_queen_moves(int row, int col, MoveList *move_list);
void generate_king_moves(int row, int col, MoveList *move_list);

/* Board-aware generation APIs (preferred). These operate on the provided
 * Board instance and do not touch globals. Incrementally migrate callers to
 * these functions. */
void generate_moves_board(const Board *b, MoveList *move_list);
void generate_pawn_moves_board(const Board *b, int row, int col,
                               MoveList *move_list);
void generate_knight_moves_board(const Board *b, int row, int col,
                                 MoveList *move_list);
void generate_bishop_moves_board(const Board *b, int row, int col,
                                 MoveList *move_list);
void generate_rook_moves_board(const Board *b, int row, int col,
                               MoveList *move_list);
void generate_queen_moves_board(const Board *b, int row, int col,
                                MoveList *move_list);
void generate_king_moves_board(const Board *b, int row, int col,
                               MoveList *move_list);

#endif
