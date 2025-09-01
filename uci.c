/* @(#)uci.c - UCI protocol handling and I/O orchestration
 *
 * uci.c implements the Universal Chess Interface (UCI) protocol parsing
 * and command dispatch used to control the engine. The module handles
 * input parsing, option management, and coordinates search execution by
 * spawning a search thread and reporting bestmove/info lines.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci.h"
#include "board.h"
#include "search.h"
#include "uci_move.h"
#include "uci_position.h"
#include "uci_time.h"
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
/* Ponderhit command length */
#define CMD_PONDERHIT_LEN 9

#define NAME_BUF_SIZE 64
#define VALUE_BUF_SIZE 64
#define PROMO_TOKEN_LEN 5
#define DEFAULT_SEARCH_DEPTH 20
#define TIME_STR_SIZE 64
#define BOARD_STR_SIZE 1024
#define DECIMAL_BASE 10
#define DEFAULT_MOVES_TO_GO 40
/* UCI option constants */
#define MULTIPV_MAX 32
#define UCI_ELO_MIN 100
#define UCI_ELO_MAX 3000
#define DEFAULT_UCI_ELO 2000

/* Global variable to track search status */
static int search_active = 0;
volatile int stop_search = 0;
static pthread_t search_thread;
static pthread_t watchdog_thread;
static int watchdog_active = 0;
static pthread_mutex_t watchdog_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Engine options */
static int option_hash = DEFAULT_HASH;
static int option_threads = DEFAULT_THREADS;
/* Additional UCI options (advertised but initially no-op) */
static int option_ponder = 0;                /* check */
static int option_ownbook = 0;               /* check */
static int option_multipv = 1;               /* spin */
static int option_ucishowcurrline = 0;       /* check */
static int option_ucishowrefutations = 0;    /* check */
static int option_uci_limit_strength = 0;    /* check */
static int option_uci_elo = DEFAULT_UCI_ELO; /* spin */
static int option_uci_analyse_mode = 0;      /* check */

/* (Constants defined above in the UCI option constants section.) */
/* Suppress warnings about unused engine options until they are implemented. */
static void use_engine_options(void) {
  (void)option_hash;
  (void)option_threads;
  (void)option_ponder;
  (void)option_ownbook;
  (void)option_multipv;
  (void)option_ucishowcurrline;
  (void)option_ucishowrefutations;
  (void)option_uci_limit_strength;
  (void)option_uci_elo;
  (void)option_uci_analyse_mode;
}

/* Ponder control flag set by handle_ponderhit() when the GUI signals the
 * engine that the move the engine was pondering was played. Volatile so it
 * can be observed across threads. */
volatile int ponder_hit = 0;

/* Parse a boolean-like option value. Empty value or "true" -> 1, else 0. */
static int parse_bool_option(const char *value) {
  if (!value) {
    return 0;
  }
  if (value[0] == '\0') {
    return 1;
  }
  return (strcasecmp(value, "true") == 0) ? 1 : 0;
}

/* Structure to pass parameters into the search thread */
typedef struct {
  int depth;
  Board *board_copy;
  /* Owned buffer for searchmoves string (if any). Search thread owns the
   * SearchParams allocation and will free it after use, so storing the
   * string here is safe. */
  char searchmoves_buf[MOVES_BUF_SIZE];
  SearchOptions opts;
} SearchParams;

/* Thread function that runs the search and prints bestmove */
static void *search_thread_func(void *arg) {
  /* Keep params on the heap until the thread finishes so searchmoves_buf
   * remains valid for the duration of the search. */
  SearchParams *params = (SearchParams *)arg;
  if (!params) {
    return NULL;
  }
  Board *thread_board_ptr = params->board_copy;

  log_message("Search thread started (depth=%d)", params->depth);

  /* If this search was started in ponder mode, wait here until either the
   * GUI signals 'ponderhit' (the user played the move the engine was
   * pondering) or a stop request is received. On ponderhit we continue the
   * full search; on stop we abort. */
  if (params->opts.ponder) {
    log_message("Search thread entering ponder mode");
    ponder_hit = 0;
    const long PONDER_SLEEP_MS = 50L;
    const long NS_PER_MS = 1000000L;
    while (!ponder_hit && !stop_search) {
      struct timespec timespec_var2;
      timespec_var2.tv_sec = 0;
      timespec_var2.tv_nsec = PONDER_SLEEP_MS * NS_PER_MS;
      nanosleep(&timespec_var2, NULL);
    }
    if (stop_search) {
      log_message("Search thread exiting ponder due to stop request");
      if (thread_board_ptr) {
        free(thread_board_ptr);
      }
      free(params);
      search_active = 0;
      stop_search = 0;
      return NULL;
    }
    log_message("Ponderhit received; continuing search as normal");
    params->opts.ponder = 0;
  }

  log_message("Search thread invoking find_best_move (depth=%d)", params->depth);
  Move best_move = find_best_move(thread_board_ptr, params->depth, &params->opts);
  log_message("find_best_move returned in search thread");

  if (!stop_search) {
    char uci_move[UCI_MOVE_MAX];
    format_uci_move(&best_move, uci_move, sizeof(uci_move));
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

  /* Free the SearchParams heap allocation (owned by this thread) */
  free(params);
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
    } else if (strncmp(input, "ponderhit", CMD_PONDERHIT_LEN) == 0) {
      /* GUI indicates the user played the move we were pondering */
      handle_ponderhit();
    } else if (strncmp(input, "quit", CMD_QUIT_LEN) == 0) {
      handle_quit();
    } else if (strncmp(input, "print", CMD_PRINT_LEN) == 0) {
      print_board();
    }
  }
}

void handle_ponderhit(void) {
  log_message("Received ponderhit");
  ponder_hit = 1;
}

int uci_is_search_active(void) { return search_active; }

void handle_uci(void) {
  log_message("Handling UCI command");
  printf("id name Pokey Chess Engine\n");
  printf("id author John Yancey\n");
  /* Advertise options so GUIs can set them */
  printf("option name Hash type spin default %d min 1 max 1024\n", option_hash);
  printf("option name Threads type spin default %d min 1 max 32\n",
         option_threads);
  /* Advertise additional standard UCI options (implemented as no-ops for now)
   */
  printf("option name Ponder type check default %s\n",
         option_ponder ? "true" : "false");
  printf("option name OwnBook type check default %s\n",
         option_ownbook ? "true" : "false");
  printf("option name MultiPV type spin default %d min 1 max 32\n",
         option_multipv);
  printf("option name UCI_ShowCurrLine type check default %s\n",
         option_ucishowcurrline ? "true" : "false");
  printf("option name UCI_ShowRefutations type check default %s\n",
         option_ucishowrefutations ? "true" : "false");
  printf("option name UCI_LimitStrength type check default %s\n",
         option_uci_limit_strength ? "true" : "false");
  printf("option name UCI_Elo type spin default %d min 100 max 3000\n",
         option_uci_elo);
  printf("option name UCI_AnalyseMode type check default %s\n",
         option_uci_analyse_mode ? "true" : "false");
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

/* Forward declaration for ponderhit handler */
/* (removed duplicate forward declaration) */

void handle_position(const char *command) {
  log_message("Handling position command: %s", command);

  Board tmp;
  char moves_buf[MOVES_BUF_SIZE];

  if (uci_parse_position(command, &tmp, moves_buf, sizeof(moves_buf)) == 0) {
    /* Copy parsed Board into canonical engine_board and apply moves if any */
    board_copy(&engine_board, &tmp);
    log_message("Initialized engine_board from position command");
    if (moves_buf[0] != '\0') {
      if (uci_apply_moves(&engine_board, moves_buf) != 0) {
        log_message("Failed to apply moves: %s", moves_buf);
      } else {
        log_board_state();
      }
    }
  } else {
    log_message("No position recognized in command");
  }
}

void handle_go(const char *command) {
  log_message("Handling go command: %s", command);

  int depth = uci_parse_depth(command, DEFAULT_SEARCH_DEPTH);
  long time_for_move_ms = uci_parse_time_for_move_ms(command, &engine_board);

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
  /* Populate SearchOptions: ponder from engine option and parse any
   * searchmoves tokens from the command (space-separated). If searchmoves
   * present, store the substring in params->searchmoves_buf and set
   * opts.searchmoves to point to it. */
  /* Determine whether this search should start in ponder mode. The UCI
   * command may include the 'ponder' token; engines may also have a Ponder
   * option. Consider either as enabling ponder for this search. */
  int ponder_flag = option_ponder;
  if (strstr(command, "ponder") != NULL) {
    ponder_flag = 1;
  }
  params->opts.ponder = ponder_flag;
  params->opts.searchmoves = NULL;
  params->searchmoves_buf[0] = '\0';
  /* Find "searchmoves" token in command and copy following moves */
  const char *searchmoves_pos = strstr(command, "searchmoves");
  if (searchmoves_pos) {
    /* Advance past the keyword and any spaces */
    searchmoves_pos += strlen("searchmoves");
    while (*searchmoves_pos == ' ') {
      searchmoves_pos++;
    }
    /* Copy until end of line or next keyword; for simplicity copy to end */
    strncpy(params->searchmoves_buf, searchmoves_pos,
            sizeof(params->searchmoves_buf) - 1);
    params->searchmoves_buf[sizeof(params->searchmoves_buf) - 1] = '\0';
    params->opts.searchmoves = params->searchmoves_buf;
  }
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
    if (name_len > 0) {
      size_t copy_len = (name_len < (sizeof(name_buf) - 1))
                            ? name_len
                            : (sizeof(name_buf) - 1);
      memcpy(name_buf, name_pos + NAME_KEYWORD_LEN, copy_len);
      name_buf[copy_len] = '\0';
    }
    const char *val_ptr = value_pos + VALUE_KEYWORD_LEN;
    while (*val_ptr && isspace((unsigned char)*val_ptr)) {
      val_ptr++;
    }
    snprintf(value_buf, sizeof(value_buf), "%s", val_ptr);
  } else {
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
  } else if (strcasecmp(name_buf, "Ponder") == 0) {
    option_ponder = parse_bool_option(value_buf);
    log_message("Set option Ponder=%d", option_ponder);
  } else if (strcasecmp(name_buf, "OwnBook") == 0) {
    option_ownbook = parse_bool_option(value_buf);
    log_message("Set option OwnBook=%d", option_ownbook);
  } else if (strcasecmp(name_buf, "MultiPV") == 0) {
    int val_int = atoi(value_buf);
    if (value_buf[0] == '\0') {
      option_multipv = 1;
    } else if (val_int >= 1 && val_int <= MULTIPV_MAX) {
      option_multipv = val_int;
    }
    log_message("Set option MultiPV=%d", option_multipv);
  } else if (strcasecmp(name_buf, "UCI_ShowCurrLine") == 0) {
    option_ucishowcurrline = parse_bool_option(value_buf);
    log_message("Set option UCI_ShowCurrLine=%d", option_ucishowcurrline);
  } else if (strcasecmp(name_buf, "UCI_ShowRefutations") == 0) {
    option_ucishowrefutations = parse_bool_option(value_buf);
    log_message("Set option UCI_ShowRefutations=%d", option_ucishowrefutations);
  } else if (strcasecmp(name_buf, "UCI_LimitStrength") == 0) {
    option_uci_limit_strength = parse_bool_option(value_buf);
    log_message("Set option UCI_LimitStrength=%d", option_uci_limit_strength);
  } else if (strcasecmp(name_buf, "UCI_Elo") == 0) {
    int val_int = atoi(value_buf);
    if (value_buf[0] == '\0') {
      option_uci_elo = DEFAULT_UCI_ELO;
    } else if (val_int >= UCI_ELO_MIN && val_int <= UCI_ELO_MAX) {
      option_uci_elo = val_int;
    }
    log_message("Set option UCI_Elo=%d", option_uci_elo);
  } else if (strcasecmp(name_buf, "UCI_AnalyseMode") == 0) {
    option_uci_analyse_mode = parse_bool_option(value_buf);
    log_message("Set option UCI_AnalyseMode=%d", option_uci_analyse_mode);
  } else if (strcasecmp(name_buf, "Threads") == 0) {
    int val_int = atoi(value_buf);
    if (val_int >= 1) {
      option_threads = val_int;
    }
    log_message("Set option Threads=%d", option_threads);
  } else {
    log_message("Unknown setoption name: %s", name_buf);
  }
}

/* Thread-safe logging helper used across the UCI module. Writes to
 * `pokey_engine.log` when possible; falls back to stderr. Prefixes
 * messages with a timestamp. */
void log_message(const char *format, ...) {
  pthread_mutex_lock(&log_mutex);
  static FILE *log_file = NULL;
  if (!log_file) {
    log_file = fopen("pokey_engine.log", "a");
    /* If fopen fails, we'll write to stderr instead. */
  }

  time_t now = time(NULL);
  struct tm local_time;
  localtime_r(&now, &local_time);

  char timestr[TIME_STR_SIZE];
  int timestr_len = snprintf(
      timestr, sizeof(timestr), "[%04d-%02d-%02d %02d:%02d:%02d] ",
      local_time.tm_year + 1900, local_time.tm_mon + 1, local_time.tm_mday,
      local_time.tm_hour, local_time.tm_min, local_time.tm_sec);

  va_list args;
  va_start(args, format);
  if (log_file) {
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, log_file);
    }
    vfprintf(log_file, format, args);
    fputc('\n', log_file);
    fflush(log_file);
    /* Echo logs to stderr only when POKEY_DEBUG=1 to avoid noisy normal runs. */
    const char *dbg = getenv("POKEY_DEBUG");
    if (dbg && strcmp(dbg, "1") == 0) {
      if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
        fputs(timestr, stderr);
      }
      va_list args2;
      va_copy(args2, args);
      vfprintf(stderr, format, args2);
      va_end(args2);
      fputc('\n', stderr);
    }
  } else {
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, stderr);
    }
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
