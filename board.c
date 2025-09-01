/* @(#)board.c - Implementation of chess board functionalities
 *
 * This file implements the Board abstraction used throughout the engine.
 * It contains routines for FEN parsing and serialization, board copy and
 * mutation (make/unmake), evaluation helpers, attack detection and the
 * canonical `engine_board` instance used during the staged migration away
 * from legacy global arrays.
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
// Legacy globals removed; use `engine_board` instead.
/* New: central engine Board instance to migrate callers away from legacy
 * globals. This will be populated from globals during the staged migration and
 * then used directly by higher-level code before removing legacy globals.
 */
Board engine_board;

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
  if (!brd) {
    return;
  }
  /* Standard starting FEN */
  const char *start_fen =
      "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  board_from_fen(brd, start_fen);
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

/* Helper: parse piece placement field of FEN. Advances *ptrp to the next
 * character after the piece-placement field. Returns 0 on success, 1 on
 * parse error. This isolates the large placement loop from the main
 * board_from_fen function to reduce cognitive complexity. */
static int parse_piece_placement(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  int row = 0;
  int col = 0;

  while (*ptr && row < BOARD_SIZE && *ptr != ' ') {
    char chc = *ptr++;
    if (chc == '/') {
      if (col != BOARD_SIZE) {
        return 1;
      }
      row++;
      col = 0;
      continue;
    }
    if (chc >= '1' && chc <= '8') {
      int skip = chc - '0';
      col += skip;
      if (col > BOARD_SIZE) {
        return 1;
      }
      continue;
    }
    int piece = EMPTY;
    switch (chc) {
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
    default:
      return 1;
    }
    if (col >= BOARD_SIZE) {
      return 1;
    }
    brd->squares[row][col] = piece;
    col++;
  }

  if (!(row == (BOARD_SIZE - 1) && col == BOARD_SIZE)) {
    if (row == BOARD_SIZE - 2 && col == BOARD_SIZE) {
      /* implicit empty final rank - acceptable */
    } else {
      return 1;
    }
  }

  *ptrp = ptr;
  return 0;
}

/* Helper: parse castling rights field of FEN. Advances *ptrp past the
 * castling field. Returns 0 on success, 1 on parse error. */
static int parse_castling_rights(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  brd->castling_rights = 0;
  if (*ptr == '-') {
    ptr++;
    *ptrp = ptr;
    return 0;
  }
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
      return 1;
    }
    ptr++;
  }
  *ptrp = ptr;
  return 0;
}

/* Helper: parse en-passant square from FEN. Advances *ptrp past the token.
 * Returns 0 on success, 1 on parse error. */
static int parse_en_passant(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  if (*ptr == '-') {
    brd->en_passant_sq = EP_NONE;
    ptr++;
    *ptrp = ptr;
    return 0;
  }
  if (isalpha((unsigned char)*ptr) && isdigit((unsigned char)*(ptr + 1))) {
    char file = *ptr++;
    char rankch = *ptr++;
    int file_idx = tolower((unsigned char)file) - 'a';
    int rank = rankch - '0';
    if (file_idx < 0 || file_idx >= BOARD_SIZE || rank < 1 ||
        rank > BOARD_SIZE) {
      return 1;
    }
    int ep_row = BOARD_SIZE - rank;
    int ep_col = file_idx;
    brd->en_passant_sq = ep_row * BOARD_SIZE + ep_col;
    *ptrp = ptr;
    return 0;
  }
  return 1;
}

/* Helper: parse active color ('w' or 'b'). Advances *ptrp past the
 * character. Returns 0 on success, 1 on parse error. */
static int parse_active_color(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  if (*ptr == 'w' || *ptr == 'b') {
    brd->current_player = (*ptr == 'w') ? WHITE : BLACK;
    *ptrp = ptr + 1;
    return 0;
  }
  return 1;
}

/* Helper: parse halfmove and fullmove counters. Advances *ptrp past any
 * numeric tokens. This function is permissive and treats missing counters
 * as defaults already set by caller. */
static void parse_move_counters(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  /* Skip space if present */
  if (*ptr == ' ') {
    ptr++;
  }
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->halfmove_clock = atoi(ptr);
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
  }
  if (*ptr == ' ') {
    ptr++;
  }
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->fullmove_number = atoi(ptr);
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
  }
  *ptrp = ptr;
}

/* Parse a FEN string into the provided Board instance.
 * Returns 0 on success, non-zero on parse error.
 */
int board_from_fen(Board *brd, const char *fen) {
  if (!brd || !fen) {
    return 1;
  }

  /* Initialize board to empty/defaults */
  for (int row_i = 0; row_i < BOARD_SIZE; row_i++) {
    for (int col_i = 0; col_i < BOARD_SIZE; col_i++) {
      brd->squares[row_i][col_i] = EMPTY;
    }
  }
  brd->current_player = WHITE;
  brd->castling_rights = 0;
  brd->en_passant_sq = EP_NONE;
  brd->halfmove_clock = 0;
  brd->fullmove_number = 1;

  const char *ptr = fen;

  /* Parse piece placement using extracted helper to reduce complexity */
  if (parse_piece_placement(&ptr, brd) != 0) {
    return 1;
  }

  /* Skip spaces */
  while (*ptr && isspace((unsigned char)*ptr)) {
    ptr++;
  }
  if (!*ptr) {
    return 0; /* no more fields, accept defaults */
  }

  /* Active color */
  if (*ptr == 'w' || *ptr == 'b') {
    brd->current_player = (*ptr == 'w') ? WHITE : BLACK;
    ptr++;
  } else {
    /* parse error: expected active color */
    return 1;
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* Parse castling rights via helper */
  if (parse_castling_rights(&ptr, brd) != 0) {
    return 1;
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* token peek (no logging) */

  /* En-passant target */
  if (*ptr == '-') {
    brd->en_passant_sq = EP_NONE;
    ptr++;
  } else if (isalpha((unsigned char)*ptr) &&
             isdigit((unsigned char)*(ptr + 1))) {
    char file = *ptr++;
    char rankch = *ptr++;
    int file_idx = tolower((unsigned char)file) - 'a';
    int rank = rankch - '0';
    if (file_idx < 0 || file_idx >= BOARD_SIZE || rank < 1 ||
        rank > BOARD_SIZE) {
      return 1;
    }
    int ep_row = BOARD_SIZE - rank;
    int ep_col = file_idx;
    brd->en_passant_sq = ep_row * BOARD_SIZE + ep_col;
  } else {
    /* parse error: invalid en-passant token */
    return 1;
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* Halfmove clock */
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->halfmove_clock = atoi(ptr);
    /* advance to next space */
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* Fullmove number */
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->fullmove_number = atoi(ptr);
  }

  /* parsed en_passant_sq set in brd->en_passant_sq */

  return 0;
}

/* Legacy compatibility wrapper removed. Use `board_copy(dst, &engine_board)`
 * where a snapshot of the current engine position is required.
 */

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
  /* Delegate to focused helpers to keep this function small. */
  if (get_piece_type(move_ptr->piece) == KING) {
    /* clear both rights for the mover */
    if (board_ptr->current_player == WHITE) {
      board_ptr->castling_rights &= ~(CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN);
    } else {
      board_ptr->castling_rights &= ~(CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN);
    }
  }

  /* Rook moved from an initial corner -> clear corresponding right */
  if (get_piece_type(move_ptr->piece) == ROOK) {
    /* white initial rank */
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

  /* Rook captured on a corner square -> clear the relevant right */
  if (move_ptr->captured_piece != EMPTY &&
      get_piece_type(move_ptr->captured_piece) == ROOK) {
    int captured_row = move_ptr->to_row;
    int captured_col = move_ptr->to_col;
    if (captured_row == (BOARD_SIZE - 1) && captured_col == 0) {
      board_ptr->castling_rights &= ~CASTLE_WHITE_QUEEN;
    }
    if (captured_row == (BOARD_SIZE - 1) && captured_col == (BOARD_SIZE - 1)) {
      board_ptr->castling_rights &= ~CASTLE_WHITE_KING;
    }
    if (captured_row == 0 && captured_col == 0) {
      board_ptr->castling_rights &= ~CASTLE_BLACK_QUEEN;
    }
    if (captured_row == 0 && captured_col == (BOARD_SIZE - 1)) {
      board_ptr->castling_rights &= ~CASTLE_BLACK_KING;
    }
  }
}

/* Compute the signed material+PST value contributed by a single piece
 * (positive for white pieces, negative for black). Keeps evaluation logic
 * extracted from the big switch in evaluate_board. */
static int score_of_piece(const Board *brd, int piece, int square_index) {
  if (piece == EMPTY) {
    return 0;
  }
  int piece_value = 0;
  int pst_value = 0;
  switch (get_piece_type(piece)) {
  case PAWN:
    piece_value = PAWN_VALUE;
    pst_value = pawn_pst[is_white_piece(piece) ? square_index
                                              : SQUARE_LAST_INDEX - square_index];
    break;
  case KNIGHT:
    piece_value = KNIGHT_VALUE;
    pst_value = knight_pst[is_white_piece(piece) ? square_index
                                                : SQUARE_LAST_INDEX - square_index];
    break;
  case BISHOP:
    piece_value = BISHOP_VALUE;
    pst_value = bishop_pst[is_white_piece(piece) ? square_index
                                                : SQUARE_LAST_INDEX - square_index];
    break;
  case ROOK:
    piece_value = ROOK_VALUE;
    pst_value = rook_pst[is_white_piece(piece) ? square_index
                                              : SQUARE_LAST_INDEX - square_index];
    break;
  case QUEEN:
    piece_value = QUEEN_VALUE;
    pst_value = queen_pst[is_white_piece(piece) ? square_index
                                                : SQUARE_LAST_INDEX - square_index];
    break;
  case KING:
    piece_value = KING_VALUE;
    pst_value = king_pst[is_white_piece(piece) ? square_index
                                              : SQUARE_LAST_INDEX - square_index];
    break;
  default:
    return 0;
  }
  int signed_val = piece_value + pst_value;
  return is_white_piece(piece) ? signed_val : -signed_val;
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

/* Internal helper: apply a move on a Board struct directly (no globals).
 * This mirrors the previous implementation but uses small helpers for the
 * sub-operations. It sets move->prev_* fields for undo and updates board
 * state (castling rights, en-passant square, current_player).
 */
static void do_make_move_on(Board *board_ptr, Move *move) {
  if (!board_ptr || !move) {
    return;
  }

  /* Save previous state for undo */
  move->prev_castling_rights = board_ptr->castling_rights;
  move->prev_en_passant_sq = board_ptr->en_passant_sq;

  int fr = move->from_row;
  int fc = move->from_col;
  int tr = move->to_row;
  int tc = move->to_col;

  /* Default captured piece is whatever sits on destination */
  move->captured_piece = board_ptr->squares[tr][tc];

  /* Handle en-passant capture: pawn moves diagonally into empty square */
  if (get_piece_type(move->piece) == PAWN && fc != tc && move->captured_piece == EMPTY) {
    /* captured pawn is on the from_row at the to_col */
    move->captured_piece = board_ptr->squares[fr][tc];
    board_ptr->squares[fr][tc] = EMPTY;
  }

  /* Move the piece off the from square */
  board_ptr->squares[fr][fc] = EMPTY;

  /* Handle promotion: if promotion field set, use it, preserving color */
  int placed_piece = move->piece;
  if (get_piece_type(move->piece) == PAWN && move->promotion != 0 && (tr == 0 || tr == BOARD_SIZE - 1)) {
    /* Preserve color bits from the original pawn */
    int color = is_white_piece(move->piece) ? WHITE : BLACK;
    placed_piece = (move->promotion & 0x07) | color;
  }

  board_ptr->squares[tr][tc] = placed_piece;

  /* If king moved two squares, perform castling rook move */
  if (get_piece_type(move->piece) == KING && abs(tc - fc) == 2) {
    handle_castling_move_on(board_ptr, move);
  }

  /* Update castling rights based on the move */
  handle_castling_rights_update_on(board_ptr, move);

  /* Update en-passant square: set if pawn moved two squares */
  board_ptr->en_passant_sq = EP_NONE;
  if (get_piece_type(move->piece) == PAWN && abs(tr - fr) == 2) {
    int ep_row = (fr + tr) / 2;
    int ep_col = fc;
    board_ptr->en_passant_sq = ep_row * BOARD_SIZE + ep_col;
  }

  /* Toggle player to move */
  board_ptr->current_player = (board_ptr->current_player == WHITE) ? BLACK : WHITE;
}

/* Legacy `board_copy_to_globals` removed. Use `board_copy(&engine_board, brd)`
 * to make the canonical engine board reflect a Board instance. If other code
 * required the old global arrays, migrate those call sites to use
 * `engine_board` instead.
 */

/* Legacy global unmake implementation removed - use the compatibility wrapper
 * above. */

/* Simple evaluation function */
int evaluate_position(void) {
  /* Wrapper: evaluate the global board via evaluate_board */
  Board tmp_board;
  board_copy(&tmp_board, &engine_board);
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
      int square_index = (row * BOARD_SIZE) + col;
      score += score_of_piece(brd, piece, square_index);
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
      sprint_write_cell(&ptr, end, engine_board.squares[i][j]);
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

/* Compatibility shim: load a FEN into the canonical engine_board. Tests and
 * older callers use load_fen; prefer using board_from_fen on explicit Board
 * instances in new code. */
void load_fen(const char *fen) {
  if (!fen) {
    return;
  }
  board_from_fen(&engine_board, fen);
}

/* Helper functions for piece operations */
int is_valid_position(int row, int col) {
  return (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE);
}

int is_empty(int row, int col) {
  return (engine_board.squares[row][col] == EMPTY);
}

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
  board_copy(&tmp_board, &engine_board);
  return is_square_attacked_board(&tmp_board, row, col, by_color);
}

int find_king_position(
    int color, int *row,
    int *col) /* NOLINT(bugprone-easily-swappable-parameters) */
{
  Board tmp_board;
  board_copy(&tmp_board, &engine_board);
  return find_king_position_board(&tmp_board, color, row, col);
}
