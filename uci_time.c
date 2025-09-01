#/* @(#)uci_time.c - UCI time parsing helpers
# *
# * Small functions to interpret UCI time control fields (wtime/btime/movetime
# * etc.) into milliseconds-per-move estimates used by the search control.
# *
# * Copyright (C) 2025 John Yancey
# */
#include "uci_time.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Keyword lengths must match those in uci.c */
#define DEPTH_KEYWORD_LEN 5
#define MOVETIME_KEYWORD_LEN 8
#define WTIME_KEYWORD_LEN 6
#define BTIME_KEYWORD_LEN 6
#define MOVESTOGO_KEYWORD_LEN 10
#define DEFAULT_MOVES_TO_GO 40
#define MAX_SEARCH_DEPTH 64
#define DECIMAL_BASE 10

int uci_parse_depth(const char *command, int default_depth) {
  if (!command) {
    return default_depth;
  }
  const char *depth_pos = strstr(command, "depth");
  if (!depth_pos) {
    return default_depth;
  }
  char *endptr;
  long parsed_long =
      strtol(depth_pos + DEPTH_KEYWORD_LEN, &endptr, DECIMAL_BASE);
  if (parsed_long > 0 && parsed_long <= MAX_SEARCH_DEPTH) {
    return (int)parsed_long;
  }
  return default_depth;
}

static long parse_movestogo(const char *command) {
  const char *movestogo_pos = strstr(command, "movestogo");
  long movestogo = DEFAULT_MOVES_TO_GO;
  if (movestogo_pos) {
    char *endptr;
    long moves_to_go_val =
        strtol(movestogo_pos + MOVESTOGO_KEYWORD_LEN, &endptr, DECIMAL_BASE);
    if (moves_to_go_val > 0) {
      movestogo = moves_to_go_val;
    }
  }
  return movestogo;
}

long uci_parse_time_for_move_ms(const char *command,
                                const Board *engine_board) {
  if (!command) {
    return -1;
  }
  const char *movetime_pos = strstr(command, "movetime");
  if (movetime_pos) {
    char *endptr;
    long movetime_val =
        strtol(movetime_pos + MOVETIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
    if (movetime_val > 0) {
      return movetime_val;
    }
    return -1;
  }

  const char *wtime_pos = strstr(command, "wtime");
  const char *btime_pos = strstr(command, "btime");
  long movestogo = parse_movestogo(command);

  if (wtime_pos || btime_pos) {
    if (engine_board && engine_board->current_player == WHITE) {
      if (wtime_pos) {
        char *endptr;
        long wtime_val =
            strtol(wtime_pos + WTIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
        if (wtime_val > 0) {
          return wtime_val / movestogo;
        }
      }
    } else {
      if (btime_pos) {
        char *endptr;
        long btime_val =
            strtol(btime_pos + BTIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
        if (btime_val > 0) {
          return btime_val / movestogo;
        }
      }
    }
  }
  return -1;
}
