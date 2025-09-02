/**
 * @file movegen.h
 * @brief Move generation public API
 *
 * Public headers for move generation. This file defines the MoveList type
 * and declares the board-aware per-piece generators and the top-level
 * `moves` function. Generators append pseudo-legal moves into a MoveList
 * which callers can filter to create a final legal-move list.
 *
 * @author John
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

/**
 * @struct MoveList
 * @brief Dynamic container for Move objects produced by generators
 *
 * Members:
 * - moves: pointer to allocated Move array (may be NULL until first use)
 * - count: number of valid entries in `moves`
 * - capacity: allocated capacity of `moves`
 */
typedef struct {
  Move *moves;    /**< pointer to allocated Move array (may be NULL) */
  int count;      /**< number of valid entries in `moves` */
  int capacity;   /**< allocated capacity of `moves` */
} MoveList;

/**
 * @brief Initialize an existing MoveList to an empty state.
 *
 * @param mlist pointer to MoveList to initialize (NULL accepted as no-op)
 */
void move_list_init(MoveList *mlist);

/**
 * @brief Free any internal storage of a MoveList and reset to empty.
 *
 * @param mlist pointer to MoveList to free (NULL accepted as no-op)
 */
void move_list_free(MoveList *mlist);

/**
 * @brief Generate all legal moves for the side to move in @c brd and append
 * them to @c move_list.
 *
 * @param brd pointer to Board to generate moves for
 * @param move_list pointer to initialized MoveList to append moves into
 * @return 1 on success, 0 on allocation failure
 */
int moves(const Board *brd, MoveList *move_list);

int pawn_moves(const Board *brd, int row, int col, MoveList *move_list);
int knight_moves(const Board *brd, int row, int col, MoveList *move_list);
int bishop_moves(const Board *brd, int row, int col, MoveList *move_list);
int rook_moves(const Board *brd, int row, int col, MoveList *move_list);
int queen_moves(const Board *brd, int row, int col, MoveList *move_list);
int king_moves(const Board *brd, int row, int col, MoveList *move_list);

#endif
