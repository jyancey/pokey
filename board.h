#ifndef BOARD_H
#define BOARD_H

#include <stdio.h>

#define BOARD_SIZE 8
#define EMPTY 0
#define WHITE 0x08
#define BLACK 0x10
#define PAWN 1
#define KNIGHT 2
#define BISHOP 3
#define ROOK 4
#define QUEEN 5
#define KING 6

#define WHITE_PAWN (PAWN | WHITE)
#define WHITE_KNIGHT (KNIGHT | WHITE)
#define WHITE_BISHOP (BISHOP | WHITE)
#define WHITE_ROOK (ROOK | WHITE)
#define WHITE_QUEEN (QUEEN | WHITE)
#define WHITE_KING (KING | WHITE)

#define BLACK_PAWN (PAWN | BLACK)
#define BLACK_KNIGHT (KNIGHT | BLACK)
#define BLACK_BISHOP (BISHOP | BLACK)
#define BLACK_ROOK (ROOK | BLACK)
#define BLACK_QUEEN (QUEEN | BLACK)
#define BLACK_KING (KING | BLACK)

/* Castling rights bit masks */
#define CASTLE_WHITE_KING  1 /* white king-side */
#define CASTLE_WHITE_QUEEN 2 /* white queen-side */
#define CASTLE_BLACK_KING  4 /* black king-side */
#define CASTLE_BLACK_QUEEN 8 /* black queen-side */

/* En-passant sentinel */
#define EP_NONE (-1)

/* Board structure to hold the full board state. Step 1 of refactor: add type
 * and small API while keeping existing globals for backward compatibility.
 */
typedef struct Board {
    int squares[BOARD_SIZE][BOARD_SIZE];
    int current_player;
    int castling_rights;
    int en_passant_sq;
    int halfmove_clock;
    int fullmove_number;
} Board;

/* Basic board API (wrappers and utilities). Implementations will be added
 * incrementally; existing globals remain in place for now.
 */
void board_init(Board *b);
int board_from_fen(Board *b, const char *fen);
void board_copy(Board *dst, const Board *src);
/* Copy current global board state into a Board struct */
void board_from_globals(Board *dst);

typedef struct
{
    int from_row, from_col;
    int to_row, to_col;
    int piece;
    int captured_piece;
    int promotion;
    /* Previous state for undo: castling rights and en-passant square */
    int prev_castling_rights;
    int prev_en_passant_sq;
} Move;

/* Board-aware make/unmake: operate on a specific Board instance. These are the
 * canonical APIs we will migrate to. Old make_move/unmake_move wrappers are
 * kept for compatibility and forward to the global implementation.
 */
void board_make_move(Board *b, Move *move);
void board_unmake_move(Board *b, Move *move);

extern int board[BOARD_SIZE][BOARD_SIZE];
extern int current_player;
extern int move_count;

/* Castling rights encoded as bits: 1 = white king-side, 2 = white queen-side,
 * 4 = black king-side, 8 = black queen-side
 */
extern int castling_rights;

/* En-passant target square encoded as row*8 + col, or -1 if none */
extern int en_passant_sq;

/* Indirectable board and player pointers to allow thread-local board copies. */
extern int (*board_ptr)[BOARD_SIZE];
extern int *current_player_ptr;

/* Access macros used throughout the codebase. Use these instead of direct
 * references to the global arrays when reading/writing the active board.
 */
#define BOARD(r, c) (board_ptr[(r)][(c)])
#define CURRENT_PLAYER (*(current_player_ptr))

void init_board(void);
void load_fen(const char *fen);
void print_board(void);
/* Deprecated: legacy global wrappers removed. Use board_make_move/board_unmake_move
 * and board_copy_to_globals() to sync local Boards back to global state when
 * necessary.
 */
/* void make_move(Move *move); */
/* void unmake_move(Move *move); */
/* Copy a Board's state back into the global board arrays and globals. */
void board_copy_to_globals(const Board *b);
void sprint_board(char *buffer, size_t buffer_size);
int evaluate_position(void);
int evaluate_board(const Board *b);
int is_valid_position(int row, int col);
int is_empty(int row, int col);
int get_piece_color(int piece);
int get_piece_type(int piece);
int is_white_piece(int piece);
int is_black_piece(int piece);
void log_message(const char *format, ...);

/* Attack / king helpers */
/* Board-aware helpers */
int is_square_attacked_board(const Board *b, int row, int col, int by_color);
int find_king_position_board(const Board *b, int color, int *row, int *col);

/* Backwards-compatible wrappers that operate on the active/global board */
int is_square_attacked(int row, int col, int by_color);
int find_king_position(int color, int *row, int *col);

/* Thread-local board helpers */
int (*copy_board(void))[BOARD_SIZE];
int *copy_current_player(void);
void set_active_board(int (*bptr)[BOARD_SIZE], int *player_ptr);

#endif
