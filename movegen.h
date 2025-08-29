#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

typedef struct
{
    Move moves[256];
    int count;
} MoveList;

void generate_moves(MoveList *move_list);
void generate_pawn_moves(int row, int col, MoveList *move_list);
void generate_knight_moves(int row, int col, MoveList *move_list);
void generate_bishop_moves(int row, int col, MoveList *move_list);
void generate_rook_moves(int row, int col, MoveList *move_list);
void generate_queen_moves(int row, int col, MoveList *move_list);
void generate_king_moves(int row, int col, MoveList *move_list);

#endif
