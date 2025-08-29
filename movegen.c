/* movegen.c
 *
 * Move generation for the chess engine.
 * Generates all legal moves for the current position.
 *
 * This implementation first generates all pseudo-legal moves (ignoring checks)
 * and then filters out those that leave the moving side's king in check.
 * This ensures a full legality filter for all move types (including captures,
 * promotions, en-passant, and castling).
 */
#include <stdlib.h>
#include "movegen.h"

void generate_moves(MoveList *move_list)
{
    /* First generate all pseudo-legal moves into a temporary list. */
    MoveList pseudo;
    pseudo.count = 0;

    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            int piece = BOARD(r, c);
            if (piece != EMPTY &&
                ((CURRENT_PLAYER == WHITE && is_white_piece(piece)) ||
                 (CURRENT_PLAYER == BLACK && is_black_piece(piece))))
            {

                switch (get_piece_type(piece))
                {
                case PAWN:
                    generate_pawn_moves(r, c, &pseudo);
                    break;
                case KNIGHT:
                    generate_knight_moves(r, c, &pseudo);
                    break;
                case BISHOP:
                    generate_bishop_moves(r, c, &pseudo);
                    break;
                case ROOK:
                    generate_rook_moves(r, c, &pseudo);
                    break;
                case QUEEN:
                    generate_queen_moves(r, c, &pseudo);
                    break;
                case KING:
                    generate_king_moves(r, c, &pseudo);
                    break;
                }
            }
        }
    }

    /* Now filter pseudo-legal moves by simulating each move and rejecting those
     * that leave the moving side's king in check. This ensures a full legality
     * filter for all move types (including captures, promotions, en-passant,
     * and castling). */
    move_list->count = 0;
    for (int i = 0; i < pseudo.count; i++)
    {
        Move m = pseudo.moves[i];

        /* Remember side to move before making the move */
        int moving_side = CURRENT_PLAYER;

        /* Apply move and test king safety */
        make_move(m);

        int king_r = -1, king_c = -1;
        int found = find_king_position(moving_side, &king_r, &king_c);
        int attacked = 0;
        if (found)
        {
            /* After make_move the CURRENT_PLAYER is the opponent, so check
             * whether the king of the moving side is attacked by CURRENT_PLAYER.
             */
            attacked = is_square_attacked(king_r, king_c, CURRENT_PLAYER);
        }
        else
        {
            /* No king found; treat as illegal to be safe. */
            attacked = 1;
        }

        unmake_move(m);

        if (!attacked)
        {
            move_list->moves[move_list->count++] = m;
        }
    }
}

void generate_pawn_moves(int row, int col, MoveList *move_list)
{
    int direction = (CURRENT_PLAYER == WHITE) ? -1 : 1;
    int start_row = (CURRENT_PLAYER == WHITE) ? 6 : 1;

    /* Move forward one square */
    if (is_valid_position(row + direction, col) && is_empty(row + direction, col))
    {
        int to_row = row + direction;
        /* Promotion on reaching last rank */
        if ((CURRENT_PLAYER == WHITE && to_row == 0) || (CURRENT_PLAYER == BLACK && to_row == 7))
        {
            /* generate promotion moves: Q, R, B, N */
            Move mq = {row, col, to_row, col, BOARD(row, col), EMPTY, QUEEN, castling_rights, en_passant_sq};
            Move mr = {row, col, to_row, col, BOARD(row, col), EMPTY, ROOK, castling_rights, en_passant_sq};
            Move mb = {row, col, to_row, col, BOARD(row, col), EMPTY, BISHOP, castling_rights, en_passant_sq};
            Move mn = {row, col, to_row, col, BOARD(row, col), EMPTY, KNIGHT, castling_rights, en_passant_sq};
            move_list->moves[move_list->count++] = mq;
            move_list->moves[move_list->count++] = mr;
            move_list->moves[move_list->count++] = mb;
            move_list->moves[move_list->count++] = mn;
        }
        else
        {
            Move move = {row, col, to_row, col, BOARD(row, col), EMPTY, 0, castling_rights, en_passant_sq};
            move_list->moves[move_list->count++] = move;
        }

        /* Move forward two squares from starting position */
        if (row == start_row && is_empty(row + 2 * direction, col))
        {
            Move move2 = {row, col, row + 2 * direction, col, BOARD(row, col), EMPTY, 0, castling_rights, en_passant_sq};
            move_list->moves[move_list->count++] = move2;
        }
    }

    /* Capture diagonally */
    int capture_dirs[2] = {-1, 1};
    for (int i = 0; i < 2; i++)
    {
        int new_row = row + direction;
        int new_col = col + capture_dirs[i];

        if (is_valid_position(new_row, new_col) &&
            !is_empty(new_row, new_col) &&
            ((CURRENT_PLAYER == WHITE && is_black_piece(BOARD(new_row, new_col))) ||
             (CURRENT_PLAYER == BLACK && is_white_piece(BOARD(new_row, new_col)))))
        {
            /* If capture leads to last rank, generate promotion captures */
            if ((CURRENT_PLAYER == WHITE && new_row == 0) || (CURRENT_PLAYER == BLACK && new_row == 7))
            {
                Move mq = {row, col, new_row, new_col, BOARD(row, col), BOARD(new_row, new_col), QUEEN, castling_rights, en_passant_sq};
                Move mr = {row, col, new_row, new_col, BOARD(row, col), BOARD(new_row, new_col), ROOK, castling_rights, en_passant_sq};
                Move mb = {row, col, new_row, new_col, BOARD(row, col), BOARD(new_row, new_col), BISHOP, castling_rights, en_passant_sq};
                Move mn = {row, col, new_row, new_col, BOARD(row, col), BOARD(new_row, new_col), KNIGHT, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = mq;
                move_list->moves[move_list->count++] = mr;
                move_list->moves[move_list->count++] = mb;
                move_list->moves[move_list->count++] = mn;
            }
            else
            {
                Move move = {row, col, new_row, new_col, BOARD(row, col), BOARD(new_row, new_col), 0, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = move;
            }
        }
    }

    /* En-passant capture: if en_passant_sq is set and the pawn can capture there */
    extern int en_passant_sq;
    if (en_passant_sq != -1)
    {
        int ep_row = en_passant_sq / 8;
        int ep_col = en_passant_sq % 8;
        if (ep_row == row + direction && abs(ep_col - col) == 1)
        {
            /* Ensure there is an enemy pawn on the proper square to capture */
            int cap_row = row;
            int cap_col = ep_col;
            if ((CURRENT_PLAYER == WHITE && is_black_piece(BOARD(cap_row, cap_col))) ||
                (CURRENT_PLAYER == BLACK && is_white_piece(BOARD(cap_row, cap_col))))
            {
                /* Legality check: simulate en-passant capture and ensure king is not left in check */
                Move epmove = {row, col, ep_row, ep_col, BOARD(row, col), BOARD(cap_row, cap_col), 0, castling_rights, en_passant_sq};
                /* apply */
                int saved_from = BOARD(row, col);
                int saved_to = BOARD(ep_row, ep_col);
                int saved_cap = BOARD(cap_row, cap_col);
                BOARD(ep_row, ep_col) = saved_from;
                BOARD(row, col) = EMPTY;
                BOARD(cap_row, cap_col) = EMPTY; /* captured pawn removed */
                int king_r, king_c;
                find_king_position(CURRENT_PLAYER, &king_r, &king_c);
                int attacked = is_square_attacked(king_r, king_c, (CURRENT_PLAYER == WHITE) ? BLACK : WHITE);
                /* undo */
                BOARD(row, col) = saved_from;
                BOARD(ep_row, ep_col) = saved_to;
                BOARD(cap_row, cap_col) = saved_cap;
                if (!attacked)
                {
                    move_list->moves[move_list->count++] = epmove;
                }
            }
        }
    }
}

void generate_knight_moves(int row, int col, MoveList *move_list)
{
    int knight_moves[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};

    for (int i = 0; i < 8; i++)
    {
        int new_row = row + knight_moves[i][0];
        int new_col = col + knight_moves[i][1];

        if (is_valid_position(new_row, new_col))
        {
            if (is_empty(new_row, new_col) ||
                ((CURRENT_PLAYER == WHITE && is_black_piece(BOARD(new_row, new_col))) ||
                 (CURRENT_PLAYER == BLACK && is_white_piece(BOARD(new_row, new_col)))))
            {
                Move move = {row, col, new_row, new_col, BOARD(row, col),
                             is_empty(new_row, new_col) ? EMPTY : BOARD(new_row, new_col), 0, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = move;
            }
        }
    }
}

void generate_bishop_moves(int row, int col, MoveList *move_list)
{
    int directions[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

    for (int d = 0; d < 4; d++)
    {
        for (int i = 1; i < BOARD_SIZE; i++)
        {
            int new_row = row + directions[d][0] * i;
            int new_col = col + directions[d][1] * i;

            if (!is_valid_position(new_row, new_col))
                break;

            if (is_empty(new_row, new_col))
            {
                Move move = {row, col, new_row, new_col, BOARD(row, col), EMPTY, 0, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = move;
            }
            else
            {
                if ((CURRENT_PLAYER == WHITE && is_black_piece(BOARD(new_row, new_col))) ||
                    (CURRENT_PLAYER == BLACK && is_white_piece(BOARD(new_row, new_col))))
                {
                    Move move = {row, col, new_row, new_col, BOARD(row, col),
                                 BOARD(new_row, new_col), 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = move;
                }
                break;
            }
        }
    }
}

void generate_rook_moves(int row, int col, MoveList *move_list)
{
    int directions[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    for (int d = 0; d < 4; d++)
    {
        for (int i = 1; i < BOARD_SIZE; i++)
        {
            int new_row = row + directions[d][0] * i;
            int new_col = col + directions[d][1] * i;

            if (!is_valid_position(new_row, new_col))
                break;

            if (is_empty(new_row, new_col))
            {
                Move move = {row, col, new_row, new_col, BOARD(row, col), EMPTY, 0, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = move;
            }
            else
            {
                if ((CURRENT_PLAYER == WHITE && is_black_piece(BOARD(new_row, new_col))) ||
                    (CURRENT_PLAYER == BLACK && is_white_piece(BOARD(new_row, new_col))))
                {
                    Move move = {row, col, new_row, new_col, BOARD(row, col),
                                 BOARD(new_row, new_col), 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = move;
                }
                break;
            }
        }
    }
}

void generate_queen_moves(int row, int col, MoveList *move_list)
{
    /* Queen moves like rook and bishop combined */
    generate_rook_moves(row, col, move_list);
    generate_bishop_moves(row, col, move_list);
}

void generate_king_moves(int row, int col, MoveList *move_list)
{
    int king_moves[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

    for (int i = 0; i < 8; i++)
    {
        int new_row = row + king_moves[i][0];
        int new_col = col + king_moves[i][1];

        if (is_valid_position(new_row, new_col))
        {
            if (is_empty(new_row, new_col) ||
                ((current_player == WHITE && is_black_piece(board[new_row][new_col])) ||
                 (current_player == BLACK && is_white_piece(board[new_row][new_col]))))
            {
                Move move = {row, col, new_row, new_col, BOARD(row, col),
                             is_empty(new_row, new_col) ? EMPTY : BOARD(new_row, new_col), 0, castling_rights, en_passant_sq};
                move_list->moves[move_list->count++] = move;
            }
        }
    }

    /* Castling generation: check castling_rights and empty squares between king and rook
     * Note: This implementation does not currently check for checks on the path; it only
     * generates the candidate moves which should be filtered by legality check later.
     */
    extern int castling_rights;
    if (get_piece_type(BOARD(row, col)) == KING)
    {
        if (CURRENT_PLAYER == WHITE)
        {
            /* White king at row 7 */
            if ((castling_rights & 1) && is_empty(7, 5) && is_empty(7, 6))
            {
                /* squares king passes through: e1(7,4), f1(7,5), g1(7,6) */
                if (!is_square_attacked(7, 4, BLACK) && !is_square_attacked(7, 5, BLACK) && !is_square_attacked(7, 6, BLACK))
                {
                    Move kside = {7, 4, 7, 6, BOARD(7, 4), EMPTY, 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = kside;
                }
            }
            if ((castling_rights & 2) && is_empty(7, 1) && is_empty(7, 2) && is_empty(7, 3))
            {
                /* squares e1(7,4), d1(7,3), c1(7,2) */
                if (!is_square_attacked(7, 4, BLACK) && !is_square_attacked(7, 3, BLACK) && !is_square_attacked(7, 2, BLACK))
                {
                    Move qside = {7, 4, 7, 2, BOARD(7, 4), EMPTY, 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = qside;
                }
            }
        }
        else
        {
            /* Black king at row 0 */
            if ((castling_rights & 4) && is_empty(0, 5) && is_empty(0, 6))
            {
                if (!is_square_attacked(0, 4, WHITE) && !is_square_attacked(0, 5, WHITE) && !is_square_attacked(0, 6, WHITE))
                {
                    Move kside = {0, 4, 0, 6, BOARD(0, 4), EMPTY, 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = kside;
                }
            }
            if ((castling_rights & 8) && is_empty(0, 1) && is_empty(0, 2) && is_empty(0, 3))
            {
                if (!is_square_attacked(0, 4, WHITE) && !is_square_attacked(0, 3, WHITE) && !is_square_attacked(0, 2, WHITE))
                {
                    Move qside = {0, 4, 0, 2, BOARD(0, 4), EMPTY, 0, castling_rights, en_passant_sq};
                    move_list->moves[move_list->count++] = qside;
                }
            }
        }
    }
}
