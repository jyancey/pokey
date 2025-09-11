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
  const char *winc_pos = strstr(command, "winc");
  const char *binc_pos = strstr(command, "binc");
  long movestogo = parse_movestogo(command);

  if (wtime_pos || btime_pos) {
    enum { PCT_BASE = 100, SAFETY_PCT = 90 };
    int stm_white = (board_ctx && board_ctx->current_player == WHITE);
    const char *time_pos = stm_white ? wtime_pos : btime_pos;
    const char *inc_pos = stm_white ? winc_pos : binc_pos;
    if (time_pos) {
      long time_val =
          strtol(time_pos + (stm_white ? WTIME_KEYWORD_LEN : BTIME_KEYWORD_LEN),
                 NULL, DECIMAL_BASE);
      long inc_val = 0;
      if (inc_pos) {
        long parsed_inc =
            strtol(inc_pos + (stm_white ? WINC_KEYWORD_LEN : BINC_KEYWORD_LEN),
                   NULL, DECIMAL_BASE);
        if (parsed_inc > 0) {
          inc_val = parsed_inc;
        }
      }
      if (time_val > 0) {
        long budget = (time_val / movestogo) + inc_val;
        budget = (budget * SAFETY_PCT) / PCT_BASE;
        if (budget < 1) {
          budget = 1;
        }
        return budget;
      }
    }
  }
  return -1;
}
