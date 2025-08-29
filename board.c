/* board.c - Implementation of chess board functionalities */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "board.h"

/* Piece-Square Tables (from white's perspective) */
static const int pawn_pst[64] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
    5, 5, 10, 25, 25, 10, 5, 5,
    0, 0, 0, 20, 20, 0, 0, 0,
    5, -5, -10, 0, 0, -10, -5, 5,
    5, 10, 10, -20, -20, 10, 10, 5,
    0, 0, 0, 0, 0, 0, 0, 0};

static const int knight_pst[64] = {
    -50, -40, -30, -30, -30, -30, -40, -50,
    -40, -20, 0, 0, 0, 0, -20, -40,
    -30, 0, 10, 15, 15, 10, 0, -30,
    -30, 5, 15, 20, 20, 15, 5, -30,
    -30, 0, 15, 20, 20, 15, 0, -30,
    -30, 5, 10, 15, 15, 10, 5, -30,
    -40, -20, 0, 5, 5, 0, -20, -40,
    -50, -40, -30, -30, -30, -30, -40, -50};

static const int bishop_pst[64] = {
    -20, -10, -10, -10, -10, -10, -10, -20,
    -10, 0, 0, 0, 0, 0, 0, -10,
    -10, 0, 5, 10, 10, 5, 0, -10,
    -10, 5, 5, 10, 10, 5, 5, -10,
    -10, 0, 10, 10, 10, 10, 0, -10,
    -10, 10, 10, 10, 10, 10, 10, -10,
    -10, 5, 0, 0, 0, 0, 5, -10,
    -20, -10, -10, -10, -10, -10, -10, -20};

static const int rook_pst[64] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    5, 10, 10, 10, 10, 10, 10, 5,
    -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5,
    0, 0, 0, 5, 5, 0, 0, 0};

static const int queen_pst[64] = {
    -20, -10, -10, -5, -5, -10, -10, -20,
    -10, 0, 0, 0, 0, 0, 0, -10,
    -10, 0, 5, 5, 5, 5, 0, -10,
    -5, 0, 5, 5, 5, 5, 0, -5,
    0, 0, 5, 5, 5, 5, 0, -5,
    -10, 5, 5, 5, 5, 5, 0, -10,
    -10, 0, 5, 0, 0, 0, 0, -10,
    -20, -10, -10, -5, -5, -10, -10, -20};

static const int king_pst[64] = {
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -20, -30, -30, -40, -40, -30, -30, -20,
    -10, -20, -20, -20, -20, -20, -20, -10,
    20, 20, 0, 0, 0, 0, 20, 20,
    20, 30, 10, 0, 0, 10, 30, 20};

int board[BOARD_SIZE][BOARD_SIZE];
int current_player = WHITE;
int move_count = 0;
int castling_rights = 0;
int en_passant_sq = -1;

/* Pointer indirection so we can point to either the global board or a thread-local
 * board copy. By default these point to the globals above. */
int (*board_ptr)[BOARD_SIZE] = board;
int *current_player_ptr = &current_player;

/* Allocate and return a heap-allocated copy of the current global board and player.
 * Caller is responsible for free()'ing the returned memory block for the board
 * and the player pointer. */
int (*copy_board(void))[BOARD_SIZE]
{
    int (*bcopy)[BOARD_SIZE] = malloc(sizeof(int[BOARD_SIZE][BOARD_SIZE]));
    if (!bcopy)
        return NULL;
    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            bcopy[r][c] = board[r][c];
        }
    }
    return bcopy;
}

/* Allocate and return a heap-allocated copy of the current player.
 * Caller is responsible for free()'ing the returned pointer. */
int *copy_current_player(void)
{
    int *p = malloc(sizeof(int));
    if (!p)
        return NULL;
    *p = current_player;
    return p;
}

/* Set the active pointers to point to the provided buffer (or NULL to reset to globals) */
void set_active_board(int (*bptr)[BOARD_SIZE], int *player_ptr)
{
    if (bptr)
        board_ptr = bptr;
    else
        board_ptr = board;
    if (player_ptr)
        current_player_ptr = player_ptr;
    else
        current_player_ptr = &current_player;
}

/* Initialize the board to starting position */
void init_board(void)
{
    /* Clear board */
    for (int i = 0; i < BOARD_SIZE; i++)
    {
        for (int j = 0; j < BOARD_SIZE; j++)
        {
            board[i][j] = EMPTY;
        }
    }

    /* Set up pawns */
    for (int i = 0; i < BOARD_SIZE; i++)
    {
        board[1][i] = BLACK_PAWN;
        board[6][i] = WHITE_PAWN;
    }

    /* Set up other pieces */
    board[0][0] = BLACK_ROOK;
    board[0][1] = BLACK_KNIGHT;
    board[0][2] = BLACK_BISHOP;
    board[0][3] = BLACK_QUEEN;
    board[0][4] = BLACK_KING;
    board[0][5] = BLACK_BISHOP;
    board[0][6] = BLACK_KNIGHT;
    board[0][7] = BLACK_ROOK;

    board[7][0] = WHITE_ROOK;
    board[7][1] = WHITE_KNIGHT;
    board[7][2] = WHITE_BISHOP;
    board[7][3] = WHITE_QUEEN;
    board[7][4] = WHITE_KING;
    board[7][5] = WHITE_BISHOP;
    board[7][6] = WHITE_KNIGHT;
    board[7][7] = WHITE_ROOK;

    current_player = WHITE;
    move_count = 0;
    castling_rights = 1 | 2 | 4 | 8; /* All castling rights available in start pos */
    en_passant_sq = -1;

    /* Ensure indirect pointers point to the primary globals by default */
    set_active_board(NULL, NULL);
}

/* Initialize a Board struct to the starting position (does not touch globals) */
void board_init(Board *b)
{
    if (!b)
        return;
    for (int r = 0; r < BOARD_SIZE; r++)
        for (int c = 0; c < BOARD_SIZE; c++)
            b->squares[r][c] = EMPTY;

    for (int i = 0; i < BOARD_SIZE; i++)
    {
        b->squares[1][i] = BLACK_PAWN;
        b->squares[6][i] = WHITE_PAWN;
    }

    b->squares[0][0] = BLACK_ROOK;
    b->squares[0][1] = BLACK_KNIGHT;
    b->squares[0][2] = BLACK_BISHOP;
    b->squares[0][3] = BLACK_QUEEN;
    b->squares[0][4] = BLACK_KING;
    b->squares[0][5] = BLACK_BISHOP;
    b->squares[0][6] = BLACK_KNIGHT;
    b->squares[0][7] = BLACK_ROOK;

    b->squares[7][0] = WHITE_ROOK;
    b->squares[7][1] = WHITE_KNIGHT;
    b->squares[7][2] = WHITE_BISHOP;
    b->squares[7][3] = WHITE_QUEEN;
    b->squares[7][4] = WHITE_KING;
    b->squares[7][5] = WHITE_BISHOP;
    b->squares[7][6] = WHITE_KNIGHT;
    b->squares[7][7] = WHITE_ROOK;

    b->current_player = WHITE;
    b->castling_rights = CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN | CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN;
    b->en_passant_sq = EP_NONE;
    b->halfmove_clock = 0;
    b->fullmove_number = 1;
}

/* Parse a FEN into a Board struct (does not modify globals). Returns 0 on success, -1 on parse error. */
int board_from_fen(Board *b, const char *fen)
{
    if (!b || !fen)
        return -1;
    /* Clear board */
    for (int r = 0; r < BOARD_SIZE; r++)
        for (int c = 0; c < BOARD_SIZE; c++)
            b->squares[r][c] = EMPTY;

    int row = 0, col = 0;
    const char *p = fen;

    /* Pieces */
    while (*p && *p != ' ')
    {
        if (*p == '/')
        {
            row++;
            col = 0;
        }
        else if (isdigit(*p))
        {
            col += (*p - '0');
        }
        else if (isalpha(*p))
        {
            if (row < BOARD_SIZE && col < BOARD_SIZE)
            {
                int piece = EMPTY;
                switch (*p)
                {
                case 'p': piece = BLACK_PAWN; break;
                case 'n': piece = BLACK_KNIGHT; break;
                case 'b': piece = BLACK_BISHOP; break;
                case 'r': piece = BLACK_ROOK; break;
                case 'q': piece = BLACK_QUEEN; break;
                case 'k': piece = BLACK_KING; break;
                case 'P': piece = WHITE_PAWN; break;
                case 'N': piece = WHITE_KNIGHT; break;
                case 'B': piece = WHITE_BISHOP; break;
                case 'R': piece = WHITE_ROOK; break;
                case 'Q': piece = WHITE_QUEEN; break;
                case 'K': piece = WHITE_KING; break;
                }
                b->squares[row][col] = piece;
                col++;
            }
        }
        p++;
    }

    /* Advance to active color */
    while (*p && *p != ' ') p++;
    while (*p == ' ') p++;

    if (*p == 'w') b->current_player = WHITE;
    else if (*p == 'b') b->current_player = BLACK;

    while (*p && *p != ' ') p++;
    while (*p == ' ') p++;

    /* Castling */
    b->castling_rights = 0;
    if (*p != '-')
    {
        while (*p && *p != ' ')
        {
            switch (*p)
            {
            case 'K': b->castling_rights |= CASTLE_WHITE_KING; break;
            case 'Q': b->castling_rights |= CASTLE_WHITE_QUEEN; break;
            case 'k': b->castling_rights |= CASTLE_BLACK_KING; break;
            case 'q': b->castling_rights |= CASTLE_BLACK_QUEEN; break;
            }
            p++;
        }
    }
    else if (*p == '-')
    {
        p++;
    }

    while (*p && *p != ' ') p++;
    while (*p == ' ') p++;

    /* En-passant */
    b->en_passant_sq = EP_NONE;
    if (*p != '-' && isalpha(*p))
    {
        char file = *p;
        char rank = *(p + 1);
        if (file >= 'a' && file <= 'h' && rank >= '1' && rank <= '8')
        {
            int col_idx = file - 'a';
            int row_idx = 8 - (rank - '0');
            b->en_passant_sq = row_idx * 8 + col_idx;
        }
        p += 2;
    }
    else if (*p == '-')
    {
        p++;
    }

    while (*p && *p != ' ') p++;
    while (*p == ' ') p++;

    /* Fullmove number */
    if (*p)
    {
        int fullmove_number = atoi(p);
        b->fullmove_number = (fullmove_number > 0) ? fullmove_number : 1;
        b->halfmove_clock = 0; /* not parsed here */
    }
    else
    {
        b->fullmove_number = 1;
        b->halfmove_clock = 0;
    }

    return 0;
}

/* Copy one Board struct to another */
void board_copy(Board *dst, const Board *src)
{
    if (!dst || !src)
        return;
    for (int r = 0; r < BOARD_SIZE; r++)
        for (int c = 0; c < BOARD_SIZE; c++)
            dst->squares[r][c] = src->squares[r][c];
    dst->current_player = src->current_player;
    dst->castling_rights = src->castling_rights;
    dst->en_passant_sq = src->en_passant_sq;
    dst->halfmove_clock = src->halfmove_clock;
    dst->fullmove_number = src->fullmove_number;
}

/* Copy current global state into dst Board */
void board_from_globals(Board *dst)
{
    if (!dst)
        return;
    for (int r = 0; r < BOARD_SIZE; r++)
        for (int c = 0; c < BOARD_SIZE; c++)
            dst->squares[r][c] = board[r][c];
    dst->current_player = current_player;
    dst->castling_rights = castling_rights;
    dst->en_passant_sq = en_passant_sq;
    dst->halfmove_clock = 0;
    dst->fullmove_number = 1;
}

/* Helper: set active pointers to a Board instance (or reset to globals) */
static void set_active_board_from_Board(Board *b)
{
    if (b)
    {
        /* point board_ptr to the Board.squares and current_player_ptr to its field */
        board_ptr = (int (*)[BOARD_SIZE])b->squares;
        current_player_ptr = &b->current_player;
    }
    else
    {
        set_active_board(NULL, NULL);
    }
}

/* Canonical Board-aware make/unmake that operate on a provided Board object.
 * For now these functions temporarily switch the active pointers to the
 * provided Board, call the existing global make_move/unmake_move logic, then
 * copy back any special state into the Board structure. This keeps behavior
 * identical while we incrementally migrate internals.
 */
void board_make_move(Board *b, Move *move)
{
    if (!b)
        return;
    /* Save global special state so we can restore it after operating on b */
    int saved_castling = castling_rights;
    int saved_ep = en_passant_sq;

    /* Set globals required by existing move code to the Board's state */
    castling_rights = b->castling_rights;
    en_passant_sq = b->en_passant_sq;

    /* Point the BOARD/CURRENT_PLAYER macros at the Board's fields */
    set_active_board_from_Board(b);

    /* Call existing make_move implementation which will operate via BOARD/CURRENT_PLAYER */
    make_move(move);

    /* Update the Board struct with possibly-changed special state */
    b->castling_rights = castling_rights;
    b->en_passant_sq = en_passant_sq;

    /* Restore global pointers and special state */
    set_active_board(NULL, NULL);
    castling_rights = saved_castling;
    en_passant_sq = saved_ep;
}

void board_unmake_move(Board *b, Move *move)
{
    if (!b)
        return;

    int saved_castling = castling_rights;
    int saved_ep = en_passant_sq;

    castling_rights = b->castling_rights;
    en_passant_sq = b->en_passant_sq;

    set_active_board_from_Board(b);
    unmake_move(move);

    b->castling_rights = castling_rights;
    b->en_passant_sq = en_passant_sq;

    set_active_board(NULL, NULL);
    castling_rights = saved_castling;
    en_passant_sq = saved_ep;
}

/* Load a position from a FEN string */
void load_fen(const char *fen)
{
    /* Clear board */
    for (int r = 0; r < BOARD_SIZE; r++)
        for (int c = 0; c < BOARD_SIZE; c++)
            board[r][c] = EMPTY;

    int row = 0, col = 0;
    const char *p = fen;

    /* 1. Piece placement */
    while (*p && *p != ' ')
    {
        if (*p == '/')
        {
            row++;
            col = 0;
        }
        else if (isdigit(*p))
        {
            col += (*p - '0');
        }
        else if (isalpha(*p))
        {
            if (row < BOARD_SIZE && col < BOARD_SIZE)
            {
                int piece = EMPTY;
                switch (*p)
                {
                case 'p':
                    piece = BLACK_PAWN;
                    break;
                case 'n':
                    piece = BLACK_KNIGHT;
                    break;
                case 'b':
                    piece = BLACK_BISHOP;
                    break;
                case 'r':
                    piece = BLACK_ROOK;
                    break;
                case 'q':
                    piece = BLACK_QUEEN;
                    break;
                case 'k':
                    piece = BLACK_KING;
                    break;
                case 'P':
                    piece = WHITE_PAWN;
                    break;
                case 'N':
                    piece = WHITE_KNIGHT;
                    break;
                case 'B':
                    piece = WHITE_BISHOP;
                    break;
                case 'R':
                    piece = WHITE_ROOK;
                    break;
                case 'Q':
                    piece = WHITE_QUEEN;
                    break;
                case 'K':
                    piece = WHITE_KING;
                    break;
                }
                board[row][col] = piece;
                col++;
            }
        }
        p++;
    }

    /* Skip to active color */
    while (*p && *p != ' ')
        p++;
    while (*p == ' ')
        p++;

    /* 2. Active color */
    if (*p == 'w')
    {
        current_player = WHITE;
    }
    else if (*p == 'b')
    {
        current_player = BLACK;
    }

    /* Advance past active color field */
    while (*p && *p != ' ')
        p++;
    while (*p == ' ')
        p++;

    /* 3. Castling availability */
    castling_rights = 0;
    if (*p == '-')
    {
        /* no castling rights */
        p++;
    }
    else
    {
        while (*p && *p != ' ')
        {
            switch (*p)
            {
            case 'K':
                castling_rights |= 1;
                break; /* white king-side */
            case 'Q':
                castling_rights |= 2;
                break; /* white queen-side */
            case 'k':
                castling_rights |= 4;
                break; /* black king-side */
            case 'q':
                castling_rights |= 8;
                break; /* black queen-side */
            }
            p++;
        }
    }

    /* Advance past castling field */
    while (*p && *p != ' ')
        p++;
    while (*p == ' ')
        p++;

    /* 4. En-passant target square */
    en_passant_sq = -1;
    if (*p != '-' && isalpha(*p))
    {
        /* expect file then rank, e.g. 'e3' */
        char file = *p;
        char rank = *(p + 1);
        if (file >= 'a' && file <= 'h' && rank >= '1' && rank <= '8')
        {
            int col_idx = file - 'a';
            int row_idx = 8 - (rank - '0');
            en_passant_sq = row_idx * 8 + col_idx;
        }
        /* advance past the two-char square */
        p += 2;
    }
    else if (*p == '-')
    {
        p++;
    }

    /* Advance to fullmove number (skip spaces) */
    while (*p && *p != ' ')
        p++;
    while (*p == ' ')
        p++;

    /* Parse fullmove number if present to estimate move_count (ply) */
    if (*p)
    {
        int fullmove_number = atoi(p);
        if (fullmove_number > 0)
        {
            move_count = (fullmove_number - 1) * 2 + (current_player == BLACK);
        }
        else
        {
            move_count = 0;
        }
    }
    else
    {
        move_count = 0;
    }
}

/* Print the board to console */
void print_board(void)
{
    char board_str[1024];
    sprint_board(board_str, sizeof(board_str));
    printf("\n%s\n\n", board_str);
}

/* Make a move on the board */
void make_move(Move *move)
{
    if (!move)
        return;

    /* Save previous special state into the move so unmake can restore it */
    move->prev_castling_rights = castling_rights;
    move->prev_en_passant_sq = en_passant_sq;

    int piece_to_move = move->piece;
    if (move->promotion != 0)
    {
        /* Handle promotion */
        piece_to_move = move->promotion | get_piece_color(move->piece);
    }

    /* Handle en-passant capture */
    if (get_piece_type(move->piece) == PAWN && (move->to_row * 8 + move->to_col) == en_passant_sq && move->from_col != move->to_col)
    {
        /* The captured pawn is on the same row as the moving pawn, at the target column. Remove it. */
        int cap_row = move->from_row;
        BOARD(cap_row, move->to_col) = EMPTY;
    }

    /* Handle castling: move rook if king moves two squares horizontally */
    if (get_piece_type(move->piece) == KING && abs(move->to_col - move->from_col) == 2)
    {
        /* King-side castling */
        if (move->to_col > move->from_col)
        {
            /* Move rook from h-file to f-file */
            int rook_row = move->from_row;
            BOARD(rook_row, 5) = BOARD(rook_row, 7);
            BOARD(rook_row, 7) = EMPTY;
        }
        else
        {
            /* Queen-side: move rook from a-file to d-file */
            int rook_row = move->from_row;
            BOARD(rook_row, 3) = BOARD(rook_row, 0);
            BOARD(rook_row, 0) = EMPTY;
        }
    }

    BOARD(move->to_row, move->to_col) = piece_to_move;
    BOARD(move->from_row, move->from_col) = EMPTY;

    /* Update castling rights: if king or rook moved/captured remove rights */
    if (get_piece_type(move->piece) == KING)
    {
        if (CURRENT_PLAYER == WHITE)
        {
            castling_rights &= ~(CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN);
        }
        else
        {
            castling_rights &= ~(CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN);
        }
    }
    if (get_piece_type(move->piece) == ROOK)
    {
        if (CURRENT_PLAYER == WHITE)
        {
            if (move->from_row == 7 && move->from_col == 0)
                castling_rights &= ~CASTLE_WHITE_QUEEN;
            if (move->from_row == 7 && move->from_col == 7)
                castling_rights &= ~CASTLE_WHITE_KING;
        }
        else
        {
            if (move->from_row == 0 && move->from_col == 0)
                castling_rights &= ~CASTLE_BLACK_QUEEN;
            if (move->from_row == 0 && move->from_col == 7)
                castling_rights &= ~CASTLE_BLACK_KING;
        }
    }
    /* If a rook was captured, clear its castling rights */
    if (move->captured_piece != EMPTY && get_piece_type(move->captured_piece) == ROOK)
    {
        int cap_r = move->to_row, cap_c = move->to_col;
        if (cap_r == 7 && cap_c == 0)
            castling_rights &= ~CASTLE_WHITE_QUEEN;
        if (cap_r == 7 && cap_c == 7)
            castling_rights &= ~CASTLE_WHITE_KING;
        if (cap_r == 0 && cap_c == 0)
            castling_rights &= ~CASTLE_BLACK_QUEEN;
        if (cap_r == 0 && cap_c == 7)
            castling_rights &= ~CASTLE_BLACK_KING;
    }

    /* Update en-passant target: if pawn moved two squares, set target; otherwise clear */
    if (get_piece_type(move->piece) == PAWN && abs(move->to_row - move->from_row) == 2)
    {
        int ep_row = (move->from_row + move->to_row) / 2;
        en_passant_sq = ep_row * 8 + move->to_col;
    }
    else
    {
        en_passant_sq = EP_NONE;
    }

    CURRENT_PLAYER = (CURRENT_PLAYER == WHITE) ? BLACK : WHITE;
    move_count++;
}

/* Unmake a move (reverse it) */
void unmake_move(Move *move)
{
    if (!move)
        return;

    /* Restore side to move */
    CURRENT_PLAYER = (CURRENT_PLAYER == WHITE) ? BLACK : WHITE;

    /* Undo the move */
    BOARD(move->from_row, move->from_col) = move->piece;
    BOARD(move->to_row, move->to_col) = move->captured_piece;

    /* Restore captured pawn for en-passant undo. The generic undo places the captured
     * piece on the 'to' square, which is wrong for en-passant. We must move it to
     * its original square. */
    if (get_piece_type(move->piece) == PAWN && move->from_col != move->to_col && move->to_row * 8 + move->to_col == move->prev_en_passant_sq)
    {
        BOARD(move->to_row, move->to_col) = EMPTY; /* The 'to' square should be empty */
        /* If captured_piece is not in the move (e.g. from UCI), deduce it. */
        int captured_pawn = (move->captured_piece != EMPTY) ? move->captured_piece : ((CURRENT_PLAYER == WHITE) ? BLACK_PAWN : WHITE_PAWN);
        BOARD(move->from_row, move->to_col) = captured_pawn;
    }

    /* Undo castling rook move if king moved two squares */
    if (get_piece_type(move->piece) == KING && abs(move->to_col - move->from_col) == 2)
    {
        if (move->to_col > move->from_col)
        {
            int rook_row = move->from_row;
            BOARD(rook_row, 7) = BOARD(rook_row, 5);
            BOARD(rook_row, 5) = EMPTY;
        }
        else
        {
            int rook_row = move->from_row;
            BOARD(rook_row, 0) = BOARD(rook_row, 3);
            BOARD(rook_row, 3) = EMPTY;
        }
    }

    /* Restore previous castling rights and en-passant square */
    castling_rights = move->prev_castling_rights;
    en_passant_sq = move->prev_en_passant_sq;

    move_count--;
}

/* Simple evaluation function */
int evaluate_position(void)
{
    int score = 0;

    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            int piece = BOARD(r, c);
            if (piece != EMPTY)
            {
                int piece_value = 0;
                int pst_value = 0;
                int square_index = r * 8 + c;

                switch (get_piece_type(piece))
                {
                case PAWN:
                    piece_value = 100;
                    pst_value = pawn_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                case KNIGHT:
                    piece_value = 320;
                    pst_value = knight_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                case BISHOP:
                    piece_value = 330;
                    pst_value = bishop_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                case ROOK:
                    piece_value = 500;
                    pst_value = rook_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                case QUEEN:
                    piece_value = 900;
                    pst_value = queen_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                case KING:
                    piece_value = 20000;
                    pst_value = king_pst[is_white_piece(piece) ? square_index : 63 - square_index];
                    break;
                }

                if (is_white_piece(piece))
                {
                    score += piece_value + pst_value;
                }
                else
                {
                    score -= (piece_value + pst_value);
                }
            }
        }
    }

    /* Return score from the perspective of the current player.
     * A positive score is always good for the side to move.
     */
    int perspective = (CURRENT_PLAYER == WHITE) ? 1 : -1;
    return score * perspective;
}

/* Create a string representation of the board */
void sprint_board(char *buffer, size_t buffer_size)
{
    char *p = buffer;
    const char *end = buffer + buffer_size;

    p += snprintf(p, end > p ? end - p : 0, "  a b c d e f g h\n");
    for (int i = 0; i < BOARD_SIZE; i++)
    {
        if (p >= end)
            break;
        p += snprintf(p, end > p ? end - p : 0, "%d ", 8 - i);
        for (int j = 0; j < BOARD_SIZE; j++)
        {
            if (p >= end)
                break;
            int piece = BOARD(i, j);
            if (piece == EMPTY)
            {
                p += snprintf(p, end > p ? end - p : 0, ". ");
            }
            else
            {
                char piece_char = ' ';
                switch (get_piece_type(piece))
                {
                case PAWN:
                    piece_char = 'P';
                    break;
                case KNIGHT:
                    piece_char = 'N';
                    break;
                case BISHOP:
                    piece_char = 'B';
                    break;
                case ROOK:
                    piece_char = 'R';
                    break;
                case QUEEN:
                    piece_char = 'Q';
                    break;
                case KING:
                    piece_char = 'K';
                    break;
                }
                p += snprintf(p, end > p ? end - p : 0, "%c ", is_white_piece(piece) ? piece_char : tolower(piece_char));
            }
        }
        if (p >= end)
            break;
        p += snprintf(p, end > p ? end - p : 0, "%d\n", 8 - i);
    }
    if (p < end)
    {
        snprintf(p, end > p ? end - p : 0, "  a b c d e f g h");
    }
}

/* Helper functions for piece operations */
int is_valid_position(int row, int col)
{
    return (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE);
}

int is_empty(int row, int col)
{
    return (BOARD(row, col) == EMPTY);
}

int get_piece_color(int piece)
{
    /* Return the color bits for the piece (WHITE or BLACK). Previously this
     * returned only the BLACK mask which made white pieces appear to have no
     * color (zero). Use the defined WHITE and BLACK masks so callers can OR
     * the result with a piece type when constructing piece values (e.g.
     * promotions).
     */
    return (piece & (WHITE | BLACK));
}

int get_piece_type(int piece)
{
    return (piece & 0x07);
}

int is_white_piece(int piece)
{
    return (piece & WHITE);
}

int is_black_piece(int piece)
{
    return (piece & BLACK);
}

/* Board-aware variant: operate on the given Board struct without touching globals */
int is_square_attacked_board(const Board *b, int row, int col, int by_color)
{
    /* Pawns */
    int dir = (by_color == WHITE) ? -1 : 1;
    int pr = row + dir;
    if (pr >= 0 && pr < BOARD_SIZE && col - 1 >= 0)
    {
        int p = b->squares[pr][col - 1];
        if (p == (by_color == WHITE ? WHITE_PAWN : BLACK_PAWN))
            return 1;
    }
    if (pr >= 0 && pr < BOARD_SIZE && col + 1 < BOARD_SIZE)
    {
        int p = b->squares[pr][col + 1];
        if (p == (by_color == WHITE ? WHITE_PAWN : BLACK_PAWN))
            return 1;
    }

    /* Knights */
    int knight_moves[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};
    for (int i = 0; i < 8; i++)
    {
        int r2 = row + knight_moves[i][0];
        int c2 = col + knight_moves[i][1];
        if (r2 < 0 || r2 >= BOARD_SIZE || c2 < 0 || c2 >= BOARD_SIZE)
            continue;
        int p = b->squares[r2][c2];
        if (p == (by_color == WHITE ? WHITE_KNIGHT : BLACK_KNIGHT))
            return 1;
    }

    /* Rook/Queen orthogonal */
    int rook_dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int d = 0; d < 4; d++)
    {
        for (int i = 1; i < BOARD_SIZE; i++)
        {
            int r2 = row + rook_dirs[d][0] * i;
            int c2 = col + rook_dirs[d][1] * i;
            if (r2 < 0 || r2 >= BOARD_SIZE || c2 < 0 || c2 >= BOARD_SIZE)
                break;
            int p = b->squares[r2][c2];
            if (p == EMPTY)
                continue;
            if ((by_color == WHITE && is_white_piece(p)) || (by_color == BLACK && is_black_piece(p)))
            {
                int t = get_piece_type(p);
                if (t == ROOK || t == QUEEN)
                    return 1;
                break;
            }
            else
                break;
        }
    }

    /* Bishop/Queen diagonal */
    int bishop_dirs[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    for (int d = 0; d < 4; d++)
    {
        for (int i = 1; i < BOARD_SIZE; i++)
        {
            int r2 = row + bishop_dirs[d][0] * i;
            int c2 = col + bishop_dirs[d][1] * i;
            if (r2 < 0 || r2 >= BOARD_SIZE || c2 < 0 || c2 >= BOARD_SIZE)
                break;
            int p = b->squares[r2][c2];
            if (p == EMPTY)
                continue;
            if ((by_color == WHITE && is_white_piece(p)) || (by_color == BLACK && is_black_piece(p)))
            {
                int t = get_piece_type(p);
                if (t == BISHOP || t == QUEEN)
                    return 1;
                break;
            }
            else
                break;
        }
    }

    /* King (adjacent) */
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++)
        {
            if (dr == 0 && dc == 0)
                continue;
            int r2 = row + dr, c2 = col + dc;
            if (r2 < 0 || r2 >= BOARD_SIZE || c2 < 0 || c2 >= BOARD_SIZE)
                continue;
            int p = b->squares[r2][c2];
            if (p == (by_color == WHITE ? WHITE_KING : BLACK_KING))
                return 1;
        }

    return 0;
}

/* Board-aware king finder */
int find_king_position_board(const Board *b, int color, int *row, int *col)
{
    int king_piece = (color == WHITE) ? WHITE_KING : BLACK_KING;
    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            if (b->squares[r][c] == king_piece)
            {
                *row = r;
                *col = c;
                return 1;
            }
        }
    }
    return 0;
}

/* Backwards-compatible wrappers that use the active/global board */
int is_square_attacked(int row, int col, int by_color)
{
    return is_square_attacked_board((Board *)board_ptr, row, col, by_color);
}

int find_king_position(int color, int *row, int *col)
{
    return find_king_position_board((Board *)board_ptr, color, row, col);
}
