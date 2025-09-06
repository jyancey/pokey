/* @(#)board.c - Implementation of chess board functionalities
 *
 * This file implements the Board abstraction used throughout the engine.
 * It contains routines for FEN parsing and serialization, board copy and
 * mutation (make/unmake), evaluation helpers, attack detection and the
 * canonical `engine_board` instance used during the staged migration away
 * from legacy global arrays.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board.h"
#include "board_eval.h"
#include "board_fen.h"
#include "board_move.h"
#include "log.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Local constants */
/* PIECE_TYPE_MASK is defined in the public header */

/* Local helpers declarations for extracted attack helpers */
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

/** Helper functions for piece operations */
int is_valid_position(int row, int col) {
  return (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE);
}
int is_empty(const Board *brd, int row, int col) {
  if (!brd) {
    return 0;
  }
  return (brd->squares[row][col] == EMPTY);
}
int get_piece_color(int piece) { return (piece & (WHITE | BLACK)); }

int get_piece_type(int piece) { return (piece & PIECE_TYPE_MASK); }

int is_white_piece(int piece) { return (piece & WHITE); }

int is_black_piece(int piece) { return (piece & BLACK); }

/**
 * @brief The central Board instance representing the current game state.
 */
Board engine_board;

/**
 * @brief Initialize a Board struct to the standard chess starting position.
 *
 * This function sets up the board to the initial position used in chess.
 *
 * @param brd Pointer to the Board struct to initialize.
 */
void board_init(Board *brd) {
  if (!brd) {
    return;
  }
  /* Standard starting FEN */
  const char *start_fen =
      "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  board_from_fen(brd, start_fen);
}

/**
 * @brief Copy one Board struct to another.
 *
 * This function performs a deep copy of the source Board struct into the
 * destination Board struct.
 *
 * @param dst Pointer to the destination Board struct.
 * @param src Pointer to the source Board struct.
 */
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

/**
 * @brief Parse a FEN string into the provided Board instance.
 *
 * This function takes a FEN string and updates the Board instance to
 * reflect the position described by the FEN.
 *
 * @param brd Pointer to the Board struct to update.
 * @param fen The FEN string to parse.
 * @return 0 on success, non-zero on parse error.
 */
int board_from_fen(Board *brd, const char *fen) {
  if (!brd || !fen) {
    return 1;
  }

  /** Initialize board to empty/defaults */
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
  /* Skip any leading whitespace so FENs with surrounding spaces are accepted */
  while (*ptr && isspace((unsigned char)*ptr)) {
    ptr++;
  }

  /* Parse piece placement using extracted helper to reduce complexity */
  if (board_fen_parse_piece_placement(&ptr, brd) != 0) {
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
    return 1;
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* Parse castling rights via helper */
  if (board_fen_parse_castling_rights(&ptr, brd) != 0) {
    return 1;
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* En-passant target + move counters: delegate to board_fen helpers */
  if (board_fen_parse_en_passant(&ptr, brd) != 0) {
    return 1;
  }
  /* Skip spaces then parse move counters */
  while (*ptr && isspace((unsigned char)*ptr)) {
    ptr++;
  }
  if (board_fen_parse_move_counters(&ptr, brd) != 0) {
    return 1;
  }
  return 0;
}

/**
 * @brief Apply a move to a Board instance (instance-local, thread-safe).
 *
 * This function updates the Board instance to reflect the specified move.
 *
 * @param brd Pointer to the Board struct to update.
 * @param move Pointer to the Move struct to apply.
 */
void board_make_move(Board *brd, Move *move) {

  if (!brd || !move) {
    return;
  }
  do_make_move_on(brd, move);
}

/**
 * @brief Revert a move on a Board instance (instance-local, thread-safe).
 *
 * This function updates the Board instance to reflect the specified move.
 *
 * @param brd Pointer to the Board struct to update.
 * @param move Pointer to the Move struct to apply.
 */
void board_unmake_move(Board *brd, Move *move) {
  if (!brd || !move) {
    return;
  }
  do_unmake_move_on(brd, move);
}

/**
 * @brief Evaluate the current position on the board.
 *
 * This function serves as a wrapper to evaluate the global board
 * using the evaluate_board function.
 *
 * @return The evaluation score of the position.
 */
int evaluate_position(void) {
  /* Wrapper: evaluate the global board via evaluate_board */
  Board tmp_board;
  board_copy(&tmp_board, &engine_board);
  return evaluate_board(&tmp_board);
}

/**
 * @brief Evaluate the board position.
 *
 * This function computes a score for the given board position.
 *
 * @param brd Pointer to the Board struct to evaluate.
 * @return The evaluation score of the position.
 */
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

/**
 * @brief Convert a piece value
 *
 * This function converts a piece value to its display character
 * (upper-case for white, lower-case for black).
 *
 * @param piece The piece value to convert.
 * @return The display character for the piece, or 0 for EMPTY.
 */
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

/**
 * @brief Write a single cell (either ". " or "X ") to the output buffer.
 *
 * This function appends the appropriate representation of a chess piece
 * to the output buffer, taking care to format it correctly.
 *
 * @param ptr Pointer to the current position in the output buffer.
 * @param end Pointer to the end of the output buffer.
 * @param piece The piece value to write.
 * @return The number of characters written (or that would have been written).
 */
static int sprint_write_cell(char **ptr, const char *end, int piece) {
  if (!ptr || !*ptr || !end) {
    return 0;
  }
  if (*ptr >= end) {
    return 0;
  }
  /* Compute remaining space with a signed difference first to avoid
   * casting negative values to large size_t when end < *ptr. */
  ptrdiff_t left_diff = end - *ptr;
  if (left_diff <= 0) {
    return 0;
  }
  size_t left = (size_t)left_diff;
  if (piece == EMPTY) {
    int written = snprintf(*ptr, left, ". ");
    if (written < 0) {
      return 0;
    }
    if ((size_t)written >= left) {
      /* snprintf would have truncated; clamp advance to leave room for NUL */
      written = (int)(left - 1);
    }
    *ptr += written;
    return written;
  }
  int disp = piece_to_display_char(piece);
  int written = snprintf(*ptr, left, "%c ", (char)disp);
  if (written < 0) {
    return 0;
  }
  if ((size_t)written >= left) {
    written = (int)(left - 1);
  }
  *ptr += written;
  return written;
}

/**
 * @brief Create a string representation of the board.
 *
 * This function generates a visual representation of the current board
 * state, including piece positions and coordinates.
 *
 * @param buffer The output buffer to write the board representation.
 * @param buffer_size The size of the output buffer.
 */
void sprint_board(const Board *brd, char *buffer, size_t buffer_size) {
  if (!brd || !buffer || buffer_size == 0) {
    return;
  }
  char *ptr = buffer;
  const char *end = buffer + buffer_size;
  if (ptr >= end) {
    return;
  }
  /* Compute remaining space safely via signed difference */
  ptrdiff_t left_diff = end - ptr;
  if (left_diff <= 0) {
    return;
  }
  size_t left = (size_t)left_diff;
  int written = snprintf(ptr, left, "  a b c d e f g h\n");
  if (written < 0) {
    return;
  }
  if ((size_t)written >= left) {
    written = (int)(left - 1);
  }
  ptr += written;
  for (int i = 0; i < BOARD_SIZE; i++) {
    if (ptr >= end) {
      break;
    }
    left_diff = end - ptr;
    if (left_diff <= 0) {
      break;
    }
    left = (size_t)left_diff;
    written = snprintf(ptr, left, "%d ", BOARD_SIZE - i);
    if (written < 0) {
      break;
    }
    if ((size_t)written >= left) {
      written = (int)(left - 1);
    }
    ptr += written;
    for (int j = 0; j < BOARD_SIZE; j++) {
      if (ptr >= end) {
        break;
      }
      sprint_write_cell(&ptr, end, brd->squares[i][j]);
    }
    if (ptr >= end) {
      break;
    }
    left_diff = end - ptr;
    if (left_diff <= 0) {
      break;
    }
    left = (size_t)left_diff;
    written = snprintf(ptr, left, "%d\n", BOARD_SIZE - i);
    if (written < 0) {
      break;
    }
    if ((size_t)written >= left) {
      written = (int)(left - 1);
    }
    ptr += written;
  }
  if (ptr < end) {
    left_diff = end - ptr;
    if (left_diff > 0) {
      left = (size_t)left_diff;
      int wrt = snprintf(ptr, left, "  a b c d e f g h");
      (void)wrt;
    }
  }
}

/**
 * @brief Print the current state of the board.
 *
 * @param brd Pointer to the board to print.
 */
void print_board(const Board *brd) {
  char buf[BOARD_PRINT_BUF_SIZE];
  sprint_board(brd, buf, sizeof(buf));
  log_message("\n%s\n\n", buf);
}

/**
 * @brief Load a FEN string into the board.
 *
 * @param fen The FEN string to load.
 */
void load_fen(const char *fen) {
  if (!fen) {
    return;
  }
  board_from_fen(&engine_board, fen);
}

/**
 * @brief Check if a square is attacked by any piece of the given color.
 *
 * This function checks if the specified square is under attack by any piece
 * of the specified color.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking pieces.
 * @return 1 if the square is attacked, 0 otherwise.
 */
int is_square_attacked_board(const Board *brd, int row, int col,
                             int attacker_color) {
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

/**
 * @brief Check if a pawn of the given color attacks the specified square.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking pawn.
 * @return 1 if the pawn attacks the square, 0 otherwise.
 */
static int pawn_attacks_at(const Board *brd, int row, int col,
                           int attacker_color) {
  /* For attack testing we compute where a pawn would be located to attack
   * the target square. White pawns attack from the rank below (higher row
   * index), black pawns attack from the rank above (lower row index). */
  int dir = (attacker_color == WHITE) ? 1 : -1;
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

/**
 * @brief Check if a knight of the given color attacks the specified square.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking knight.
 * @return 1 if the knight attacks the square, 0 otherwise.
 */
static int knight_attacks_at(const Board *brd, int row, int col,
                             int attacker_color) {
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

/**
 * @brief Check if a rook or queen of the given color attacks the specified
 * square.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking piece.
 * @return 1 if the piece attacks the square, 0 otherwise.
 */
static int rook_queen_attacks_at(const Board *brd, int row, int col,
                                 int attacker_color) {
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

/**
 * @brief Check if a bishop or queen of the given color attacks the specified
 * square.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking piece.
 * @return 1 if the piece attacks the square, 0 otherwise.
 */
static int bishop_queen_attacks_at(const Board *brd, int row, int col,
                                   int attacker_color) {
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

/**
 * @brief Check if a king of the given color attacks the specified square.
 *
 * @param brd Pointer to the board.
 * @param row The row of the square to check.
 * @param col The column of the square to check.
 * @param attacker_color The color of the attacking king.
 * @return 1 if the king attacks the square, 0 otherwise.
 */
static int king_attacks_at(const Board *brd, int row, int col,
                           int attacker_color) {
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

/**
 * @brief Find the position of the king of the given color on the board.
 *
 * @param brd Pointer to the board.
 * @param color The color of the king to find.
 * @param out_row Pointer to the variable to store the row of the king.
 * @param out_col Pointer to the variable to store the column of the king.
 * @return 1 if the king is found, 0 otherwise.
 */
int find_king_position_board(const Board *brd, int color, int *out_row,
                             int *out_col) {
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
