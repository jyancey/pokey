/* @(#)board_fen.c - Brief FEN parsing helper implementations
 *
 * Serialize a Board into a FEN string (snprintf-like semantics).
 * Return value:
 *   Number of characters that would have been written (excluding the
 *   terminating NUL) if the buffer were sufficiently large.
 * Buffer handling:
 *   If out_buf != NULL and out_bufsz > 0 a NUL-terminated string is written;
 *   if the return value >= out_bufsz the output was truncated but is still
 *   NUL-terminated.
 * Dry-run:
 *   If out_buf == NULL and out_bufsz == 0 no data is written; only the
 *   required length is computed and returned.
 * Truncation detection:
 *   Compare the return value to out_bufsz; truncation occurred when
 *   (out_bufsz > 0 && return_value >= out_bufsz).
 * Example usage:
 *   int need = board_to_fen(b, NULL, 0);            // query required size
 *   char buf[256];
 *   int wrote = board_to_fen(b, buf, sizeof buf);   // write (maybe truncate)
 *   int truncated = (wrote >= (int)sizeof buf);     // non-zero if truncated
 *
 * Copyright(C) 2025 John Yancey
 */
#include "board_fen.h"
#include "constants.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Indirect pointer to vsnprintf to avoid -Wformat-nonliteral when the
 * format string is a runtime value under strict compiler flags. */
static int (*vsnprintf_ptr)(char *, size_t, const char *, va_list) = vsnprintf;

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
    brd->en_passant_sq = (ep_row * BOARD_SIZE) + ep_col;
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

/* Helper: append formatted text into out_buf at *pos, updating pos. Returns 0
 * on success, 1 on error/truncation. */
static int append_snprintf(char *out_buf, size_t out_bufsz, size_t *posp,
                           const char *fmt, ...) {
  if (!out_buf || !posp || out_bufsz == 0) {
    return 1;
  }
  size_t pos = *posp;
  va_list vap;
  va_start(vap, fmt);
  int ret = vsnprintf_ptr(out_buf + pos,
                          (pos < out_bufsz) ? out_bufsz - pos : 0, fmt, vap);
  va_end(vap);
  if (ret < 0) {
    return 1;
  }
  size_t nwritten = (size_t)ret;
  /* Detect truncation: if nwritten >= available space */
  if (nwritten >= (out_bufsz > pos ? out_bufsz - pos : 0)) {
    if (out_bufsz > 0) {
      out_buf[out_bufsz - 1] = '\0';
    }
    return 1;
  }
  *posp = pos + nwritten;
  return 0;
}

/* Maximum small buffer for castling string */

static int append_piece_placement_row(char *out_buf, size_t out_bufsz,
                                      size_t *posp, const Board *brd, int row) {
  if (!out_buf || !posp || !brd) {
    return 1;
  }
  size_t pos = *posp;
  int empty_count = 0;
  for (int col = 0; col < BOARD_SIZE; ++col) {
    int piece = brd->squares[row][col];
    if (piece == EMPTY) {
      empty_count++;
      continue;
    }
    if (empty_count > 0) {
      if (append_snprintf(out_buf, out_bufsz, &pos, "%d", empty_count) != 0) {
        return 1;
      }
      empty_count = 0;
    }
    char pch = '?';
    int ptype = piece & PIECE_TYPE_MASK;
    int color = piece & (WHITE | BLACK);
    switch (ptype) {
    case PAWN:
      pch = 'p';
      break;
    case KNIGHT:
      pch = 'n';
      break;
    case BISHOP:
      pch = 'b';
      break;
    case ROOK:
      pch = 'r';
      break;
    case QUEEN:
      pch = 'q';
      break;
    case KING:
      pch = 'k';
      break;
    default:
      pch = '?';
      break;
    }
    if (color == WHITE) {
      pch = (char)toupper((unsigned char)pch);
    }
    if (append_snprintf(out_buf, out_bufsz, &pos, "%c", pch) != 0) {
      return 1;
    }
  }
  if (empty_count > 0) {
    if (append_snprintf(out_buf, out_bufsz, &pos, "%d", empty_count) != 0) {
      return 1;
    }
  }
  if (row != BOARD_SIZE - 1) {
    if (append_snprintf(out_buf, out_bufsz, &pos, "/") != 0) {
      return 1;
    }
  }
  *posp = pos;
  return 0;
}

int board_to_fen(const Board *brd, char *out_buf, size_t out_bufsz) {
  if (!brd || !out_buf || out_bufsz == 0) {
    return 1;
  }
  size_t pos = 0;
  /* Piece placement: ranks 8..1 map to rows 0..7 */
  /* Extract into helper to keep cognitive complexity low */
  for (int row = 0; row < BOARD_SIZE; ++row) {
    if (append_piece_placement_row(out_buf, out_bufsz, &pos, brd, row) != 0) {
      return 1;
    }
  }

  /* Active color */
  const char *active = (brd->current_player == WHITE) ? " w" : " b";
  if (append_snprintf(out_buf, out_bufsz, &pos, "%s", active) != 0) {
    return 1;
  }

  /* Castling rights */
  char cast_buf[CASTLING_RIGHTS_BUF_SIZE];
  size_t cast_pos = 0;
  /* Defensive bounds checking: although maximum is 4 chars + '\0', guard */
  if (brd->castling_rights & CASTLE_WHITE_KING) {
    if (cast_pos + 1 >= CASTLING_RIGHTS_BUF_SIZE) {
      return 1; /* overflow guard */
    }
    cast_buf[cast_pos++] = 'K';
  }
  if (brd->castling_rights & CASTLE_WHITE_QUEEN) {
    if (cast_pos + 1 >= CASTLING_RIGHTS_BUF_SIZE) {
      return 1;
    }
    cast_buf[cast_pos++] = 'Q';
  }
  if (brd->castling_rights & CASTLE_BLACK_KING) {
    if (cast_pos + 1 >= CASTLING_RIGHTS_BUF_SIZE) {
      return 1;
    }
    cast_buf[cast_pos++] = 'k';
  }
  if (brd->castling_rights & CASTLE_BLACK_QUEEN) {
    if (cast_pos + 1 >= CASTLING_RIGHTS_BUF_SIZE) {
      return 1;
    }
    cast_buf[cast_pos++] = 'q';
  }
  if (cast_pos == 0) {
    if (cast_pos + 1 >= CASTLING_RIGHTS_BUF_SIZE) {
      return 1;
    }
    cast_buf[cast_pos++] = '-';
  }
  if (cast_pos >= CASTLING_RIGHTS_BUF_SIZE) {
    return 1; /* final terminator guard */
  }
  cast_buf[cast_pos] = '\0';
  if (append_snprintf(out_buf, out_bufsz, &pos, " %s", cast_buf) != 0) {
    return 1;
  }

  /* En-passant */
  if (brd->en_passant_sq == EP_NONE) {
    if (append_snprintf(out_buf, out_bufsz, &pos, " -") != 0) {
      return 1;
    }
  } else {
    int ep_row = brd->en_passant_sq / BOARD_SIZE;
    int ep_col = brd->en_passant_sq % BOARD_SIZE;
    char ep_sq[3];
    ep_sq[0] = (char)('a' + ep_col);
    ep_sq[1] = (char)('0' + (BOARD_SIZE - ep_row));
    ep_sq[2] = '\0';
    if (append_snprintf(out_buf, out_bufsz, &pos, " %s", ep_sq) != 0) {
      return 1;
    }
  }

  /* Halfmove and fullmove counters */
  if (append_snprintf(out_buf, out_bufsz, &pos, " %d %d", brd->halfmove_clock,
                      brd->fullmove_number) != 0) {
    return 1;
  }

  /* Ensure nul termination (append_snprintf already ensured no truncation) */
  if (pos >= out_bufsz) {
    if (out_bufsz > 0) {
      out_buf[out_bufsz - 1] = '\0';
    }
    return 1;
  }
  out_buf[pos] = '\0';
  return 0;
}
