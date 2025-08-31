/* @(#)movegen.h - Move generation public API
 *
 * Public headers for move generation. This file defines the MoveList type
 * and declares the board-aware per-piece generators and the top-level
 * `moves` function. Generators append pseudo-legal moves into a MoveList
 * which callers can filter to create a final legal-move list.
 *
 * Copyright (C) 2025 John
 */
#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

/* MoveList: dynamic container for Move objects produced by generators.
 * - moves: pointer to allocated Move array (may be NULL until first use)
 * - count: number of valid entries in `moves`
 * - capacity: allocated capacity of `moves`
 */
typedef struct {
  Move *moves;
  int count;
  int capacity;
} MoveList;

/* MoveList helpers
 * - move_list_init: initialize an existing MoveList to an empty state.
 * - move_list_free: free any internal storage and reset to empty.
 * These never fail and accept NULL pointers as a no-op.
 */
void move_list_init(MoveList *mlist);
void move_list_free(MoveList *mlist);

/* Public, board-aware move generation APIs (preferred):
 * All functions return 1 on success, 0 on allocation failure.
 * Arguments:
 *  - brd: pointer to the Board instance to generate moves for (non-null)
 *  - move_list: pointer to an initialized MoveList used to append moves
 * The per-piece generators produce pseudo-legal moves for the piece at
 * (row,col) owned by the side to move in `brd`. Callers should call
 * `moves` (or `filter_pseudo_legal_moves`) to remove moves that would
 * leave the king in check.
 */
int moves(const Board *brd, MoveList *move_list);
int pawn_moves(const Board *brd, int row, int col, MoveList *move_list);
int knight_moves(const Board *brd, int row, int col, MoveList *move_list);
int bishop_moves(const Board *brd, int row, int col, MoveList *move_list);
int rook_moves(const Board *brd, int row, int col, MoveList *move_list);
int queen_moves(const Board *brd, int row, int col, MoveList *move_list);
int king_moves(const Board *brd, int row, int col, MoveList *move_list);

#endif
