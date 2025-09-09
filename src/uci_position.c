/* @(#)uci_position.c - UCI position parsing and application
 *
 * Parse and apply UCI `position` commands. When a FEN string is supplied,
 * populate a Board instance via `board_from_fen`. When a sequence of moves
 * is provided, apply them in order to reach the requested position.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci_position.h"
#include "constants.h"
#include "log.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define FEN_PREFIX "fen "
#define MOVES_PREFIX "moves"
/* Named constants to avoid magic numbers and improve readability */
#define STARTPOS_TOKEN "startpos"
#define TOKEN_DELIMS " \t\n"
#define UCI_TOKEN_BUF_SIZE 64
#define MIN_MOVE_LEN 4
#define FILE_A 'a'
#define FILE_H 'h'
#define RANK_1 '1'
#define RANK_8 '8'
#define DIGIT_ZERO '0'

/**
 * @brief Parse a UCI 'position' command.
 *
 * If a FEN is present, fill `out_board` and copy any moves string into
 * `moves_out` (moves_out_size must be >0). If the command contains 'startpos',
 * `out_board` will be initialized to the standard starting position and
 * `moves_out` filled if moves exist.

 * @param command full UCI 'position' command string
 * @param out_board pointer to Board to populate (must be non-null)
 * @param moves_out buffer to receive whitespace-separated moves (must be
 * non-null)
 * @param moves_out_size size of moves_out buffer (must be >0)
 * @return 0 on success, -1 on parse error.
 */
static int parse_fen_and_moves(const char *fen_start, const char *moves_start,
                               Board *out_board, char *moves_out,
                               size_t moves_out_size) {
  (void)moves_out_size;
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
  const char *moves_ptr = ptr; /* rename for readability */
  while (*moves_ptr && isspace((unsigned char)*moves_ptr)) {
    moves_ptr++;
  }
  if (moves_out && moves_out_size > 0) {
    /* snprintf will NUL-terminate; guard against errors */
    int snprintf_result = snprintf(moves_out, moves_out_size, "%s", moves_ptr);
    if (snprintf_result < 0) {
      /* On formatting error, return parse failure */
      return -1;
    }
  }
  return 0;
}

/**
 * @brief Parse a UCI 'position' command with only a FEN (no moves).
 *
 * @param fen_start pointer to start of FEN substring (must be non-null)
 * @param out_board pointer to Board to populate (must be non-null)
 * @param moves_out buffer to receive whitespace-separated moves (must be
 * non-null)
 * @return 1 on success, 0 on parse error.
 */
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

/**
 * @brief Parse a UCI 'position' command and populate a Board.
 *
 * Extracts an optional moves list into the provided buffer.
 *
 * @param command full UCI 'position' command string
 * @param out_board pointer to Board to populate (must be non-null)
 * @param moves_out buffer to receive whitespace-separated moves (must be
 * non-null)
 * @return 1 on success, 0 on parse error.
 */
int uci_parse_position(const char *command, Board *out_board, char *moves_out,
                       size_t moves_out_size) {
  if (!command || !out_board || !moves_out || moves_out_size == 0) {
    return -1;
  }

  const char *moves_start = strstr(command, MOVES_PREFIX);
  const char *startpos_pos = strstr(command, STARTPOS_TOKEN);
  const char *fen_pos = strstr(command, "fen");

  if (startpos_pos) {
    board_init(out_board);
    if (moves_start) {
      const char *moves_ptr = moves_start + strlen(MOVES_PREFIX);
      while (*moves_ptr && isspace((unsigned char)*moves_ptr)) {
        moves_ptr++;
      }
      if (moves_out && moves_out_size > 0) {
        int snprintf_result =
            snprintf(moves_out, moves_out_size, "%s", moves_ptr);
        if (snprintf_result < 0) {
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

/**
 * @brief Apply a whitespace-separated moves string to a board.
 *
 * @param target_board Board to apply moves to (must be non-null)
 * @param moves_str whitespace-separated moves string (must be non-null)
 * @param Returns 0 if no moves to apply, -1 on error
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
    moves_buffer[sizeof(moves_buffer) - 1] = '\0';
  }

  char *move_token = strtok(moves_buffer, TOKEN_DELIMS);
  while (move_token != NULL) {
    size_t token_len = strlen(move_token);
    if (token_len < MIN_MOVE_LEN) {
      log_message("uci_apply_moves: rejected token '%s' (too short)",
                  move_token);
      return -1;
    }

    /* Accept uppercase file letters from GUIs that may send E2E4 */
    char mtok[UCI_TOKEN_BUF_SIZE];
    if (token_len >= sizeof(mtok)) {
      log_message("uci_apply_moves: rejected token '%s' (too long)",
                  move_token);
      return -1;
    }
    for (size_t i = 0; i < token_len; i++) {
      mtok[i] = (char)tolower((unsigned char)move_token[i]);
    }
    mtok[token_len] = '\0';

    if (!(mtok[0] >= FILE_A && mtok[0] <= FILE_H && mtok[2] >= FILE_A &&
          mtok[2] <= FILE_H && mtok[1] >= RANK_1 && mtok[1] <= RANK_8 &&
          mtok[3] >= RANK_1 && mtok[3] <= RANK_8)) {
      log_message("uci_apply_moves: rejected token '%s' (invalid coordinates)",
                  move_token);
      return -1;
    }

    int from_col = mtok[0] - FILE_A;
    int from_row = BOARD_SIZE - (mtok[1] - DIGIT_ZERO);
    int to_col = mtok[2] - FILE_A;
    int to_row = BOARD_SIZE - (mtok[3] - DIGIT_ZERO);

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
    move_token = strtok(NULL, TOKEN_DELIMS);
  }

  log_message("uci_apply_moves: applied moves '%s'", moves_str);
  return 0;
}
