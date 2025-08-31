/* @(#)board.c - Implementation of chess board functionalities
 *
 * This file implements the Board abstraction used throughout the engine.
 * It contains routines for FEN parsing and serialization, board copy and
 * mutation (make/unmake), evaluation helpers, attack detection and a set
 * of compatibility wrappers that expose legacy global board state for the
 * rest of the codebase.
 *
 * Copyright (C) 2025 John
 */
#include "board.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Local helper constants */
#define SPRINT_BUF_SIZE 1024
/* Piece-square table size (BOARD_SIZE * BOARD_SIZE) to avoid magic literals */
#define PST_SIZE (BOARD_SIZE * BOARD_SIZE)
/* Named offset used when moving the rook during queen-side castling */
#define QUEEN_SIDE_ROOK_OFFSET 5

/* Legacy global state (kept for compatibility with existing callers).
 * Prefer using Board instances via the APIs above; these globals mirror the
 * active board used by older code paths and the UCI interface.
 */
int board[BOARD_SIZE][BOARD_SIZE];
int current_player = WHITE;
int move_count = 0;
int castling_rights = 0;
int en_passant_sq = EP_NONE;

/* Piece-Square Tables (from white's perspective) */
static const int pawn_pst[PST_SIZE] = {
    0,  0,  0,  0,   0,   0,  0,  0,  50, 50, 50,  50, 50, 50,  50, 50,
    10, 10, 20, 30,  30,  20, 10, 10, 5,  5,  10,  25, 25, 10,  5,  5,
    0,  0,  0,  20,  20,  0,  0,  0,  5,  -5, -10, 0,  0,  -10, -5, 5,
    5,  10, 10, -20, -20, 10, 10, 5,  0,  0,  0,   0,  0,  0,   0,  0};

static const int knight_pst[PST_SIZE] = {
    -50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,   0,   0,
    0,   -20, -40, -30, 0,   10,  15,  15,  10,  0,   -30, -30, 5,
    15,  20,  20,  15,  5,   -30, -30, 0,   15,  20,  20,  15,  0,
    -30, -30, 5,   10,  15,  15,  10,  5,   -30, -40, -20, 0,   5,
    5,   0,   -20, -40, -50, -40, -30, -30, -30, -30, -40, -50};

static const int bishop_pst[PST_SIZE] = {
    -20, -10, -10, -10, -10, -10, -10, -20, -10, 0,   0,   0,   0,
    0,   0,   -10, -10, 0,   5,   10,  10,  5,   0,   -10, -10, 5,
    5,   10,  10,  5,   5,   -10, -10, 0,   10,  10,  10,  10,  0,
    -10, -10, 10,  10,  10,  10,  10,  10,  -10, -10, 5,   0,   0,
    0,   0,   5,   -10, -20, -10, -10, -10, -10, -10, -10, -20};

static const int rook_pst[PST_SIZE] = {0};

static const int queen_pst[PST_SIZE] = {0};

static const int king_pst[PST_SIZE] = {0};

/* Initialize a Board struct to the standard chess starting position */
void board_init(Board *brd) {
  if (!brd)
    return;
  /* Standard starting FEN */
  const char *start_fen =
      "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  board_from_fen(brd, start_fen);
}

int board_from_fen(Board *brd, const char *fen) {
  if (!brd || !fen) {
    return -1;
  }

  /* Clear board */
  for (int row_i = 0; row_i < BOARD_SIZE; row_i++) {
    for (int col_i = 0; col_i < BOARD_SIZE; col_i++) {
      brd->squares[row_i][col_i] = EMPTY;
    }
  }

  int row = 0;
  int col = 0;
  const char *ptr = fen;

  /* Pieces */
  while (*ptr && *ptr != ' ') {
    if (*ptr == '/') {
      row++;
      col = 0;
    } else if (isdigit((unsigned char)*ptr)) {
      col += (*ptr - '0');
    } else if (isalpha((unsigned char)*ptr)) {
      if (row < BOARD_SIZE && col < BOARD_SIZE) {
        int piece = EMPTY;
        switch (*ptr) {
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
        default:
          piece = EMPTY;
          break;
        }
        brd->squares[row][col] = piece;
        col++;
      }
    }
    ptr++;
  }

  /* Advance to active color */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  if (*ptr == 'w') {
    brd->current_player = WHITE;
  } else if (*ptr == 'b') {
    brd->current_player = BLACK;
  }

  /* Advance past active color */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  /* Castling */
  brd->castling_rights = 0;
  if (*ptr != '-') {
    while (*ptr && *ptr != ' ') {
      switch (*ptr) {
      case 'K':
        brd->castling_rights |= CASTLE_WHITE_KING;
        break;
      case 'Q':
        brd->castling_rights |= CASTLE_WHITE_QUEEN;
        break;
      case 'k':
        brd->castling_rights |= CASTLE_BLACK_KING;
        break;
      case 'q':
        brd->castling_rights |= CASTLE_BLACK_QUEEN;
        break;
      default:
        break;
      }
      ptr++;
    }
  } else {
    ptr++;
  }

  /* Advance past castling field */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  /* En-passant */
  brd->en_passant_sq = EP_NONE;
  if (*ptr != '-') {
    if (isalpha((unsigned char)*ptr) && isdigit((unsigned char)*(ptr + 1))) {
      char file = *ptr;
      char rank = *(ptr + 1);
      if (file >= 'a' && file <= 'h' && rank >= '1' && rank <= '8') {
        int col_idx = file - 'a';
        int row_idx = BOARD_SIZE - (rank - '0');
        brd->en_passant_sq = row_idx * BOARD_SIZE + col_idx;
      }
      ptr += 2;
    }
  } else {
    ptr++;
  }

  /* Advance to fullmove number (skip spaces) */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  if (*ptr) {
    int fullmove_number = atoi(ptr);
    brd->fullmove_number = (fullmove_number > 0) ? fullmove_number : 1;
    brd->halfmove_clock = 0; /* not parsed here */
  } else {
    brd->fullmove_number = 1;
    brd->halfmove_clock = 0;
  }

  return 0;
}

/* Copy one Board struct to another */
void board_copy(Board *dst, const Board *src) {
  if (!dst || !src) {
    return;
  }
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      dst->squares[row][col] = src->squares[row][col];
    }
  }

  dst->current_player = src->current_player;
  dst->castling_rights = src->castling_rights;
  dst->en_passant_sq = src->en_passant_sq;
  dst->halfmove_clock = src->halfmove_clock;
  dst->fullmove_number = src->fullmove_number;
}

/* Copy current global state into dst Board */
void board_from_globals(Board *dst) {
  if (!dst) {
    return;
  }
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      dst->squares[row][col] = board[row][col];
    }
  }

  dst->current_player = current_player;
  dst->castling_rights = castling_rights;
  dst->en_passant_sq = en_passant_sq;
  dst->halfmove_clock = 0;
  dst->fullmove_number = 1;
}

/* Forward declarations for Board-local move helpers so callers above can
 * reference them. */
static void do_make_move_on(Board *board_ptr, Move *move);
static void do_unmake_move_on(Board *board_ptr, Move *move);

/* Apply a move to a Board instance (instance-local, thread-safe) */
void board_make_move(Board *brd, Move *move) {
  /* New implementation forwards to the Board-local helper to avoid
   * temporarily swapping global pointers. This keeps semantics identical
   * but is thread-safe for heap-allocated Boards. */
  if (!brd || !move) {
    return;
  }
  do_make_move_on(brd, move);
}

/* Revert a move on a Board instance (instance-local, thread-safe) */
void board_unmake_move(Board *brd, Move *move) {
  if (!brd || !move) {
    return;
  }
  do_unmake_move_on(brd, move);
}

/* Load a position from a FEN string */
void load_fen(const char *fen) {
  /* Clear board */
  for (int row_i = 0; row_i < BOARD_SIZE; row_i++) {
    for (int col_i = 0; col_i < BOARD_SIZE; col_i++) {
      board[row_i][col_i] = EMPTY;
    }
  }

  int row = 0;
  int col = 0;
  const char *ptr = fen;

  /* 1. Piece placement */
  while (*ptr && *ptr != ' ') {
    if (*ptr == '/') {
      row++;
      col = 0;
    } else if (isdigit((unsigned char)*ptr)) {
      col += (*ptr - '0');
    } else if (isalpha((unsigned char)*ptr)) {
      if (row < BOARD_SIZE && col < BOARD_SIZE) {
        int piece = EMPTY;
        switch (*ptr) {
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
    ptr++;
  }

  /* Skip to active color */
  /* Advance to the active color token (skip spaces) */
  while (*ptr && *ptr == ' ') {
    ptr++;
  }

  /* 2. Active color */
  if (*ptr == 'w') {
    current_player = WHITE;
  } else if (*ptr == 'b') {
    current_player = BLACK;
  }

  /* Advance past active color field */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  /* 3. Castling availability */
  castling_rights = 0;
  if (*ptr == '-') {
    /* no castling rights */
    ptr++;
  } else {
    while (*ptr && *ptr != ' ') {
      switch (*ptr) {
      case 'K':
        castling_rights |= CASTLE_WHITE_KING;
        break; /* white king-side */
      case 'Q':
        castling_rights |= CASTLE_WHITE_QUEEN;
        break; /* white queen-side */
      case 'k':
        castling_rights |= CASTLE_BLACK_KING;
        break; /* black king-side */
      case 'q':
        castling_rights |= CASTLE_BLACK_QUEEN;
        break; /* black queen-side */
      }
      ptr++;
    }
  }

  /* Advance past castling field */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  /* 4. En-passant target square */
  en_passant_sq = EP_NONE;
  if (*ptr != '-') {
    if (isalpha((unsigned char)*ptr) && isdigit((unsigned char)*(ptr + 1))) {
      /* expect file then rank, e.g. 'e3' */
      char file = *ptr;
      char rank = *(ptr + 1);
      if (file >= 'a' && file <= 'h' && rank >= '1' && rank <= '8') {
        int col_idx = file - 'a';
        int row_idx = BOARD_SIZE - (rank - '0');
        en_passant_sq = row_idx * BOARD_SIZE + col_idx;
      }
      /* advance past the two-char square */
      ptr += 2;
    }
  } else {
    ptr++;
  }

  /* Advance to fullmove number (skip spaces) */
  while (*ptr && *ptr != ' ') {
    ptr++;
  }
  while (*ptr == ' ') {
    ptr++;
  }

  /* Parse fullmove number if present to estimate move_count (ply) */
  if (*ptr) {
    int fullmove_number = atoi(ptr);
    if (fullmove_number > 0) {
      move_count = (fullmove_number - 1) * 2 + (current_player == BLACK);
    } else {
      move_count = 0;
    }
  } else {
    move_count = 0;
  }
}

/* Make a move on the board */
/* Forward declaration for helper extracted below */
static void handle_en_passant_capture_on(Board *board_ptr, Move *move_ptr);
/* Forward declaration for castling helper extracted below */
static void handle_castling_move_on(Board *board_ptr, Move *move_ptr);
/* Forward declaration for castling-rights update helper */
static void handle_castling_rights_update_on(Board *board_ptr, Move *move_ptr);

/* Make a move on the board */
static void do_make_move_on(Board *board_ptr, Move *move) {
  if (!board_ptr || !move) {
    return;
  }

  /* Save previous special state into the move so unmake can restore it */
  move->prev_castling_rights = board_ptr->castling_rights;
  move->prev_en_passant_sq = board_ptr->en_passant_sq;

  int piece_to_move = move->piece;
  if (move->promotion != 0) {
    /* Handle promotion */
    piece_to_move = move->promotion | get_piece_color(move->piece);
  }

  /* Handle en-passant capture */
  if (get_piece_type(move->piece) == PAWN &&
      (move->to_row * BOARD_SIZE + move->to_col) == board_ptr->en_passant_sq &&
      move->from_col != move->to_col) {
    /* delegate to helper to keep do_make_move_on concise */
    handle_en_passant_capture_on(board_ptr, move);
  }

  /* Handle castling: move rook if king moves two squares horizontally */
  if (get_piece_type(move->piece) == KING &&
      abs(move->to_col - move->from_col) == 2) {
    /* delegate to helper to keep do_make_move_on concise */
    handle_castling_move_on(board_ptr, move);
  }

  board_ptr->squares[move->to_row][move->to_col] = piece_to_move;
  board_ptr->squares[move->from_row][move->from_col] = EMPTY;

  /* Update castling rights (king/rook moved or rook captured) */
  handle_castling_rights_update_on(board_ptr, move);

  /* Update en-passant target */
  if (get_piece_type(move->piece) == PAWN &&
      abs(move->to_row - move->from_row) == 2) {
    int ep_row = (move->from_row + move->to_row) / 2;
    board_ptr->en_passant_sq = ep_row * BOARD_SIZE + move->to_col;
  } else {
    board_ptr->en_passant_sq = EP_NONE;
  }

  board_ptr->current_player =
      (board_ptr->current_player == WHITE) ? BLACK : WHITE;
}

/* Helper: perform the board mutation for an en-passant capture. Extracted
 * from do_make_move_on to reduce its cognitive complexity and allow focused
 * testing in the future if desired.
 */
static void handle_en_passant_capture_on(Board *board_ptr, Move *move_ptr) {
  if (!board_ptr || !move_ptr) {
    return;
  }
  int cap_row = move_ptr->from_row;
  board_ptr->squares[cap_row][move_ptr->to_col] = EMPTY;
}

/* Helper: perform the rook movement for castling. Extracted from
 * do_make_move_on to reduce cognitive complexity.
 */
static void handle_castling_move_on(Board *board_ptr, Move *move_ptr) {
  if (!board_ptr || !move_ptr) {
    return;
  }
  if (move_ptr->to_col > move_ptr->from_col) {
    int rook_row = move_ptr->from_row;
    board_ptr->squares[rook_row][BOARD_SIZE - 3] =
        board_ptr->squares[rook_row][BOARD_SIZE - 1];
    board_ptr->squares[rook_row][BOARD_SIZE - 1] = EMPTY;
  } else {
    int rook_row = move_ptr->from_row;
    board_ptr->squares[rook_row][BOARD_SIZE - QUEEN_SIDE_ROOK_OFFSET] =
        board_ptr->squares[rook_row][0];
    board_ptr->squares[rook_row][0] = EMPTY;
  }
}

/* Helper: update castling rights when king or rook moves, or when a rook is
 * captured. Extracted to keep do_make_move_on concise and centralize the
 * logic that determines which castling bits to clear.
 */
static void handle_castling_rights_update_on(Board *board_ptr, Move *move_ptr) {
  if (!board_ptr || !move_ptr) {
    return;
  }

  /* King moved: clear both castling rights for the current player */
  if (get_piece_type(move_ptr->piece) == KING) {
    if (board_ptr->current_player == WHITE) {
      board_ptr->castling_rights &= ~(CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN);
    } else {
      board_ptr->castling_rights &= ~(CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN);
    }
  }

  /* Rook moved from an initial corner: clear the corresponding side */
  if (get_piece_type(move_ptr->piece) == ROOK) {
    if (board_ptr->current_player == WHITE) {
      if (move_ptr->from_row == (BOARD_SIZE - 1) && move_ptr->from_col == 0) {
        board_ptr->castling_rights &= ~CASTLE_WHITE_QUEEN;
      }
      if (move_ptr->from_row == (BOARD_SIZE - 1) &&
          move_ptr->from_col == (BOARD_SIZE - 1)) {
        board_ptr->castling_rights &= ~CASTLE_WHITE_KING;
      }
    } else {
      if (move_ptr->from_row == 0 && move_ptr->from_col == 0) {
        board_ptr->castling_rights &= ~CASTLE_BLACK_QUEEN;
      }
      if (move_ptr->from_row == 0 && move_ptr->from_col == (BOARD_SIZE - 1)) {
        board_ptr->castling_rights &= ~CASTLE_BLACK_KING;
      }
    }
  }

  /* If a rook was captured on a corner square, clear the relevant right */
  if (move_ptr->captured_piece != EMPTY &&
      get_piece_type(move_ptr->captured_piece) == ROOK) {
    int cap_r = move_ptr->to_row;
    int cap_c = move_ptr->to_col;
    if (cap_r == (BOARD_SIZE - 1) && cap_c == 0) {
      board_ptr->castling_rights &= ~CASTLE_WHITE_QUEEN;
    }
    if (cap_r == (BOARD_SIZE - 1) && cap_c == (BOARD_SIZE - 1)) {
      board_ptr->castling_rights &= ~CASTLE_WHITE_KING;
    }
    if (cap_r == 0 && cap_c == 0) {
      board_ptr->castling_rights &= ~CASTLE_BLACK_QUEEN;
    }
    if (cap_r == 0 && cap_c == (BOARD_SIZE - 1)) {
      board_ptr->castling_rights &= ~CASTLE_BLACK_KING;
    }
  }
}

/* Internal helper: undo move on a Board struct directly (no globals). */
static void do_unmake_move_on(Board *board_ptr, Move *move) {
  if (!board_ptr || !move) {
    return;
  }

  board_ptr->current_player =
      (board_ptr->current_player == WHITE) ? BLACK : WHITE;

  board_ptr->squares[move->from_row][move->from_col] = move->piece;
  board_ptr->squares[move->to_row][move->to_col] = move->captured_piece;

  if (get_piece_type(move->piece) == PAWN && move->from_col != move->to_col &&
      move->to_row * BOARD_SIZE + move->to_col == move->prev_en_passant_sq) {
    board_ptr->squares[move->to_row][move->to_col] = EMPTY;
    int captured_pawn;
    if (move->captured_piece != EMPTY) {
      captured_pawn = move->captured_piece;
    } else if (board_ptr->current_player == WHITE) {
      captured_pawn = BLACK_PAWN;
    } else {
      captured_pawn = WHITE_PAWN;
    }
    board_ptr->squares[move->from_row][move->to_col] = captured_pawn;
  }

  if (get_piece_type(move->piece) == KING &&
      abs(move->to_col - move->from_col) == 2) {
    if (move->to_col > move->from_col) {
      int rook_row = move->from_row;
      board_ptr->squares[rook_row][BOARD_SIZE - 1] =
          board_ptr->squares[rook_row][BOARD_SIZE - 3];
      board_ptr->squares[rook_row][BOARD_SIZE - 3] = EMPTY;
    } else {
      int rook_row = move->from_row;
      board_ptr->squares[rook_row][0] =
          board_ptr->squares[rook_row][BOARD_SIZE - 4];
      board_ptr->squares[rook_row][BOARD_SIZE - 4] = EMPTY;
    }
  }

  board_ptr->castling_rights = move->prev_castling_rights;
  board_ptr->en_passant_sq = move->prev_en_passant_sq;
}

/* Copy a Board struct back into the global arrays and globals. */
void board_copy_to_globals(const Board *brd) {
  if (!brd) {
    return;
  }
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      board[row][col] = brd->squares[row][col];
    }
  }
  current_player = brd->current_player;
  castling_rights = brd->castling_rights;
  en_passant_sq = brd->en_passant_sq;
}

/* Legacy global unmake implementation removed - use the compatibility wrapper
 * above. */

/* Simple evaluation function */
int evaluate_position(void) {
  /* Wrapper: evaluate the global board via evaluate_board */
  Board tmp_board;
  board_from_globals(&tmp_board);
  return evaluate_board(&tmp_board);
}

/* Board-aware evaluation: compute score from the perspective of
 * b->current_player */
int evaluate_board(const Board *brd) {
  if (!brd) {
    return 0;
  }
  int score = 0;
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      int piece = brd->squares[row][col];
      if (piece == EMPTY) {
        continue;
      }
      int piece_value = 0;
      int pst_value = 0;
      int square_index = (row * BOARD_SIZE) + col;
      switch (get_piece_type(piece)) {
      case PAWN:
        piece_value = PAWN_VALUE;
        pst_value =
            pawn_pst[is_white_piece(piece) ? square_index
                                           : SQUARE_LAST_INDEX - square_index];
        break;
      case KNIGHT:
        piece_value = KNIGHT_VALUE;
        pst_value = knight_pst[is_white_piece(piece)
                                   ? square_index
                                   : SQUARE_LAST_INDEX - square_index];
        break;
      case BISHOP:
        piece_value = BISHOP_VALUE;
        pst_value = bishop_pst[is_white_piece(piece)
                                   ? square_index
                                   : SQUARE_LAST_INDEX - square_index];
        break;
      case ROOK:
        piece_value = ROOK_VALUE;
        pst_value =
            rook_pst[is_white_piece(piece) ? square_index
                                           : SQUARE_LAST_INDEX - square_index];
        break;
      case QUEEN:
        piece_value = QUEEN_VALUE;
        pst_value =
            queen_pst[is_white_piece(piece) ? square_index
                                            : SQUARE_LAST_INDEX - square_index];
        break;
      case KING:
        piece_value = KING_VALUE; /* CHECKMATE_BASE */
        pst_value =
            king_pst[is_white_piece(piece) ? square_index
                                           : SQUARE_LAST_INDEX - square_index];
        break;
      }

      if (is_white_piece(piece)) {
        score += piece_value + pst_value;
      } else {
        score -= (piece_value + pst_value);
      }
    }
  }
  int perspective = (brd->current_player == WHITE) ? 1 : -1;
  return score * perspective;
}

/* Convert a piece value to its display character (upper-case for white,
 * lower-case for black). Returns '\0' for EMPTY so callers can render '.'
 * instead. Keeping this as a small helper makes the formatting logic much
 * cleaner and easier to test in isolation. */
static int piece_to_display_char(int piece) {
  if (piece == EMPTY) {
    return 0;
  }
  int disp_char = '?';
  switch (get_piece_type(piece)) {
  case PAWN:
    disp_char = 'P';
    break;
  case KNIGHT:
    disp_char = 'N';
    break;
  case BISHOP:
    disp_char = 'B';
    break;
  case ROOK:
    disp_char = 'R';
    break;
  case QUEEN:
    disp_char = 'Q';
    break;
  case KING:
    disp_char = 'K';
    break;
  default:
    disp_char = '?';
    break;
  }
  return is_white_piece(piece) ? disp_char : tolower((unsigned char)disp_char);
}

/* Append a single cell (either ". " or "X ") to the output buffer.
 * Returns number of characters written (or that would have been written) so
 * callers can advance the pointer safely. The function clamps writes using
 * the provided buffer end pointer to avoid overflow. */
static int sprint_write_cell(char **ptr, const char *end, int piece) {
  if (*ptr >= end) {
    return 0;
  }
  if (piece == EMPTY) {
    int written = snprintf(*ptr, end > *ptr ? end - *ptr : 0, ". ");
    *ptr += written;
    return written;
  }
  int disp = piece_to_display_char(piece);
  int written = snprintf(*ptr, end > *ptr ? end - *ptr : 0, "%c ", (char)disp);
  *ptr += written;
  return written;
}

/* Create a string representation of the board (simpler, split into
 * small helpers to reduce cognitive complexity). */
void sprint_board(char *buffer, size_t buffer_size) {
  char *ptr = buffer;
  const char *end = buffer + buffer_size;
  ptr += snprintf(ptr, end > ptr ? end - ptr : 0, "  a b c d e f g h\n");
  for (int i = 0; i < BOARD_SIZE; i++) {
    if (ptr >= end) {
      break;
    }
    ptr += snprintf(ptr, end > ptr ? end - ptr : 0, "%d ", BOARD_SIZE - i);
    for (int j = 0; j < BOARD_SIZE; j++) {
      if (ptr >= end) {
        break;
      }
      sprint_write_cell(&ptr, end, board[i][j]);
    }
    if (ptr >= end) {
      break;
    }
    ptr += snprintf(ptr, end > ptr ? end - ptr : 0, "%d\n", BOARD_SIZE - i);
  }
  if (ptr < end) {
    snprintf(ptr, end > ptr ? end - ptr : 0, "  a b c d e f g h");
  }
}

/* Compatibility wrapper: print the global board to stdout. Kept small to
 * avoid changing existing callers (e.g., UCI code). */
void print_board(void) {
  char buf[SPRINT_BUF_SIZE];
  sprint_board(buf, sizeof(buf));
  printf("\n%s\n\n", buf);
}

/* Helper functions for piece operations */
int is_valid_position(int row, int col) {
  return (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE);
}

int is_empty(int row, int col) { return (board[row][col] == EMPTY); }

int get_piece_color(int piece) {
  /* Return the color bits for the piece (WHITE or BLACK). Previously this
   * returned only the BLACK mask which made white pieces appear to have no
   * color (zero). Use the defined WHITE and BLACK masks so callers can OR
   * the result with a piece type when constructing piece values (e.g.
   * promotions).
   */
  return (piece & (WHITE | BLACK));
}

/* Use named mask for piece-type extraction to avoid magic number */
#define PIECE_TYPE_MASK 0x07
int get_piece_type(int piece) { return (piece & PIECE_TYPE_MASK); }

int is_white_piece(int piece) { return (piece & WHITE); }

int is_black_piece(int piece) { return (piece & BLACK); }

/* Board-aware variant: operate on the given Board struct without touching
 * globals */
/* Forward declarations for extracted attack helpers */
static int pawn_attacks_at(const Board *brd, int row, int col,
                           int attacker_color);
static int knight_attacks_at(const Board *brd, int row, int col,
                             int attacker_color);
static int rook_queen_attacks_at(const Board *brd, int row, int col,
                                 int attacker_color);
static int bishop_queen_attacks_at(const Board *brd, int row, int col,
                                   int attacker_color);
static int king_attacks_at(const Board *brd, int row, int col,
                           int attacker_color);

int is_square_attacked_board(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  /* Delegate to smaller helpers for clarity and testability */
  if (pawn_attacks_at(brd, row, col, attacker_color)) {
    return 1;
  }
  if (knight_attacks_at(brd, row, col, attacker_color)) {
    return 1;
  }
  if (rook_queen_attacks_at(brd, row, col, attacker_color)) {
    return 1;
  }
  if (bishop_queen_attacks_at(brd, row, col, attacker_color)) {
    return 1;
  }
  if (king_attacks_at(brd, row, col, attacker_color)) {
    return 1;
  }

  return 0;
}

/* Small helpers extracted from the monolithic attack checker. They mirror
 * the original logic but are easier to unit-test and reduce cognitive
 * complexity on the main function.
 */
static int pawn_attacks_at(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  int dir = (attacker_color == WHITE) ? -1 : 1;
  int pawn_row = row + dir;
  if (pawn_row >= 0 && pawn_row < BOARD_SIZE && col - 1 >= 0) {
    int piece_at = brd->squares[pawn_row][col - 1];
    if (piece_at == (attacker_color == WHITE ? WHITE_PAWN : BLACK_PAWN)) {
      return 1;
    }
  }
  if (pawn_row >= 0 && pawn_row < BOARD_SIZE && col + 1 < BOARD_SIZE) {
    int piece_at = brd->squares[pawn_row][col + 1];
    if (piece_at == (attacker_color == WHITE ? WHITE_PAWN : BLACK_PAWN)) {
      return 1;
    }
  }
  return 0;
}

static int knight_attacks_at(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  int knight_moves[KNIGHT_DIRS][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
                                      {1, -2},  {1, 2},  {2, -1},  {2, 1}};
  for (int k_idx = 0; k_idx < KNIGHT_DIRS; k_idx++) {
    int k_row = row + knight_moves[k_idx][0];
    int k_col = col + knight_moves[k_idx][1];
    if (k_row < 0 || k_row >= BOARD_SIZE || k_col < 0 || k_col >= BOARD_SIZE) {
      continue;
    }
    int piece_at = brd->squares[k_row][k_col];
    if (piece_at == (attacker_color == WHITE ? WHITE_KNIGHT : BLACK_KNIGHT)) {
      return 1;
    }
  }
  return 0;
}

static int rook_queen_attacks_at(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  int rook_dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  for (int dir_idx = 0; dir_idx < 4; dir_idx++) {
    for (int dist = 1; dist < BOARD_SIZE; dist++) {
      int scan_r = row + (rook_dirs[dir_idx][0] * dist);
      int scan_c = col + (rook_dirs[dir_idx][1] * dist);
      if (scan_r < 0 || scan_r >= BOARD_SIZE || scan_c < 0 ||
          scan_c >= BOARD_SIZE) {
        break;
      }
      int piece_at = brd->squares[scan_r][scan_c];
      if (piece_at == EMPTY) {
        continue;
      }
      if ((attacker_color == WHITE && is_white_piece(piece_at)) ||
          (attacker_color == BLACK && is_black_piece(piece_at))) {
        int piece_type = get_piece_type(piece_at);
        if (piece_type == ROOK || piece_type == QUEEN) {
          return 1;
        }
        break;
      }
      break;
    }
  }
  return 0;
}

static int bishop_queen_attacks_at(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  int bishop_dirs[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
  for (int dir_idx = 0; dir_idx < 4; dir_idx++) {
    for (int dist = 1; dist < BOARD_SIZE; dist++) {
      int scan_r = row + (bishop_dirs[dir_idx][0] * dist);
      int scan_c = col + (bishop_dirs[dir_idx][1] * dist);
      if (scan_r < 0 || scan_r >= BOARD_SIZE || scan_c < 0 ||
          scan_c >= BOARD_SIZE) {
        break;
      }
      int piece_at = brd->squares[scan_r][scan_c];
      if (piece_at == EMPTY) {
        continue;
      }
      if ((attacker_color == WHITE && is_white_piece(piece_at)) ||
          (attacker_color == BLACK && is_black_piece(piece_at))) {
        int piece_type = get_piece_type(piece_at);
        if (piece_type == BISHOP || piece_type == QUEEN) {
          return 1;
        }
        break;
      }
      break;
    }
  }
  return 0;
}

static int king_attacks_at(
    const Board *brd, int row, int col,
    int attacker_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  for (int dr = -1; dr <= 1; dr++) {
    for (int dc = -1; dc <= 1; dc++) {
      if (dr == 0 && dc == 0) {
        continue;
      }
      int scan_r = row + dr;
      int scan_c = col + dc;
      if (scan_r < 0 || scan_r >= BOARD_SIZE || scan_c < 0 ||
          scan_c >= BOARD_SIZE) {
        continue;
      }
      int piece_at = brd->squares[scan_r][scan_c];
      if (piece_at == (attacker_color == WHITE ? WHITE_KING : BLACK_KING)) {
        return 1;
      }
    }
  }
  return 0;
}

/* Board-aware king finder */
int find_king_position_board(
    const Board *brd, int color, int *out_row,
    int *out_col) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  int king_piece = (color == WHITE) ? WHITE_KING : BLACK_KING;
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      if (brd->squares[row][col] == king_piece) {
        *out_row = row;
        *out_col = col;
        return 1;
      }
    }
  }
  return 0;
}

/* Backwards-compatible wrappers that use the active/global board */
int is_square_attacked(
    int row, int col,
    int by_color) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  Board tmp_board;
  board_from_globals(&tmp_board);
  return is_square_attacked_board(&tmp_board, row, col, by_color);
}

int find_king_position(
    int color, int *row,
    int *col) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  Board tmp_board;
  board_from_globals(&tmp_board);
  return find_king_position_board(&tmp_board, color, row, col);
}
