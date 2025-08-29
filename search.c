/* search.c - Implements the search algorithms for the chess engine
 *
 * This file contains the implementation of the alpha-beta pruning algorithm
 * using the negamax framework to find the best move in a given position.
 */

#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <stdatomic.h>
#include <string.h>
#include "movegen.h"
#include "board.h"
#include "search.h"

volatile long nodes_searched = 0;

/* Alpha-Beta search using the negamax framework. */
/* The score is always from the perspective of the current player. */
SearchResult alphabeta(Board *b, int depth, int alpha, int beta)
{
    SearchResult result;
    result.depth = depth;
    result.score = INT_MIN;
    result.best_move = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, b->castling_rights, b->en_passant_sq};

    /* Base case: evaluate position */
    if (depth == 0)
    {
        /* The evaluation function now returns a score from the current player's perspective */
        result.score = evaluate_position();
        return result;
    }

    /* Check for external stop request */
    extern volatile int stop_search;
    if (stop_search)
    {
        /* Ensure active board is set so evaluation uses the correct position */
        set_active_board((int (*)[BOARD_SIZE])b->squares, &b->current_player);
        result.score = evaluate_position();
        set_active_board(NULL, NULL);
        return result;
    }

    /* Ensure active pointers point to this Board for helpers and evaluation */
    set_active_board((int (*)[BOARD_SIZE])b->squares, &b->current_player);

    /* Generate moves using the active board */
    MoveList move_list;
    generate_moves(&move_list);
    /* Account for the node we just entered */
    extern volatile long nodes_searched;
    nodes_searched++;

    /* Handle terminal nodes (checkmate or stalemate) */
    if (move_list.count == 0)
    {
        /* Check if the king is in check to distinguish checkmate from stalemate. */
        int king_r, king_c;
        if (find_king_position_board(b, b->current_player, &king_r, &king_c) &&
            is_square_attacked_board(b, king_r, king_c, (b->current_player == WHITE) ? BLACK : WHITE))
        {
            /* Checkmate: a large negative score from the current player's perspective.
             * Add depth to the score to prefer mates at a shallower depth. */
            result.score = -20000 - depth;
        }
        else
        {
            /* Stalemate */
            result.score = 0;
        }
    set_active_board(NULL, NULL);
    return result;
    }

    int max_eval = INT_MIN;
    Move best_move = move_list.moves[0]; /* Default to first move */
    SearchResult best_result_child = {0};

    for (int i = 0; i < move_list.count; i++)
    {
        /* Check for external stop request periodically */
        if (stop_search)
        {
            /* Return a conservative evaluation so the caller can pick a move */
            result.score = max_eval == INT_MIN ? evaluate_position() : max_eval;
            result.best_move = best_move;
            set_active_board(NULL, NULL);
            return result;
        }

        /* Apply move to the board copy using board_make_move/unmake_move */
        board_make_move(b, &move_list.moves[i]);
        /* Recursive call for the other player. The returned score is from their perspective,
         * so we negate it to get it back to our perspective.
         */
        SearchResult sub_result = alphabeta(b, depth - 1, -beta, -alpha);
        int eval = -sub_result.score;
        board_unmake_move(b, &move_list.moves[i]);

        if (eval > max_eval)
        {
            max_eval = eval;
            best_move = move_list.moves[i];
            best_result_child = sub_result;
        }

        alpha = (alpha > eval) ? alpha : eval;
        if (beta <= alpha)
            break; /* Alpha-beta pruning */
    }

    result.score = max_eval;
    result.best_move = best_move;
    /* Build PV: current best move followed by child's PV */
    result.pv_length = 0;
    if (best_move.from_row != -1)
    {
        result.pv[0] = best_move;
        result.pv_length = 1;
        if (best_result_child.pv_length > 0)
        {
            int copy_len = best_result_child.pv_length;
            for (int k = 0; k < copy_len; k++)
            {
                if (result.pv_length < (int)(sizeof(result.pv) / sizeof(result.pv[0])))
                {
                    result.pv[result.pv_length++] = best_result_child.pv[k];
                }
            }
        }
    }
    set_active_board(NULL, NULL);
    return result;
}

/* Find the best move using advanced search */
Move find_best_move(Board *root_board, int depth)
{
    /* Iterative deepening: perform increasing depth searches so we can report
     * intermediate best moves and be responsive to stop_search. */
    extern volatile int stop_search;
    extern volatile long nodes_searched;

    Move best = (Move){-1, -1, -1, -1, EMPTY, EMPTY, 0, castling_rights, en_passant_sq};

    for (int d = 1; d <= depth; d++)
    {
        nodes_searched = 0;
        /* Make a temporary board copy for this depth search so we can safely
         * operate without changing the caller's Board. alphabeta expects the
         * active board pointer to be set to the board passed in for move gen
         * and other helpers; we will set it temporarily inside alphabeta.
         */
        Board tmp;
        board_copy(&tmp, root_board);
        SearchResult res = alphabeta(&tmp, d, INT_MIN, INT_MAX);
        if (res.best_move.from_row != -1)
            best = res.best_move;

        /* Build PV string */
        char pvbuf[256] = {0};
        char tmpstr[16];
        size_t pvpos = 0;
        for (int i = 0; i < res.pv_length; i++)
        {
            Move m = res.pv[i];
            if (m.from_row == -1)
                break;
            int n = snprintf(tmpstr, sizeof(tmpstr), "%c%d%c%d",
                             'a' + m.from_col, '8' - m.from_row,
                             'a' + m.to_col, '8' - m.to_row);
            if (n <= 0)
                continue;
            if (pvpos + (size_t)n + 2 >= sizeof(pvbuf))
                break;
            memcpy(pvbuf + pvpos, tmpstr, (size_t)n);
            pvpos += (size_t)n;
            if (i < res.pv_length - 1)
            {
                pvbuf[pvpos++] = ' ';
            }
            pvbuf[pvpos] = '\0';
        }

        /* Report info: depth, nodes, score, pv */
        printf("info depth %d nodes %ld score %d pv %s\n", d, nodes_searched, res.score, pvbuf);
        fflush(stdout);

        if (stop_search)
            break;
    }
    return best;
}
