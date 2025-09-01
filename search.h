/* @(#)search.h - Search API declarations
 *
 * Public interface for the engine's search facilities. Declares SearchResult
 * and the primary search functions. The implementation performs alpha-beta
 * search with iterative deepening and returns a principal variation.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "movegen.h"

/* Principal variation buffer size used across search code. */
#define PV_SIZE 64

typedef struct {
  int depth;
  int score;
  Move best_move;
  /* Principal variation: list of moves from this node. */
  Move pv[PV_SIZE];
  int pv_length;
} SearchResult;

typedef struct {
  int ponder; /* whether pondering mode is enabled */
  const char
      *searchmoves; /* NULL or space-separated UCI moves to limit search */
} SearchOptions;

SearchResult alphabeta(Board *brd, int depth, int alpha, int beta);
Move find_best_move(Board *root_board, int depth, const SearchOptions *opts);
static void evaluate_root_moves(Board *working, MoveList *out_ml, int depth,
                                SearchResult *res);

/* Node counter for reporting */
extern volatile long nodes_searched;

#endif
