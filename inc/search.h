/**
 * @file search.h
 * @brief Public search API declarations.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "move_list.h"

/** Principal variation buffer size used across search code. */
#define PV_SIZE 64

/**
 * @struct SearchResult
 * @brief Result container returned by higher-level search drivers.
 */
typedef struct {
  int depth;        /**< The search depth reached */
  int score;        /**< The score found for the position (centipawns) */
  Move best_move;   /**< The best move discovered at the root */
  Move pv[PV_SIZE]; /**< Principal variation: list of moves from this node */
  int pv_length;    /**< Number of moves stored in pv */
} SearchResult;

/**
 * @struct SearchOptions
 * @brief Options controlling a single search invocation.
 */
typedef struct {
  int ponder;              /**< Non-zero when pondering is enabled */
  const char *searchmoves; /**< Optional UCI move list (NULL when unused) */
} SearchOptions;

/**
 * @brief Find the best move for the given root position.
 *
 * @param root_board Pointer to the board at the root position (required).
 * @param depth Target search depth in plies.
 * @param opts Optional search options (may be NULL).
 * @return Move chosen as the best move for the position.
 */
Move find_best_move(const Board *root_board, int depth,
                    const SearchOptions *opts);

/** Number of nodes searched (updated by the search implementation). */
extern volatile long nodes_searched;

/* Runtime-tunable search heuristics (for UCI A/B testing) */
void search_set_enable_dev_heuristics(int enable);
void search_set_enable_opening_capture_scaling(int enable);
void search_set_enable_mcts_ordering(int enable);

#endif /* SEARCH_H */
