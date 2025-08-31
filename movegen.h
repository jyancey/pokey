#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

typedef struct {
  Move *moves;
  int count;
  int capacity;
} MoveList;

/* MoveList helpers */
void move_list_init(MoveList *ml);
void move_list_free(MoveList *ml);

/* Backwards-compatible wrappers (operate on the active/global board) */
int generate_moves(MoveList *move_list);
int generate_pawn_moves(int row, int col, MoveList *move_list);
int generate_knight_moves(int row, int col, MoveList *move_list);
int generate_bishop_moves(int row, int col, MoveList *move_list);
int generate_rook_moves(int row, int col, MoveList *move_list);
int generate_queen_moves(int row, int col, MoveList *move_list);
int generate_king_moves(int row, int col, MoveList *move_list);

/* Board-aware generation APIs (preferred). These operate on the provided
 * Board instance and do not touch globals. The shorter function names are
 * easier to read in call sites; keep the legacy global wrappers for the
 * original API. */
int generate_moves_board(const Board *board, MoveList *move_list);
int pawn_moves(const Board *board, int row, int col, MoveList *move_list);
int knight_moves(const Board *board, int row, int col, MoveList *move_list);
int bishop_moves(const Board *board, int row, int col, MoveList *move_list);
int rook_moves(const Board *board, int row, int col, MoveList *move_list);
int queen_moves(const Board *board, int row, int col, MoveList *move_list);
int king_moves(const Board *board, int row, int col, MoveList *move_list);

#endif
