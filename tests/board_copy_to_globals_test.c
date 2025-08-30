#include "board.h"
#include <stdio.h>

int run_board_copy_to_globals_test(void)
{
    Board b;
    board_init(&b);
    /* Make a small change */
    b.squares[4][4] = WHITE_QUEEN;
    b.current_player = BLACK;
    b.castling_rights = 0;
    b.en_passant_sq = EP_NONE;

    board_copy_to_globals(&b);

    if (board[4][4] != WHITE_QUEEN) return 1;
    if (current_player != BLACK) return 2;
    if (castling_rights != 0) return 3;
    if (en_passant_sq != EP_NONE) return 4;
    return 0;
}
