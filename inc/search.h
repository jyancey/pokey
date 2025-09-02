/**
 * @file search.h
 * @brief Search API declarations
 *
 * Public interface for the engine's search facilities. Declares SearchResult
 * and the primary search functions. The implementation performs alpha-beta
 * search with iterative deepening and returns a principal variation.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "movegen.h"

/* Principal variation buffer size used across search code. */
#define PV_SIZE 64

/**
 * @struct SearchResult
 * @brief Result of a search invocation
 *
 * @var depth The search depth reached
 * @var score The score found for the position
 * @var best_move The best move discovered at the root
 * @var pv Array holding the principal variation moves
 * @var pv_length Number of moves in @c pv
 */
typedef struct {
  int depth;
  int score;
  Move best_move;
  /* Principal variation: list of moves from this node. */
  Move pv[PV_SIZE];
  int pv_length;
} SearchResult;

/**
 * @struct SearchOptions
 * @brief Options controlling a single search invocation
 *
 * @var ponder whether pondering mode is enabled
 * @var searchmoves NULL or space-separated UCI moves to limit search
 */
typedef struct {
  int ponder; /* whether pondering mode is enabled */
  const char *searchmoves; /* NULL or space-separated UCI moves to limit search */
} SearchOptions;

/**
 * @brief Core alpha-beta search entry
 *
 * @param brd Board to search (modified during search)
 * @param depth target depth
 * @param alpha alpha bound
 * @param beta beta bound
 * @return SearchResult containing score and PV
 */
SearchResult alphabeta(Board *brd, int depth, int alpha, int beta);

/**
 * @brief Find the best move at the given depth
 *
 * @param root_board const Board pointer representing root position
 * @param depth search depth
 * @param opts pointer to SearchOptions (may be NULL)
 * @return Move selected as best move
 */
Move find_best_move(const Board *root_board, int depth, const SearchOptions *opts);
/* evaluate_root_moves is an internal helper implemented in search.c */

/* Node counter for reporting */
extern volatile long nodes_searched;

#endif
