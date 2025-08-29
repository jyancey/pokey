#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "movegen.h"

typedef struct
{
    int depth;
    int score;
    Move best_move;
    /* Principal variation: list of moves from this node. */
    Move pv[64];
    int pv_length;
} SearchResult;

/* Note: minimax function was removed as it was unused and had a similar logical structure to the old alphabeta */
SearchResult alphabeta(Board *b, int depth, int alpha, int beta);
Move find_best_move(Board *b, int depth);

/* Node counter for reporting */
extern volatile long nodes_searched;

#endif
