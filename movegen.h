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
void move_list_init(MoveList *ml);
void move_list_free(MoveList *ml);

/* Public, board-aware move generation APIs (preferred):
 * All functions return 1 on success, 0 on allocation failure.
 * Arguments:
 *  - board: pointer to the Board instance to generate moves for (non-null)
 *  - move_list: pointer to an initialized MoveList used to append moves
 * The per-piece generators produce pseudo-legal moves for the piece at
 * (row,col) owned by the side to move in `board`. Callers should call
 * `generate_moves_board` (or `filter_pseudo_legal_moves`) to remove moves
 * that would leave the king in check.
 */
int generate_moves_board(const Board *board, MoveList *move_list);
int pawn_moves(const Board *board, int row, int col, MoveList *move_list);
int knight_moves(const Board *board, int row, int col, MoveList *move_list);
int bishop_moves(const Board *board, int row, int col, MoveList *move_list);
int rook_moves(const Board *board, int row, int col, MoveList *move_list);
int queen_moves(const Board *board, int row, int col, MoveList *move_list);
int king_moves(const Board *board, int row, int col, MoveList *move_list);

#endif
