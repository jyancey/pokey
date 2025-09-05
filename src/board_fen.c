/* @(#)board_fen.c - Brief FEN parsing helper implementations
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board_fen.h"
#include <ctype.h>
#include <stdlib.h>

/* NOTE on row indexing vs FEN ranks:
 * The engine stores the board as `brd->squares[row][col]` with `row` in the
 * range [0, BOARD_SIZE-1]. Row 0 corresponds to the top of the board (the
 * 8th rank in FEN), and row (BOARD_SIZE-1) corresponds to the bottom of the
 * board (the 1st rank in FEN). When parsing FEN ranks (which are given from
 * rank 8 to rank 1, separated by '/'), we fill rows starting at 0 and
 * incrementing downward. This mapping is important when validating square
 * coordinates (for example, en-passant squares) and when writing tests that
 * reference particular squares by (row,col).
 */

/**
 * @brief Parse piece placement field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to populate piece placement
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_piece_placement(const char **ptrp, Board *brd) {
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

/**
 * @brief Parse castling rights field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set castling rights
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_castling_rights(const char **ptrp, Board *brd) {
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

/**
 * @brief Parse en-passant field; advances *ptrp past the field.
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set en-passant square
 * @return 0 on success, non-zero on error
 */
int board_fen_parse_en_passant(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  if (!ptr || !brd) {
    return 1;
  }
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

/**
 * @brief Parse halfmove and fullmove counters (if present).
 *
 * @param ptrp pointer to pointer into FEN string; advanced on success
 * @param brd pointer to Board to set move counters
 * @return 0 on success, non-zero on parse error
 */
int board_fen_parse_move_counters(const char **ptrp, Board *brd) {
  const char *ptr = *ptrp;
  if (!ptr || !brd) {
    return 1;
  }
  /* Halfmove clock (optional) */
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->halfmove_clock = atoi(ptr);
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
  }

  /* Skip space */
  if (*ptr == ' ') {
    ptr++;
  }

  /* Fullmove number (optional) */
  if (*ptr && isdigit((unsigned char)*ptr)) {
    brd->fullmove_number = atoi(ptr);
    while (*ptr && *ptr != ' ') {
      ptr++;
    }
  }
  *ptrp = ptr;
  return 0;
}
