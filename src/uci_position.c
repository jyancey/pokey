/**
 * @file uci_position.c
 * @brief UCI position parsing and application
 *
 * Parse and apply UCI `position` commands. When a FEN string is supplied,
 * populate a Board instance via `board_from_fen`. When a sequence of moves
 * is provided, apply them in order to reach the requested position.
 *
 * @copyright Copyright (C) 2025 John Yancey
 */
#include "uci_position.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "constants.h"
#include "log.h"
#define FEN_PREFIX "fen "
#define MOVES_PREFIX "moves"

/* Parse a UCI 'position' command. If a FEN is present, fill `out_board`
 * and copy any moves string into `moves_out` (moves_out_size must be >0).
 * Returns 0 on success, non-zero on parse failure or if no position found.
 * If the command contains 'startpos', `out_board` will be initialized to
 * the standard starting position and moves_out filled if moves exist.
 */
static int parse_fen_and_moves(const char *fen_start, const char *moves_start,
                               Board *out_board, char *moves_out,
                               size_t moves_out_size) {
  (void)moves_out_size; /* parameter intentionally unused; kept for API */
  /* Compute difference using ptrdiff_t to avoid casting negative values to
   * size_t when the input is malformed. If moves_start precedes fen_start,
   * treat as parse error. */
  ptrdiff_t diff = moves_start - fen_start;
  if (diff <= 0) {
    return -1;
  }
  size_t len = (size_t)diff;
  while (len > 0 && isspace((unsigned char)fen_start[len - 1])) {
    len--;
  }
  if (len >= FEN_BUF_SIZE) {
    return -1;
  }
  char fen_buffer[FEN_BUF_SIZE];
  if (len > 0) {
    memcpy(fen_buffer, fen_start, len);
  }
  fen_buffer[len] = '\0';
  if (board_from_fen(out_board, fen_buffer) != 0) {
    return -1;
  }
  const char *ptr = moves_start + strlen(MOVES_PREFIX);
  while (*ptr && isspace((unsigned char)*ptr)) {
    ptr++;
  }
  if (moves_out && moves_out_size > 0) {
    /* snprintf will NUL-terminate; guard against errors */
    int rc = snprintf(moves_out, moves_out_size, "%s", ptr);
    if (rc < 0) {
      /* On formatting error, return parse failure */
      return -1;
    }
  }
  return 0;
}

static int parse_fen_only(const char *fen_start, Board *out_board,
                          char *moves_out, size_t moves_out_size) {
  (void)moves_out_size; /* parameter intentionally unused; kept for API */
  if (board_from_fen(out_board, fen_start) != 0) {
    return -1;
  }
  if (moves_out && moves_out_size > 0) {
    moves_out[0] = '\0';
  }
  return 0;
}

int uci_parse_position(const char *command, Board *out_board, char *moves_out,
                       size_t moves_out_size) {
  if (!command || !out_board || !moves_out || moves_out_size == 0) {
    return -1;
  }

  const char *moves_start = strstr(command, MOVES_PREFIX);
  const char *startpos_pos = strstr(command, "startpos");
  const char *fen_pos = strstr(command, "fen");

  if (startpos_pos) {
    board_init(out_board);
    if (moves_start) {
      const char *ptr = moves_start + strlen(MOVES_PREFIX);
      while (*ptr && isspace((unsigned char)*ptr)) {
        ptr++;
      }
      if (moves_out && moves_out_size > 0) {
        int rc = snprintf(moves_out, moves_out_size, "%s", ptr);
        if (rc < 0) {
          moves_out[0] = '\0';
        }
      }
    } else {
      moves_out[0] = '\0';
    }
    return 0;
  }

  if (fen_pos) {
    const char *fen_start = fen_pos + strlen(FEN_PREFIX);
    if (moves_start) {
      return parse_fen_and_moves(fen_start, moves_start, out_board, moves_out,
                                 moves_out_size);
    }
    return parse_fen_only(fen_start, out_board, moves_out, moves_out_size);
  }
  return -1;
}

/* Apply moves given as a whitespace-separated string to `engine_board`.
 * Returns 0 on success, non-zero on first error.
 */
int uci_apply_moves(Board *target_board, const char *moves_str) {
  if (!target_board || !moves_str) {
    log_message("uci_apply_moves: null target_board or moves_str");
    return -1;
  }
  if (moves_str[0] == '\0') {
    log_message("uci_apply_moves: empty moves string (nothing to apply)");
    return 0;
  }

  char moves_buffer[MOVES_BUF_SIZE];
  int written_len =
      snprintf(moves_buffer, sizeof(moves_buffer), "%s", moves_str);
  if (written_len < 0) {
    return -1;
  }
  if (written_len >= (int)sizeof(moves_buffer)) {
    /* snprintf indicates truncation; ensure NUL termination */
    moves_buffer[sizeof(moves_buffer) - 1] = '\0';
  }

  char *move_token = strtok(moves_buffer, " \t\n");
  while (move_token != NULL) {
    size_t token_len = strlen(move_token);
    if (token_len < 4) {
      log_message("uci_apply_moves: rejected token '%s' (too short)",
                  move_token);
      return -1;
    }

    /* Accept uppercase file letters from GUIs that may send E2E4 */
    char mtok[64];
    if (token_len >= sizeof(mtok)) {
      log_message("uci_apply_moves: rejected token '%s' (too long)",
                  move_token);
      return -1;
    }
    for (size_t i = 0; i < token_len; i++) {
      mtok[i] = (char)tolower((unsigned char)move_token[i]);
    }
    mtok[token_len] = '\0';

    if (!(mtok[0] >= 'a' && mtok[0] <= 'h' && mtok[2] >= 'a' &&
          mtok[2] <= 'h' && mtok[1] >= '1' && mtok[1] <= '8' &&
          mtok[3] >= '1' && mtok[3] <= '8')) {
      log_message("uci_apply_moves: rejected token '%s' (invalid coordinates)",
                  move_token);
      return -1;
    }

    int from_col = mtok[0] - 'a';
    int from_row = BOARD_SIZE - (mtok[1] - '0');
    int to_col = mtok[2] - 'a';
    int to_row = BOARD_SIZE - (mtok[3] - '0');

    int promotion_piece_type = 0;
    if (token_len == PROMO_TOKEN_LEN) {
      switch (mtok[4]) {
      case 'q':
        promotion_piece_type = QUEEN;
        break;
      case 'r':
        promotion_piece_type = ROOK;
        break;
      case 'b':
        promotion_piece_type = BISHOP;
        break;
      case 'n':
        promotion_piece_type = KNIGHT;
        break;
      default:
        log_message(
            "uci_apply_moves: rejected token '%s' (invalid promotion '%c')",
            move_token, mtok[4]);
        return -1;
      }
    }

    Board cur;
    board_copy(&cur, target_board);
    Move move = {.from_row = from_row,
                 .from_col = from_col,
                 .to_row = to_row,
                 .to_col = to_col,
                 .piece = cur.squares[from_row][from_col],
                 .captured_piece = cur.squares[to_row][to_col],
                 .promotion = promotion_piece_type,
                 .is_en_passant = 0,
                 .prev_castling_rights = cur.castling_rights,
                 .prev_en_passant_sq = cur.en_passant_sq};

    if (move.piece == EMPTY) {
      log_message("uci_apply_moves: rejected token '%s' (no piece on "
                  "from-square %d,%d)",
                  move_token, from_row, from_col);
      return -1;
    }
    if (get_piece_color(move.piece) != target_board->current_player) {
      log_message("uci_apply_moves: rejected token '%s' (piece color mismatch "
                  "on from-square)",
                  move_token);
      return -1;
    }

    board_make_move(target_board, &move);
    move_token = strtok(NULL, " \t\n");
  }

  log_message("uci_apply_moves: applied moves '%s'", moves_str);
  return 0;
}
