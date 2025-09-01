/* @(#)uci.c - UCI protocol handling and I/O orchestration
 *
 * uci.c implements the Universal Chess Interface (UCI) protocol parsing
 * and command dispatch used to control the engine. The module handles
 * input parsing, option management, and coordinates search execution by
 * spawning a search thread and reporting bestmove/info lines.
 *
 * Copyright (C) 2025 John
 */
#include "uci.h"
#include "board.h"
#include "search.h"
#include <ctype.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

/* Local constants to avoid magic numbers */
#define DEFAULT_HASH 16
#define DEFAULT_THREADS 1
#define UCI_INPUT_MAX 1024
#define FEN_BUF_SIZE 256
#define MOVES_BUF_SIZE 1024
#define UCI_MOVE_MAX 7
#define PROMO_MASK 0x07
#define FEN_PREFIX_LEN 4         /* length of "fen " */
#define MOVES_PREFIX_LEN 5       /* length of "moves" */
#define DEPTH_KEYWORD_LEN 5      /* length of "depth" */
#define NAME_KEYWORD_LEN 5       /* length of "name" */
#define VALUE_KEYWORD_LEN 6      /* length of "value" */
#define MOVETIME_KEYWORD_LEN 8   /* length of "movetime" */
#define WTIME_KEYWORD_LEN 6      /* length of "wtime" */
#define BTIME_KEYWORD_LEN 6      /* length of "btime" */
#define MOVESTOGO_KEYWORD_LEN 10 /* length of "movestogo" */
/* Allow deeper searches by default; ensure DEFAULT_SEARCH_DEPTH <=
 * MAX_SEARCH_DEPTH */
#define MAX_SEARCH_DEPTH 64
/* More command-length constants */
#define CMD_UCI_LEN 3
#define CMD_ISREADY_LEN 7
#define CMD_POSITION_LEN 8
#define CMD_GO_LEN 2
#define CMD_STOP_LEN 4
#define CMD_QUIT_LEN 4
#define CMD_PRINT_LEN 5
#define CMD_DEBUG_LEN 5

#define NAME_BUF_SIZE 64
#define VALUE_BUF_SIZE 64
#define PROMO_TOKEN_LEN 5
#define DEFAULT_SEARCH_DEPTH 20
#define TIME_STR_SIZE 64
#define BOARD_STR_SIZE 1024
#define DECIMAL_BASE 10
#define DEFAULT_MOVES_TO_GO 40

/* Global variable to track search status */
static int search_active = 0;
volatile int stop_search = 0;
static pthread_t search_thread;
static pthread_t watchdog_thread;
static int watchdog_active = 0;
static pthread_mutex_t watchdog_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Engine options (example) */
static int option_hash = DEFAULT_HASH;
static int option_threads = DEFAULT_THREADS;

/* Suppress warnings about unused engine options until they are implemented. */
static void use_engine_options(void) {
  (void)option_hash;
  (void)option_threads;
}

/* Structure to pass parameters into the search thread */
typedef struct {
  int depth;
  Board *board_copy;
} SearchParams;

/* Thread function that runs the search and prints bestmove */
static void *search_thread_func(void *arg) {
  SearchParams params = *(SearchParams *)arg;
  Board *thread_board_ptr = params.board_copy;
  free(arg);

  log_message("Search thread started (depth=%d)", params.depth);

  /* thread_board_ptr is a heap-allocated Board belonging to this thread. Pass
   * it directly. */
  Move best_move = find_best_move(thread_board_ptr, params.depth);

  if (!stop_search) {
    char uci_move[UCI_MOVE_MAX];
    if (best_move.from_row == -1) {
      /* Copy safely into uci_move, ensuring null-termination */
      int tmpn = snprintf(uci_move, sizeof(uci_move), "%s", "none");
      if (tmpn < 0 || tmpn >= (int)sizeof(uci_move)) {
        /* Fallback to an explicit safe value */
        if (sizeof(uci_move) > 0) {
          uci_move[0] = '\0';
        }
      }
    } else {
      char promo_char = '\0';
      if (best_move.promotion != 0) {
        switch (best_move.promotion & PROMO_MASK) {
        case ROOK:
          promo_char = 'r';
          break;
        case BISHOP:
          promo_char = 'b';
          break;
        case KNIGHT:
          promo_char = 'n';
          break;
        case QUEEN:
          promo_char = 'q';
          break;
        default:
          promo_char = '\0';
          break;
        }
      }

      if (promo_char != '\0') {
        int tmpn = snprintf(uci_move, sizeof(uci_move), "%c%c%c%c%c",
                            'a' + best_move.from_col,
                            (char)('0' + (BOARD_SIZE - best_move.from_row)),
                            'a' + best_move.to_col,
                            (char)('0' + (BOARD_SIZE - best_move.to_row)),
                            promo_char);
        if (tmpn < 0 || tmpn >= (int)sizeof(uci_move)) {
          /* Truncate to safe empty string on error */
          if (sizeof(uci_move) > 0) {
            uci_move[0] = '\0';
          }
        }
      } else {
        int tmpn = snprintf(uci_move, sizeof(uci_move), "%c%c%c%c",
                            'a' + best_move.from_col,
                            (char)('0' + (BOARD_SIZE - best_move.from_row)),
                            'a' + best_move.to_col,
                            (char)('0' + (BOARD_SIZE - best_move.to_row)));
        if (tmpn < 0 || tmpn >= (int)sizeof(uci_move)) {
          if (sizeof(uci_move) > 0) {
            uci_move[0] = '\0';
          }
        }
      }
    }

    log_message("Search thread best move: %s", uci_move);
    printf("bestmove %s\n", uci_move);
    fflush(stdout);
  } else {
    log_message("Search thread ended due to stop request");
  }

  /* Free the heap-allocated Board owned by this thread */
  if (thread_board_ptr) {
    free(thread_board_ptr);
  }
  /* If a watchdog thread is active, wait for it to finish to avoid races */
  pthread_mutex_lock(&watchdog_mutex);
  int local_watchdog_active = watchdog_active;
  pthread_mutex_unlock(&watchdog_mutex);
  if (local_watchdog_active) {
    pthread_join(watchdog_thread, NULL);
    pthread_mutex_lock(&watchdog_mutex);
    watchdog_active = 0;
    pthread_mutex_unlock(&watchdog_mutex);
  }

  search_active = 0;
  stop_search = 0;
  return NULL;
}

/* Watchdog thread: sleeps for the provided milliseconds then signals stop */
static void *watchdog_thread_func(void *arg) {
  long millis = *(long *)arg;
  free(arg);

  if (millis <= 0) {
    return NULL;
  }

  /* Sleep in small increments so stop_search can preempt early */
  long slept_ms = 0;
  const long WATCHDOG_STEP_MS = 50L;
  const long MS_PER_SEC = 1000L;
  const long NS_PER_MS = 1000000L;
  while (slept_ms < millis && !stop_search) {
    struct timespec timespec_var;
    timespec_var.tv_sec = WATCHDOG_STEP_MS / MS_PER_SEC;
    timespec_var.tv_nsec = (WATCHDOG_STEP_MS % MS_PER_SEC) * NS_PER_MS;
    nanosleep(&timespec_var, NULL);
    slept_ms += WATCHDOG_STEP_MS;
  }

  if (!stop_search) {
    stop_search = 1;
    log_message("Watchdog: time expired (%ld ms), requesting stop", millis);
    /* If search thread is active, main thread will join it in handle_stop. */
  }

  pthread_mutex_lock(&watchdog_mutex);
  watchdog_active = 0;
  pthread_mutex_unlock(&watchdog_mutex);
  return NULL;
}

void uci_loop(void) {
  char input[UCI_INPUT_MAX];

  while (1) {
    if (!fgets(input, sizeof(input), stdin)) {
      break;
    }

    /* Remove newline */
    input[strcspn(input, "\n")] = 0;

    /* Log the command */
    log_message("Received command: %s", input);

    /* Parse command */
    if (strncmp(input, "uci", CMD_UCI_LEN) == 0) {
      handle_uci();
    } else if (strncmp(input, "isready", CMD_ISREADY_LEN) == 0) {
      handle_is_ready();
    } else if (strncmp(input, "position", CMD_POSITION_LEN) == 0) {
      handle_position(input);
    } else if (strncmp(input, "go", CMD_GO_LEN) == 0) {
      handle_go(input);
    } else if (strncmp(input, "stop", CMD_STOP_LEN) == 0) {
      handle_stop();
    } else if (strncmp(input, "quit", CMD_QUIT_LEN) == 0) {
      handle_quit();
    } else if (strncmp(input, "print", CMD_PRINT_LEN) == 0) {
      print_board();
    }
  }
}

void handle_uci(void) {
  log_message("Handling UCI command");
  printf("id name Pokey Chess Engine\n");
  printf("id author John Yancey\n");
  /* Advertise options so GUIs can set them */
  printf("option name Hash type spin default %d min 1 max 1024\n", option_hash);
  printf("option name Threads type spin default %d min 1 max 32\n",
         option_threads);
  printf("uciok\n");
  /* Suppress unused variable warnings until options are implemented. */
  use_engine_options();
  fflush(stdout);
}

void handle_is_ready(void) {
  log_message("Handling isready command");
  printf("readyok\n");
  fflush(stdout);
}

void handle_position(const char *command) {
  log_message("Handling position command: %s", command);

  /* Temporary Board used to parse FENs and apply moves before copying into
   * the canonical engine_board. Declared here so both startpos and FEN
   * branches can reuse it. */
  Board tmp;

  const char *moves_start = strstr(command, "moves");
  const char *startpos_pos = strstr(command, "startpos");
  const char *fen_pos = strstr(command, "fen");

  /* Parse position command */
  if (startpos_pos) {
    /* Initialize a stack Board for the standard start position and set the
     * engine's canonical Board. This avoids touching legacy globals while
     * preserving the observable behavior for the rest of the engine via
     * `engine_board` during the staged migration. */
    board_init(&tmp);
    board_copy(&engine_board, &tmp);
    log_message("Initialized engine_board with start position");
  } else if (fen_pos) {
    const char *fen_start = fen_pos + FEN_PREFIX_LEN; /* Skip "fen " */
    char fen_buffer[FEN_BUF_SIZE];

    if (moves_start) {
      /* FEN is between "fen " and " moves" */
      size_t len = moves_start - fen_start;
      /* Trim trailing whitespace */
      while (len > 0 && isspace((unsigned char)fen_start[len - 1])) {
        len--;
      }
      if (len < sizeof(fen_buffer)) {
        /* Copy FEN into buffer safely and null-terminate */
        if (len > 0) {
          memcpy(fen_buffer, fen_start, len);
        }
        fen_buffer[len] = '\0'; /* Ensure null termination */
        /* Parse into a Board instance and copy it into the canonical engine
         * board. */
        if (board_from_fen(&tmp, fen_buffer) == 0) {
          board_copy(&engine_board, &tmp);
          log_message("Initialized engine_board with FEN: %s", fen_buffer);
        } else {
          log_message("Failed to parse FEN: %s", fen_buffer);
        }
      } else {
        log_message("FEN string too long to parse.");
      }
    } else {
      /* No "moves" part, the rest of the command is the FEN */
      if (board_from_fen(&tmp, fen_start) == 0) {
        board_copy(&engine_board, &tmp);
        log_message("Initialized engine_board with FEN: %s", fen_start);
      } else {
        log_message("Failed to parse FEN: %s", fen_start);
      }
    }
  }

  /* Parse moves if present */
  if (moves_start) {
    /* Advance pointer past "moves" and any whitespace */
    const char *ptr = moves_start + MOVES_PREFIX_LEN;
    while (*ptr && isspace((unsigned char)*ptr)) {
      ptr++;
    }

    /* Create a mutable copy for strtok */
    char moves_buffer[MOVES_BUF_SIZE];
    /* Copy remaining moves safely into buffer and ensure null termination.
     * Use snprintf return value to detect truncation. */
    int mvn = snprintf(moves_buffer, sizeof(moves_buffer), "%s", ptr);
    if (mvn < 0) {
      moves_buffer[0] = '\0';
    } else if (mvn >= (int)sizeof(moves_buffer)) {
      /* Truncated: ensure last byte is NUL */
      moves_buffer[sizeof(moves_buffer) - 1] = '\0';
    }

    log_message("Parsing moves: %s", moves_buffer);

    char *move_token = strtok(moves_buffer, " \t\n");
    while (move_token != NULL) {
      if (strlen(move_token) < 4) {
        log_message("Skipping invalid move token: %s", move_token);
        move_token = strtok(NULL, " \t\n");
        continue;
      }

      /* Validate move_token characters: file 'a'-'h' and rank '1'-'8' */
      if (!(move_token[0] >= 'a' && move_token[0] <= 'h' &&
            move_token[2] >= 'a' && move_token[2] <= 'h' &&
            move_token[1] >= '1' && move_token[1] <= '8' &&
            move_token[3] >= '1' && move_token[3] <= '8')) {
        log_message("Skipping out-of-range move token: %s", move_token);
        move_token = strtok(NULL, " \t\n");
        continue;
      }

      int from_col = move_token[0] - 'a';
      int from_row = BOARD_SIZE - (move_token[1] - '0');
      int to_col = move_token[2] - 'a';
      int to_row = BOARD_SIZE - (move_token[3] - '0');

      int promotion_piece_type = 0;
      if (strlen(move_token) == PROMO_TOKEN_LEN) {
        switch (tolower((unsigned char)move_token[4])) {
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
          break;
        }
      }

      /* Read current canonical engine Board into a local Board and construct
       * the move from it so we don't rely on legacy globals during migration.
       */
      Board cur;
      board_copy(&cur, &engine_board);

      Move move = {.from_row = from_row,
                   .from_col = from_col,
                   .to_row = to_row,
                   .to_col = to_col,
                   .piece = cur.squares[from_row][from_col],
                   .captured_piece = cur.squares[to_row][to_col],
                   .promotion = promotion_piece_type,
                   .prev_castling_rights = cur.castling_rights,
                   .prev_en_passant_sq = cur.en_passant_sq};

      /* Apply the move to a temporary Board copy and then store the updated
       * state into `engine_board`. Other modules should read from
       * `engine_board` as the canonical engine state during the migration. */
      board_copy(&tmp, &cur);
      board_make_move(&tmp, &move);
      board_copy(&engine_board, &tmp);
      move_token = strtok(NULL, " \t\n");
    }
    log_board_state();
  }
}

void handle_go(const char *command) {
  log_message("Handling go command: %s", command);

  /* Default depth for search */
  int depth = DEFAULT_SEARCH_DEPTH;

  /* Parse depth if specified in command */
  const char *depth_pos = strstr(command, "depth");
  if (depth_pos) {
    /* Extract the number after "depth" */
    char *endptr;
    long parsed_long =
        strtol(depth_pos + DEPTH_KEYWORD_LEN, &endptr, DECIMAL_BASE);
    if (parsed_long > 0 && parsed_long <= MAX_SEARCH_DEPTH) {
      depth = (int)parsed_long;
    }
  }

  /* Parse simple time controls: movetime, wtime, btime, movestogo.
   * Priority: movetime (explicit) > time-per-side (wtime/btime with movestogo)
   */
  long time_for_move_ms = -1;
  const char *movetime_pos = strstr(command, "movetime");
  if (movetime_pos) {
    char *endptr;
    long movetime_val =
        strtol(movetime_pos + MOVETIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
    if (movetime_val > 0) {
      time_for_move_ms = movetime_val;
    }
  } else {
    const char *wtime_pos = strstr(command, "wtime");
    const char *btime_pos = strstr(command, "btime");
    const char *movestogo_pos = strstr(command, "movestogo");
    long movestogo = DEFAULT_MOVES_TO_GO; /* fallback estimate */
    if (movestogo_pos) {
      char *endptr;
      long moves_to_go_val =
          strtol(movestogo_pos + MOVESTOGO_KEYWORD_LEN, &endptr, DECIMAL_BASE);
      if (moves_to_go_val > 0) {
        movestogo = moves_to_go_val;
      }
    }

    /* Determine which time to use based on side to move; consult the
     * engine_board (the canonical Board during migration) rather than
     * legacy globals. */
    if (wtime_pos || btime_pos) {
      if (engine_board.current_player == WHITE) {
        if (wtime_pos) {
          char *endptr;
          long wtime_val =
              strtol(wtime_pos + WTIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
          if (wtime_val > 0) {
            time_for_move_ms = wtime_val / movestogo;
          }
        }
      } else {
        if (btime_pos) {
          char *endptr;
          long btime_val =
              strtol(btime_pos + BTIME_KEYWORD_LEN, &endptr, DECIMAL_BASE);
          if (btime_val > 0) {
            time_for_move_ms = btime_val / movestogo;
          }
        }
      }
    }
  }

  if (search_active) {
    log_message("Search already active, ignoring 'go' request");
    return;
  }

  /* Launch search in a background thread */
  search_active = 1;
  stop_search = 0;

  log_message("Starting search (background) with depth %d", depth);

  /* Allocate a heap Board copy and populate it from globals; the thread will
   * own it */
  Board *thread_board = malloc(sizeof(Board));
  if (!thread_board) {
    log_message("Failed to allocate Board for search thread");
    search_active = 0;
    return;
  }
  /* Populate the thread-local Board from engine_board (migration target)
   * instead of legacy globals. */
  board_copy(thread_board, &engine_board);

  SearchParams *params = malloc(sizeof(SearchParams));
  if (!params) {
    free(thread_board);
    search_active = 0;
    return;
  }
  params->depth = depth;
  params->board_copy = thread_board;
  if (pthread_create(&search_thread, NULL, search_thread_func, params) != 0) {
    log_message("Failed to create search thread");
    search_active = 0;
    free(params);
    free(thread_board);
  }

  /* Start watchdog if time_for_move_ms set */
  if (time_for_move_ms > 0) {
    pthread_mutex_lock(&watchdog_mutex);
    if (!watchdog_active) {
      long *arg = malloc(sizeof(long));
      if (arg) {
        *arg = time_for_move_ms;
        watchdog_active = 1;
        if (pthread_create(&watchdog_thread, NULL, watchdog_thread_func, arg) !=
            0) {
          log_message("Failed to create watchdog thread");
          watchdog_active = 0;
          free(arg);
        }
      }
    }
    pthread_mutex_unlock(&watchdog_mutex);
  }
}

void handle_stop(void) {
  log_message("Handling stop command");

  if (search_active) {
    stop_search = 1;
    /* Wait for thread to finish */
    pthread_join(search_thread, NULL);
    log_message("Search stopped and thread joined");
    printf("info string Search stopped by user\n");
    fflush(stdout);
  } else {
    log_message("No active search to stop");
  }
}

void handle_quit(void) {
  log_message("Handling quit command");
  if (search_active) {
    stop_search = 1;
    pthread_join(search_thread, NULL);
  }
  exit(0);
}

void handle_setoption(const char *command) {
  log_message("handle_setoption: %s", command);
  /* Parse commands like: setoption name Hash value 32 */
  const char *name_pos = strstr(command, "name");
  const char *value_pos = strstr(command, "value");
  if (!name_pos) {
    return;
  }

  char name_buf[NAME_BUF_SIZE] = {0};
  char value_buf[VALUE_BUF_SIZE] = {0};
  if (value_pos) {
    size_t name_len = (size_t)(value_pos - (name_pos + NAME_KEYWORD_LEN));
    if (name_len >= sizeof(name_buf)) {
      name_len = sizeof(name_buf) - 1;
    }
    /* Copy option name safely */
    if (name_len > 0) {
      size_t copy_len = (name_len < (sizeof(name_buf) - 1))
                            ? name_len
                            : (sizeof(name_buf) - 1);
      memcpy(name_buf, name_pos + NAME_KEYWORD_LEN, copy_len);
      name_buf[copy_len] = '\0';
    } else {
      name_buf[0] = '\0';
    }

    /* skip value keyword and whitespace */
    const char *val_ptr = value_pos + VALUE_KEYWORD_LEN;
    while (*val_ptr && isspace((unsigned char)*val_ptr)) {
      val_ptr++;
    }
    /* Copy value safely */
    snprintf(value_buf, sizeof(value_buf), "%s", val_ptr);
  } else {
    /* No value part: copy name safely */
    snprintf(name_buf, sizeof(name_buf), "%s", name_pos + NAME_KEYWORD_LEN);
  }

  /* Trim trailing spaces */
  for (int i = (int)strlen(name_buf) - 1;
       i >= 0 && isspace((unsigned char)name_buf[i]); i--) {
    name_buf[i] = '\0';
  }
  for (int i = (int)strlen(value_buf) - 1;
       i >= 0 && isspace((unsigned char)value_buf[i]); i--) {
    value_buf[i] = '\0';
  }

  if (strcasecmp(name_buf, "Hash") == 0) {
    int val_int = atoi(value_buf);
    if (val_int > 0) {
      option_hash = val_int;
    }
    log_message("Set option Hash=%d", option_hash);
  } else if (strcasecmp(name_buf, "Threads") == 0) {
    int val_int = atoi(value_buf);
    if (val_int > 0) {
      option_threads = val_int;
    }
    log_message("Set option Threads=%d", option_threads);
  } else {
    log_message("Unknown option: %s", name_buf);
  }
}

void handle_ucinewgame(void) {
  log_message("handle_ucinewgame called");
  /* Reset internal caches, TT, history if implemented. */
}

/* Logging functions */
void log_message(const char *format, ...) {
  static FILE *log_file = NULL;

  /* Open log file if not already open */
  pthread_mutex_lock(&log_mutex);
  if (log_file == NULL) {
    log_file = fopen("pokey_engine.log", "w");
    if (log_file == NULL) {
      /* If we can't open log file, just print to stderr */
      fputs("Warning: Could not open log file\n", stderr);
      fflush(stderr);
    }
  }

  /* Get current time */
  time_t now = time(NULL);
  struct tm *local_time = localtime(&now);

  /* Print timestamp */
  if (log_file) {
    char timestr[TIME_STR_SIZE];
    int timestr_len = snprintf(
        timestr, sizeof(timestr), "[%04d-%02d-%02d %02d:%02d:%02d] ",
        local_time->tm_year + 1900, local_time->tm_mon + 1, local_time->tm_mday,
        local_time->tm_hour, local_time->tm_min, local_time->tm_sec);
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, log_file);
    }
  } else {
    char timestr[TIME_STR_SIZE];
    int timestr_len = snprintf(
        timestr, sizeof(timestr), "[%04d-%02d-%02d %02d:%02d:%02d] ",
        local_time->tm_year + 1900, local_time->tm_mon + 1, local_time->tm_mday,
        local_time->tm_hour, local_time->tm_min, local_time->tm_sec);
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, stderr);
    }
  }

  /* Print formatted message */
  va_list args;
  va_start(args, format);

  if (log_file) {
    vfprintf(log_file, format, args);
    fputc('\n', log_file);
    fflush(log_file);
  } else {
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    fflush(stderr);
  }

  va_end(args);
  pthread_mutex_unlock(&log_mutex);
}

void log_board_state(void) {
  char board_str[BOARD_STR_SIZE];
  sprint_board(board_str, sizeof(board_str));
  log_message("Board state:\n%s", board_str);
}

void log_move(Move move) {
  log_message("Move: from (%d,%d) to (%d,%d)", move.from_row, move.from_col,
              move.to_row, move.to_col);
}
