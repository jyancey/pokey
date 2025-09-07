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
#include "board_fen.h"
#include "book.h"
#include "log.h"
#include "mcts.h"
#include "search.h"
#include "uci_move.h"
#include "uci_position.h"
#include "uci_time.h"
#include <ctype.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

/* Local constants to avoid magic numbers */
#define DEFAULT_HASH 16
#define DEFAULT_THREADS 1
#define PROMO_MASK 0x07
#define FEN_PREFIX_LEN 4    /* length of "fen " */
#define MOVES_PREFIX_LEN 5  /* length of "moves" */
#define NAME_KEYWORD_LEN 5  /* length of "name" */
#define VALUE_KEYWORD_LEN 6 /* length of "value" */
#define UCINEWGAME_LEN 9    /* length of "ucinewgame" */
/* Buffer size used when serializing board positions to FEN for book lookup */
#define FEN_BUF_SZ 256

#define BOOK_PATH_MAX 256
/* Limits for MCTS-related UCI options */
#define MCTS_ROOT_BUDGET_MAX 100000
#define MCTS_NODE_BUDGET_MAX 1000
#define MCTS_PLAYOUT_DEPTH_MAX 200

/* Global variable to track search status */
static int search_active = 0;
atomic_int stop_search = 0;
static pthread_t search_thread;
static pthread_t watchdog_thread;
static int watchdog_active = 0;
static pthread_mutex_t watchdog_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Engine options */
static int option_hash = DEFAULT_HASH;
static int option_threads = DEFAULT_THREADS;
/* Additional UCI options (advertised but initially no-op) */
static int option_ponder = 0;  /** check */
static int option_ownbook = 0; /** check */
/* Book options: enable/disable book and path to book file */
static int option_use_book = 0;                   /* check */
static char option_book_path[BOOK_PATH_MAX] = ""; /* string */
static int option_multipv = 1;                    /** spin */
static int option_ucishowcurrline = 0;            /** check */
static int option_ucishowrefutations = 0;         /** check */
static int option_uci_limit_strength = 0;         /** check */
static int option_uci_elo = DEFAULT_UCI_ELO;      /** spin */
static int option_uci_analyse_mode = 0;           /** check */
/* MCTS ordering options */
static int option_mcts_ordering = MCTS_DEFAULT_ENABLED;            /** check */
static int option_mcts_root_budget = MCTS_DEFAULT_ROOT_BUDGET;     /** spin */
static int option_mcts_node_budget = MCTS_DEFAULT_NODE_BUDGET;     /** spin */
static int option_mcts_playout_depth = MCTS_DEFAULT_PLAYOUT_DEPTH; /** spin */

/** (Constants defined above in the UCI option constants section.) */
/** Suppress warnings about unused engine options until they are implemented. */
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
  (void)option_mcts_ordering;
  (void)option_mcts_root_budget;
  (void)option_mcts_node_budget;
  (void)option_mcts_playout_depth;
}

/** Ponder control flag set by handle_ponderhit() when the GUI signals the
 * engine that the move the engine was pondering was played. Volatile so it
 * can be observed across threads. */
volatile int ponder_hit = 0;

/** Parse a boolean-like option value. Empty value or "true" -> 1, else 0. */
static int parse_bool_option(const char *value) {
  if (!value) {
    return 0;
  }
  if (value[0] == '\0') {
    return 1;
  }
  return (strcasecmp(value, "true") == 0) ? 1 : 0;
}

/** Structure to pass parameters into the search thread */
typedef struct {
  int depth;
  Board *board_copy;
  /* Owned buffer for searchmoves string (if any). Search thread owns the
   * SearchParams allocation and will free it after use, so storing the
   * string here is safe. */
  char searchmoves_buf[MOVES_BUF_SIZE];
  SearchOptions opts;
} SearchParams;

/** Thread function that runs the search and prints bestmove */
static void *search_thread_func(void *arg) {
  /* Keep params on the heap until the thread finishes so searchmoves_buf
   * remains valid for the duration of the search. */
  SearchParams *params = (SearchParams *)arg;
  if (!params) {
    return NULL;
  }
  Board *thread_board_ptr = params->board_copy;

  log_message("Search thread started (depth=%d)", params->depth);

  /** If this search was started in ponder mode, wait here until either the
   * GUI signals 'ponderhit' (the user played the move the engine was
   * pondering) or a stop request is received. On ponderhit we continue the
   * full search; on stop we abort. */
  if (params->opts.ponder) {
    log_message("Search thread entering ponder mode");
    ponder_hit = 0;
    const long PONDER_SLEEP_MS = 50L;
    const long NS_PER_MS = 1000000L;
    while (!ponder_hit && atomic_load(&stop_search) == 0) {
      struct timespec timespec_var2;
      timespec_var2.tv_sec = 0;
      timespec_var2.tv_nsec = PONDER_SLEEP_MS * NS_PER_MS;
      nanosleep(&timespec_var2, NULL);
    }
    if (atomic_load(&stop_search) != 0) {
      log_message("Search thread exiting ponder due to stop request");
      if (thread_board_ptr) {
        free(thread_board_ptr);
      }
      free(params);
      search_active = 0;
      atomic_store(&stop_search, 0);
      return NULL;
    }
    log_message("Ponderhit received; continuing search as normal");
    params->opts.ponder = 0;
  }

  log_message("Search thread invoking find_best_move (depth=%d)",
              params->depth);
  Move best_move =
      find_best_move(thread_board_ptr, params->depth, &params->opts);
  log_message("find_best_move returned in search thread");

  char uci_move[UCI_MOVE_MAX];
  format_uci_move(&best_move, uci_move, sizeof(uci_move));
  /* Defensive: ensure we always emit a well-formed UCI move. If
   * formatting produced an empty string for any reason, use the
   * canonical UCI null-move representation "0000" as a fallback. */
  if (uci_move[0] == '\0') {
    strncpy(uci_move, "0000", sizeof(uci_move));
    uci_move[sizeof(uci_move) - 1] = '\0';
  }
  if (atomic_load(&stop_search) == 0) {
    log_message("Search thread best move: %s", uci_move);
  } else {
    log_message(
        "Search thread ended due to stop request, emitting bestmove: %s",
        uci_move);
  }
  uci_emit("bestmove %s", uci_move);

  /** Free the heap-allocated Board owned by this thread */
  if (thread_board_ptr) {
    free(thread_board_ptr);
  }

  /** Free the SearchParams heap allocation (owned by this thread) */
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
  atomic_store(&stop_search, 0);
  return NULL;
}

/** Watchdog thread: sleeps for the provided milliseconds then signals stop */
static void *watchdog_thread_func(void *arg) {
  long millis = *(long *)arg;
  free(arg);

  if (millis <= 0) {
    return NULL;
  }

  /** Sleep in small increments so stop_search can preempt early */
  long slept_ms = 0;
  const long WATCHDOG_STEP_MS = 50L;
  const long MS_PER_SEC = 1000L;
  const long NS_PER_MS = 1000000L;
  while (slept_ms < millis && atomic_load(&stop_search) == 0) {
    struct timespec timespec_var;
    timespec_var.tv_sec = WATCHDOG_STEP_MS / MS_PER_SEC;
    timespec_var.tv_nsec = (WATCHDOG_STEP_MS % MS_PER_SEC) * NS_PER_MS;
    nanosleep(&timespec_var, NULL);
    slept_ms += WATCHDOG_STEP_MS;
  }

  if (atomic_load(&stop_search) == 0) {
    atomic_store(&stop_search, 1);
    log_message("Watchdog: time expired (%ld ms), requesting stop", millis);
    /** If search thread is active, main thread will join it in handle_stop. */
  }

  pthread_mutex_lock(&watchdog_mutex);
  watchdog_active = 0;
  pthread_mutex_unlock(&watchdog_mutex);
  return NULL;
}

static void handle_uci(void);
static void handle_is_ready(void);
static void handle_position(const char *command);

static void handle_stop(void);
static void handle_quit(void);

void uci_loop(void) {
  char input[UCI_INPUT_MAX];

  while (1) {
    if (!fgets(input, sizeof(input), stdin)) {
      break;
    }

    /** Remove newline */
    input[strcspn(input, "\n")] = 0;

    /** Log the command */
    log_message("Received command: %s", input);

    /** Parse command */
    if (strncmp(input, "uci", CMD_UCI_LEN) == 0) {
      handle_uci();
    } else if (strncmp(input, "isready", CMD_ISREADY_LEN) == 0) {
      handle_is_ready();
    } else if (strncmp(input, "position", CMD_POSITION_LEN) == 0) {
      handle_position(input);
    } else if (strncmp(input, "ucinewgame", UCINEWGAME_LEN) == 0) {
      /* GUI notifies engine that a new game will start; reset per-game state */
      handle_ucinewgame();
    } else if (strncmp(input, "go", CMD_GO_LEN) == 0) {
      handle_go(input);
    } else if (strncmp(input, "stop", CMD_STOP_LEN) == 0) {
      handle_stop();
    } else if (strncmp(input, "ponderhit", CMD_PONDERHIT_LEN) == 0) {
      /** GUI indicates the user played the move we were pondering */
      handle_ponderhit();
    } else if (strncmp(input, "quit", CMD_QUIT_LEN) == 0) {
      handle_quit();
    } else if (strncmp(input, "print", CMD_PRINT_LEN) == 0) {
      print_board(&engine_board);
    }
  }
}

/** Handle the UCI 'ponderhit' notification from the GUI */
void handle_ponderhit(void) {
  log_message("Received ponderhit");
  ponder_hit = 1;
}

/**
 * @brief Handle 'ucinewgame' command: reset per-game engine state.
 *
 * This resets the engine position to the standard start position and
 * cancels any active search. It is intentionally conservative: if the
 * engine had a transposition table or book, those should be cleared here.
 */
void handle_ucinewgame(void) {
  log_message("Handling ucinewgame: resetting game state");
  /* Stop any active search */
  if (search_active) {
    atomic_store(&stop_search, 0);
    pthread_join(search_thread, NULL);
    search_active = 0;
    stop_search = 0;
  }

  /* Initialize engine board to start position */
  board_init(&engine_board);
  /* If a book is enabled and a path set, (re)load it for the new game */
  if (option_use_book && option_book_path[0] != '\0') {
    /* book_unload() is safe to call multiple times */
    book_unload();
    if (!book_load(option_book_path)) {
      log_message("Failed to load book from %s", option_book_path);
    } else {
      log_message("Loaded book from %s", option_book_path);
    }
  }
  log_board_state();
}

/** Helper setters for setoption handling (file-scope to keep functions valid
 * in ISO C). Return 1 if the option matched and was set, 0 otherwise. */
static int set_option_int_named(const char *name_buf, const char *value_buf,
                                const char *opt_name, int *opt_var, int min,
                                int max, int default_if_empty) {
  if (strcasecmp(name_buf, opt_name) != 0) {
    return 0;
  }
  if (value_buf[0] == '\0') {
    if (default_if_empty >= 0) {
      *opt_var = default_if_empty;
    }
  } else {
    int parsed = atoi(value_buf);
    if ((min == -1 || parsed >= min) && (max == -1 || parsed <= max)) {
      *opt_var = parsed;
    }
  }
  log_message("Set option %s=%d", opt_name, *opt_var);
  return 1;
}

static int set_option_bool_named(const char *name_buf, const char *value_buf,
                                 const char *opt_name, int *opt_var) {
  if (strcasecmp(name_buf, opt_name) != 0) {
    return 0;
  }
  *opt_var = parse_bool_option(value_buf);
  log_message("Set option %s=%d", opt_name, *opt_var);
  return 1;
}

/** Helper: parse "setoption name ... value ..." into name_buf and value_buf.
 * If value is absent, value_buf will be empty string.
 */
static void parse_setoption_kv(const char *command, char *name_buf,
                               size_t name_bufsz, char *value_buf,
                               size_t value_bufsz) {
  const char *name_pos = strstr(command, "name");
  const char *value_pos = strstr(command, "value");
  name_buf[0] = '\0';
  value_buf[0] = '\0';
  if (!name_pos) {
    return;
  }

  if (value_pos) {
    ptrdiff_t ndiff = value_pos - (name_pos + NAME_KEYWORD_LEN);
    if (ndiff <= 0) {
      /* Malformed: value immediately follows or precedes name keyword */
      name_buf[0] = '\0';
    } else {
      size_t name_len = (size_t)ndiff;
      if (name_len >= name_bufsz) {
        name_len = name_bufsz - 1;
      }
      if (name_len > 0) {
        size_t copy_len =
            (name_len < (name_bufsz - 1)) ? name_len : (name_bufsz - 1);
        memcpy(name_buf, name_pos + NAME_KEYWORD_LEN, copy_len);
        name_buf[copy_len] = '\0';
      }
    }
    const char *val_ptr = value_pos + VALUE_KEYWORD_LEN;
    while (*val_ptr && isspace((unsigned char)*val_ptr)) {
      val_ptr++;
    }
    if (snprintf(value_buf, value_bufsz, "%s", val_ptr) < 0) {
      value_buf[0] = '\0';
    }
  } else {
    if (snprintf(name_buf, name_bufsz, "%s", name_pos + NAME_KEYWORD_LEN) < 0) {
      name_buf[0] = '\0';
    }
  }

  /** Trim trailing spaces */
  for (int i = (int)strlen(name_buf) - 1;
       i >= 0 && isspace((unsigned char)name_buf[i]); i--) {
    name_buf[i] = '\0';
  }
  for (int i = (int)strlen(value_buf) - 1;
       i >= 0 && isspace((unsigned char)value_buf[i]); i--) {
    value_buf[i] = '\0';
  }
}

/** Return whether a search is currently active (for external callers) */
int uci_is_search_active(void) { return search_active; }

/** Handle the 'uci' command: advertise engine identity and options */
static void handle_uci(void) {
  log_message("Handling UCI command");
  uci_emit("id name Pokey Chess Engine");
  uci_emit("id author John Yancey");
  /* Advertise options so GUIs can set them */
  uci_emit("option name Hash type spin default %d min 1 max 1024", option_hash);
  uci_emit("option name Threads type spin default %d min 1 max 32",
           option_threads);
  /* Advertise additional standard UCI options (implemented as no-ops for now)
   */
  uci_emit("option name Ponder type check default %s",
           option_ponder ? "true" : "false");
  uci_emit("option name OwnBook type check default %s",
           option_ownbook ? "true" : "false");
  uci_emit("option name MultiPV type spin default %d min 1 max 32",
           option_multipv);
  uci_emit("option name UCI_ShowCurrLine type check default %s",
           option_ucishowcurrline ? "true" : "false");
  uci_emit("option name UCI_ShowRefutations type check default %s",
           option_ucishowrefutations ? "true" : "false");
  uci_emit("option name UCI_LimitStrength type check default %s",
           option_uci_limit_strength ? "true" : "false");
  uci_emit("option name UCI_Elo type spin default %d min 100 max 3000",
           option_uci_elo);
  uci_emit("option name UCI_AnalyseMode type check default %s",
           option_uci_analyse_mode ? "true" : "false");
  /* Book options */
  uci_emit("option name UseBook type check default %s",
           option_use_book ? "true" : "false");
  uci_emit("option name OwnBookPath type string default %s",
           option_book_path[0] ? option_book_path : "");
  /* MCTS ordering knobs */
  uci_emit("option name MCTSOrdering type check default %s",
           option_mcts_ordering ? "true" : "false");
  uci_emit("option name MCTSRootBudget type spin default %d min 0 max %d",
           option_mcts_root_budget, MCTS_ROOT_BUDGET_MAX);
  uci_emit("option name MCTSNodeBudget type spin default %d min 0 max %d",
           option_mcts_node_budget, MCTS_NODE_BUDGET_MAX);
  uci_emit("option name MCTSPlayoutDepth type spin default %d min 1 max %d",
           option_mcts_playout_depth, MCTS_PLAYOUT_DEPTH_MAX);
  uci_emit("uciok");
  /* Suppress unused variable warnings until options are implemented. */
  use_engine_options();
}

static void handle_is_ready(void) {
  log_message("Handling isready command");
  uci_emit("readyok");
}

/* Forward declaration for ponderhit handler */

/* Forward declarations for static handle_* functions */

static void handle_position(const char *command) {
  log_message("Handling position command: %s", command);

  Board tmp;
  char moves_buf[MOVES_BUF_SIZE];

  if (uci_parse_position(command, &tmp, moves_buf, sizeof(moves_buf)) == 0) {
    /* Copy parsed Board into canonical engine_board and apply moves if any */
    board_copy(&engine_board, &tmp);
    log_message("Initialized engine_board from position command");
    int moves_ok = 1;
    if (moves_buf[0] != '\0') {
      if (uci_apply_moves(&engine_board, moves_buf) != 0) {
        log_message("Failed to apply moves: %s", moves_buf);
        moves_ok = 0;
      }
    }
    if (moves_ok) {
      log_board_state();
    }
  } else {
    log_message("No position recognized in command: '%s'", command);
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

  /* If book usage enabled and current position is startpos, try an immediate
   * book lookup and emit bestmove without starting a full search. This keeps
   * the integration minimal while providing starter book behavior. */
  if (option_use_book) {
    /* Try to serialize the current board position to a canonical FEN and
     * consult the book for that key. If serialization fails for any reason
     * (buffer, unexpected state), fall back to the legacy startpos literal
     * lookup to preserve previous behavior. */
    char fen_buf[FEN_BUF_SZ];
    if (board_to_fen(&engine_board, fen_buf, sizeof(fen_buf)) == 0) {
      const char *book_move = book_get(fen_buf);
      if (book_move) {
        uci_emit("bestmove %s", book_move);
        return;
      }
    } else {
      /* Fallback: try the literal startpos key as before */
      const char *book_move = book_get("startpos");
      if (book_move) {
        uci_emit("bestmove %s", book_move);
        return;
      }
    }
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
  const char *searchmoves_pos = strstr(command, SEARCHMOVES_KEYWORD);
  if (searchmoves_pos) {
    /* Advance past the keyword and any spaces */
    searchmoves_pos += SEARCHMOVES_KEYWORD_LEN;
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

static void handle_stop(void) {
  log_message("Handling stop command");

  if (search_active) {
    stop_search = 1;
    /* Wait for thread to finish */
    pthread_join(search_thread, NULL);
    log_message("Search stopped and thread joined");
    uci_emit("info string Search stopped by user");
  } else {
    log_message("No active search to stop");
  }
}

static void handle_quit(void) {
  log_message("Handling quit command");
  if (search_active) {
    stop_search = 1;
    pthread_join(search_thread, NULL);
  }
  exit(0);
}

void handle_setoption(const char *command) {
  log_message("handle_setoption: %s", command);
  char name_buf[NAME_BUF_SIZE] = {0};
  char value_buf[VALUE_BUF_SIZE] = {0};

  parse_setoption_kv(command, name_buf, sizeof(name_buf), value_buf,
                     sizeof(value_buf));

  /* Use file-scope helper setters for known option names */
  set_option_int_named(name_buf, value_buf, "Hash", &option_hash, 1, HASH_MAX,
                       -1);
  if (set_option_int_named(name_buf, value_buf, "Threads", &option_threads, 1,
                           THREADS_MAX, -1)) {
    return;
  }
  set_option_int_named(name_buf, value_buf, "MultiPV", &option_multipv, 1,
                       MULTIPV_MAX, 1);
  set_option_int_named(name_buf, value_buf, "UCI_Elo", &option_uci_elo,
                       UCI_ELO_MIN, UCI_ELO_MAX, DEFAULT_UCI_ELO);
  set_option_bool_named(name_buf, value_buf, "MCTSOrdering",
                        &option_mcts_ordering);
  set_option_int_named(name_buf, value_buf, "MCTSRootBudget",
                       &option_mcts_root_budget, 0, MCTS_ROOT_BUDGET_MAX, -1);
  set_option_int_named(name_buf, value_buf, "MCTSNodeBudget",
                       &option_mcts_node_budget, 0, MCTS_NODE_BUDGET_MAX, -1);
  set_option_int_named(name_buf, value_buf, "MCTSPlayoutDepth",
                       &option_mcts_playout_depth, 1, MCTS_PLAYOUT_DEPTH_MAX,
                       -1);
  /* Apply to MCTS module immediately */
  mcts_set_enabled(option_mcts_ordering);
  mcts_set_root_budget(option_mcts_root_budget);
  mcts_set_node_budget(option_mcts_node_budget);
  mcts_set_playout_depth(option_mcts_playout_depth);

  if (set_option_bool_named(name_buf, value_buf, "Ponder", &option_ponder) ||
      set_option_bool_named(name_buf, value_buf, "OwnBook", &option_ownbook) ||
      set_option_bool_named(name_buf, value_buf, "UseBook", &option_use_book) ||
      /* OwnBookPath is a string option; handle explicitly */
      (strcasecmp(name_buf, "OwnBookPath") == 0 &&
       (snprintf(option_book_path, BOOK_PATH_MAX, "%s", value_buf) >= 0)) ||
      set_option_bool_named(name_buf, value_buf, "UCI_ShowCurrLine",
                            &option_ucishowcurrline) ||
      set_option_bool_named(name_buf, value_buf, "UCI_ShowRefutations",
                            &option_ucishowrefutations) ||
      set_option_bool_named(name_buf, value_buf, "UCI_LimitStrength",
                            &option_uci_limit_strength) ||
      set_option_bool_named(name_buf, value_buf, "UCI_AnalyseMode",
                            &option_uci_analyse_mode)) {
    return;
  }

  /* If book usage option toggled on and path set, attempt to load/unload */
  if (option_use_book) {
    if (option_book_path[0] != '\0') {
      book_unload();
      if (!book_load(option_book_path)) {
        log_message("Failed to load book after setoption from %s",
                    option_book_path);
      }
    } else {
      log_message("Book enabled but OwnBookPath not set");
    }
  } else {
    /* Unload book if disabling */
    book_unload();
  }

  /* Unknown or unhandled option -> log */
  log_message("Unknown setoption name: %s", name_buf);
}

/* Logging implementation moved to log.c */
