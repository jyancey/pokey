/* @(#)uci_time.c - UCI time parsing helpers
 *
 * Small functions to interpret UCI time control fields (wtime/btime/movetime
 * etc.) into milliseconds-per-move estimates used by the search control.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci_time.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Use shared constants */
#include "constants.h"

/**
 * @brief Parse the "movestogo" field from a UCI command string.
 *
 * @param command full UCI command string
 * @return number of moves to go, or DEFAULT_MOVES_TO_GO if not specified
 */
static long parse_movestogo(const char *command) {
  const char *movestogo_pos = strstr(command, "movestogo");
  long movestogo = DEFAULT_MOVES_TO_GO;
  if (movestogo_pos) {
    long moves_to_go_val =
        strtol(movestogo_pos + MOVESTOGO_KEYWORD_LEN, NULL, DECIMAL_BASE);
    if (moves_to_go_val > 0) {
      movestogo = moves_to_go_val;
    }
  }
  return movestogo;
}

/**
 * @brief Parse depth from a full UCI command string.
 *
 * @param command full UCI command string
 * @param default_depth fallback depth to return if absent
 * @return parsed depth or default_depth on failure/absence
 */
int uci_parse_depth(const char *command, int default_depth) {
  if (!command) {
    return default_depth;
  }
  const char *depth_pos = strstr(command, "depth");
  if (!depth_pos) {
    return default_depth;
  }
  long parsed_long = strtol(depth_pos + DEPTH_KEYWORD_LEN, NULL, DECIMAL_BASE);
  if (parsed_long > 0 && parsed_long <= MAX_SEARCH_DEPTH) {
    return (int)parsed_long;
  }
  return default_depth;
}

/**
 * @brief Parse time for move in milliseconds from UCI command using the
 * provided canonical board to determine side-to-move.
 *
 * @param command full UCI 'go' command string
 * @param board_ctx pointer to Board used to determine side-to-move
 * @return milliseconds allocated for the move, or -1 if not specified
 */
long uci_parse_time_for_move_ms(const char *command, const Board *board_ctx) {
  if (!command) {
    return -1;
  }
  const char *movetime_pos = strstr(command, "movetime");
  if (movetime_pos) {
    long movetime_val =
        strtol(movetime_pos + MOVETIME_KEYWORD_LEN, NULL, DECIMAL_BASE);
    if (movetime_val > 0) {
      return movetime_val;
    }
    return -1;
  }

  const char *wtime_pos = strstr(command, "wtime");
  const char *btime_pos = strstr(command, "btime");
  long movestogo = parse_movestogo(command);

  if (wtime_pos || btime_pos) {
    if (board_ctx && board_ctx->current_player == WHITE) {
      if (wtime_pos) {
        long wtime_val =
            strtol(wtime_pos + WTIME_KEYWORD_LEN, NULL, DECIMAL_BASE);
        if (wtime_val > 0) {
          return wtime_val / movestogo;
        }
      }
    } else {
      if (btime_pos) {
        long btime_val =
            strtol(btime_pos + BTIME_KEYWORD_LEN, NULL, DECIMAL_BASE);
        if (btime_val > 0) {
          return btime_val / movestogo;
        }
      }
    }
  }
  return -1;
}
