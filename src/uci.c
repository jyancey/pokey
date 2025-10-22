/* @(#)uci.c - UCI protocol handling and I/O orchestration.
 *
 * Implements the Universal Chess Interface (UCI) protocol parsing and
 * command dispatch used to control the engine. Handles input parsing,
 * option management, and coordinates search execution and reporting.
 *
 * For more information on UCI, see:
 * https://en.wikipedia.org/wiki/Universal_Chess_Interface
 *
 * Copyright (C) 2025 John Yancey
 */

#include "uci.h"
#include "board.h"
#include "board_fen.h"
#include "book.h"
#include "constants.h"
#include "log.h"
#include "search.h"
#include "uci_move.h"
#include "uci_position.h"
#include "uci_time.h"
#include "transposition.h"
#include <ctype.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

/* Helper: current time in milliseconds since epoch (monotonic-like) */
static long current_time_ms(void) {
  struct timespec tnow;
  clock_gettime(CLOCK_MONOTONIC, &tnow);
  const long MS_PER_SEC_LOCAL = 1000L;
  const long NS_PER_MS_LOCAL = 1000000L;
  return ((tnow.tv_sec * MS_PER_SEC_LOCAL) + (tnow.tv_nsec / NS_PER_MS_LOCAL));
}

/* Local constants to avoid magic numbers */
#define DEFAULT_HASH 16
#define DEFAULT_THREADS 1
/* Time budget thresholds (ms) for dynamic depth selection */
static const long TB_MS_50 = 50L;
static const long TB_MS_100 = 100L;
static const long TB_MS_200 = 200L;
static const long TB_MS_400 = 400L;
static const long TB_MS_800 = 800L;
static const long TB_MS_1600 = 1600L;
static const long TB_MS_3200 = 3200L;
static const long TB_MS_6400 = 6400L;
static const long TB_MS_12800 = 12800L;
enum {
  DEPTH_1 = 1,
  DEPTH_2 = 2,
  DEPTH_3 = 3,
  DEPTH_4 = 4,
  DEPTH_5 = 5,
  DEPTH_6 = 6,
  DEPTH_7 = 7,
  DEPTH_8 = 8,
  DEPTH_9 = 9,
  DEPTH_10 = 10
};

/**
 * @brief Structure to pass parameters into the search thread.
 */
typedef struct {
  int depth;
  Board *board_copy;
  char searchmoves_buf[MOVES_BUF_SIZE];
  SearchOptions opts;
} SearchParams;

/* Global variable to track search status. */
static int search_active = 0;
atomic_int stop_search = 0;
static pthread_t search_thread;
static pthread_t watchdog_thread;
static int watchdog_active = 0;
static pthread_mutex_t watchdog_mutex = PTHREAD_MUTEX_INITIALIZER;
/* Deadline (ms since epoch) that search should stop by. 0 means disabled. */
static _Atomic long search_deadline_ms = 0;
/* Instrumentation: number of active search threads (incremented on thread
 * start, decremented on exit). Helps detect leaks or missed joins. */
_Atomic int active_search_threads = 0;

/* Engine options */
static int option_hash = DEFAULT_HASH;
static int option_threads = DEFAULT_THREADS;
static int option_default_depth = UCI_DEFAULT_DEPTH;
static int option_ponder = 0;
static int option_ownbook = 0;
static int option_use_book = 0;
static char option_book_path[BOOK_PATH_MAX] = "";
/* Keep the last 'moves' list seen in a position command for book key reuse */
static char last_moves_buf[MOVES_BUF_SIZE] = {0};
const char *uci_get_last_moves(void) { return last_moves_buf; }
static int option_multipv = 1;
static int option_ucishowcurrline = 0;
static int option_ucishowrefutations = 0;
static int option_uci_limit_strength = 0;
static int option_uci_elo = DEFAULT_UCI_ELO;
static int option_uci_analyse_mode = 0;

/* --- Opening detection (very small heuristic by move prefix) ------------- */
static const char *detect_opening_from_moves(const char *moves_str) {
  if (!moves_str || moves_str[0] == '\0') {
    return "Start Position";
  }
  /* Prefer longer, more specific prefixes first */
  if (strncmp(moves_str, "e2e4 e7e5 g1f3 b8c6 f1b5",
              sizeof "e2e4 e7e5 g1f3 b8c6 f1b5" - 1) == 0) {
    return "Ruy Lopez";
  }
  if (strncmp(moves_str, "e2e4 e7e5 g1f3 b8c6 f1c4",
              sizeof "e2e4 e7e5 g1f3 b8c6 f1c4" - 1) == 0) {
    return "Italian Game";
  }
  if (strncmp(moves_str, "e2e4 e7e5 g1f3 g8f6",
              sizeof "e2e4 e7e5 g1f3 g8f6" - 1) == 0) {
    return "Petrov Defence";
  }
  if (strncmp(moves_str, "e2e4 e7e5 f2f4", sizeof "e2e4 e7e5 f2f4" - 1) == 0) {
    return "King's Gambit";
  }
  if (strncmp(moves_str, "e2e4 e7e6", sizeof "e2e4 e7e6" - 1) == 0) {
    return "French Defence";
  }
  if (strncmp(moves_str, "e2e4 c7c5", sizeof "e2e4 c7c5" - 1) == 0) {
    return "Sicilian Defence";
  }
  if (strncmp(moves_str, "e2e4 c7c6", sizeof "e2e4 c7c6" - 1) == 0) {
    return "Caro-Kann Defence";
  }
  if (strncmp(moves_str, "d2d4 d7d5", sizeof "d2d4 d7d5" - 1) == 0) {
    return "Queen's Pawn Game";
  }
  if (strncmp(moves_str, "d2d4 g8f6", sizeof "d2d4 g8f6" - 1) == 0) {
    return "Indian Defence";
  }
  if (strncmp(moves_str, "e2e4 d7d5", sizeof "e2e4 d7d5" - 1) == 0) {
    return "Scandinavian Defence";
  }
  if (strncmp(moves_str, "e2e4", sizeof "e2e4" - 1) == 0) {
    return "King's Pawn Game";
  }
  if (strncmp(moves_str, "d2d4", sizeof "d2d4" - 1) == 0) {
    return "Queen's Pawn";
  }
  return "Unknown/Book";
}

/**
 * @brief Suppress warnings about unused engine option variables until they
 * are implemented.
 */
static void use_engine_options(void) __attribute__((unused));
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

/**
 * @brief Ponder control flag set by handle_ponderhit() when the GUI signals
 * the engine that the move the engine was pondering was played.
 */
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

/**
 * @brief Thread function that runs the synchronous search and emits bestmove.
 */
static void *search_thread_func(void *arg) __attribute__((unused));
static void *search_thread_func(void *arg) {
  SearchParams *params = (SearchParams *)arg;
  if (!params) {
    return NULL;
  }
  Board *thread_board_ptr = params->board_copy;

  /* Instrumentation: mark a new active search thread. */
  atomic_fetch_add(&active_search_threads, 1);
  log_message("Search thread started (depth=%d) active_threads=%d",
              params->depth, (int)atomic_load(&active_search_threads));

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
      /* Decrement active thread counter before exiting */
      atomic_fetch_sub(&active_search_threads, 1);
      log_message("Search thread exiting (ponder) active_threads=%d",
                  (int)atomic_load(&active_search_threads));
      search_active = 0;
      /* Clear any published deadline for this search. */
      atomic_store(&search_deadline_ms, 0);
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
  /* Emit bestmove plus a short diagnostic telemetry token with stop-checks
   * and active thread count so external harnesses can capture timing/race
   * information leading up to a hang. This is safe per UCI since additional
   * trailing tokens on the bestmove line are ignored by many GUIs, but we
   * keep it compact and also log to the engine log above. */
  extern _Atomic unsigned long stop_check_counter; /* declared in search.c */
  int active = (int)atomic_load(&active_search_threads);
  unsigned long checks = (unsigned long)atomic_load(&stop_check_counter);
  uci_emit("bestmove %s ;tx=checks=%lu active_threads=%d", uci_move, checks,
           active);

  if (thread_board_ptr) {
    free(thread_board_ptr);
  }

  free(params);
  /* Decrement active thread counter and log it */
  atomic_fetch_sub(&active_search_threads, 1);
  log_message("Search thread exiting (normal) active_threads=%d",
              (int)atomic_load(&active_search_threads));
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
  /* Clear any published deadline for this search. */
  atomic_store(&search_deadline_ms, 0);
  atomic_store(&stop_search, 0);
  return NULL;
}

/**
 * @brief Watchdog thread: sleeps for the provided milliseconds then signals
 * a search stop request.
 */
static void *watchdog_thread_func(void *arg) __attribute__((unused));
static void *watchdog_thread_func(void *arg) {
  long millis = *(long *)arg;
  free(arg);

  if (millis <= 0) {
    return NULL;
  }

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
  }
  return NULL;
}

/* Stop any active search: request stop, join thread, clear flags. */
static void stop_active_search_if_any(void) {
  if (search_active) {
    atomic_store(&stop_search, 1);
    pthread_join(search_thread, NULL);
    search_active = 0;
    atomic_store(&stop_search, 0);
  }
}

/* Forward declarations for helper functions used below. */
static int map_budget_to_depth(long budget_ms);
static int arm_watchdog_ms(long watchdog_ms);

/* Parse time budget from a 'go' command and arm the watchdog if needed.
 * Returns an absolute deadline timestamp (ms since epoch) or 0 if none.
 * If a depth is inferred from time control, *depth_out is updated. */
static long compute_and_arm_watchdog_for_go(const char *command,
                                            int *depth_out) {
  if (!command || !depth_out) {
    return 0;
  }
  const char *depth_pos = strstr(command, "depth");
  if (depth_pos) {
    return 0; /* explicit depth provided; no budget handling here */
  }
  long deadline_ts = 0;
  long budget_ms = uci_parse_time_for_move_ms(command, &engine_board);
  if (budget_ms > 0) {
    int depth = map_budget_to_depth(budget_ms);
    *depth_out = depth;
    log_message("Time-based depth selection: budget=%ld ms -> depth=%d",
                budget_ms, depth);
    const long SAFETY_MARGIN_MS = 100L;
    long watchdog_ms = (budget_ms > SAFETY_MARGIN_MS)
                           ? (budget_ms - SAFETY_MARGIN_MS)
                           : budget_ms;
    deadline_ts = current_time_ms() + watchdog_ms;
    /* Arm watchdog using helper that handles previous instance joining. */
    (void)arm_watchdog_ms(watchdog_ms);
  }
  return deadline_ts;
}

/* Map a millisecond budget to a reasonable search depth (small helper to
 * reduce cognitive complexity in the caller). */
static int map_budget_to_depth(long budget_ms) {
  if (budget_ms < TB_MS_50) {
    return DEPTH_1;
  }
  if (budget_ms < TB_MS_100) {
    return DEPTH_2;
  }
  if (budget_ms < TB_MS_200) {
    return DEPTH_3;
  }
  if (budget_ms < TB_MS_400) {
    return DEPTH_4;
  }
  if (budget_ms < TB_MS_800) {
    return DEPTH_5;
  }
  if (budget_ms < TB_MS_1600) {
    return DEPTH_6;
  }
  if (budget_ms < TB_MS_3200) {
    return DEPTH_7;
  }
  if (budget_ms < TB_MS_6400) {
    return DEPTH_8;
  }
  if (budget_ms < TB_MS_12800) {
    return DEPTH_9;
  }
  return DEPTH_10;
}

/* Arm a watchdog for the given watchdog_ms duration. Returns 1 on success,
 * 0 on failure. This encapsulates thread creation and mutex handling. */
static int arm_watchdog_ms(long watchdog_ms) {
  if (watchdog_thread != 0) {
    pthread_mutex_lock(&watchdog_mutex);
    if (watchdog_active) {
      pthread_mutex_unlock(&watchdog_mutex);
      /* join previous before arming new */
      pthread_join(watchdog_thread, NULL);
      pthread_mutex_lock(&watchdog_mutex);
      watchdog_active = 0;
      pthread_mutex_unlock(&watchdog_mutex);
      log_message("Watchdog: previous instance joined before arming new");
    } else {
      pthread_mutex_unlock(&watchdog_mutex);
    }
  }
  long *budget_ptr = malloc(sizeof(long));
  if (!budget_ptr) {
    return 0;
  }
  *budget_ptr = watchdog_ms;
  pthread_mutex_lock(&watchdog_mutex);
  if (!watchdog_active) {
    int rcode = pthread_create(&watchdog_thread, NULL, watchdog_thread_func,
                               budget_ptr);
    if (rcode == 0) {
      watchdog_active = 1;
      log_message("Watchdog: armed for %ld ms", watchdog_ms);
      pthread_mutex_unlock(&watchdog_mutex);
      return 1;
    }
    log_message("Watchdog: failed to arm (rcode=%d)", rcode);
    pthread_mutex_unlock(&watchdog_mutex);
    free(budget_ptr);
    return 0;
  }
  /* Became active unexpectedly */
  pthread_mutex_unlock(&watchdog_mutex);
  free(budget_ptr);
  return 0;
}

/* Minimal internal handler implementations. */
static void handle_uci(void) {
  /* Announce engine identification and supported options. Keep output
   * deterministic for tests. */
  uci_emit("id name Pokey");
  uci_emit("id author John Yancey");
  uci_emit("option name Hash type spin default %d min 1 max 1024",
           DEFAULT_HASH);
  uci_emit("option name Threads type spin default %d min 1 max 128",
           DEFAULT_THREADS);
  uci_emit("option name DefaultDepth type spin default %d min 1 max %d",
           UCI_DEFAULT_DEPTH, MAX_SEARCH_DEPTH);
  /* Opening book options */
  uci_emit("option name OwnBook type check default false");
  uci_emit("option name BookFile type string default ");
  /* A/B testing toggles */
  uci_emit("option name EnableDevelopmentHeuristics type check default true");
  uci_emit("option name EnableOpeningCaptureScaling type check default true");
  uci_emit("option name EnableMCTSOrdering type check default true");
  uci_emit("uciok");
}

static void handle_is_ready(void) {
  /* Tests expect this to respond quickly; simply emit readyok. */
  uci_emit("readyok");
}

static void handle_position(const char *command) {
  if (!command) {
    return;
  }
  /* Forward to existing helpers in uci_position.c which expose the
   * parsing and application helpers. */
  char moves[MOVES_BUF_SIZE] = {0};
  Board parsed;
  if (uci_parse_position(command, &parsed, moves, sizeof(moves)) == 0) {
    /* Apply moves to the global engine_board copy so subsequent tests that
     * rely on engine_board see the updated state. */
    (void)uci_apply_moves(&parsed, moves);
    board_copy(&engine_board, &parsed);
    /* Cache last moves string for book lookup */
    strncpy(last_moves_buf, moves, sizeof last_moves_buf - 1);
    last_moves_buf[sizeof last_moves_buf - 1] = '\0';
  }
}

static void handle_stop(void) {
  /* Request stop and wait for active search thread to join. */
  atomic_store(&stop_search, 1);
  if (search_active) {
    pthread_join(search_thread, NULL);
    search_active = 0;
  }
  /* Clear deadline to avoid stale enforcement after stop, even if no thread */
  atomic_store(&search_deadline_ms, 0);
  /* Reset stop flag so subsequent operations aren't suppressed */
  atomic_store(&stop_search, 0);
}

static void handle_quit(void) {
  /* Clean shutdown: stop any active search and exit uci loop by closing
   * stdin (caller will break out). For local tests we'll simply stop
   * searches and return. */
  handle_stop();
}

/* Handle a non-standard UCI input command 'info' to record engine state.
 * Note: We log details to pokey_engine.log (no 'info string ...' to stdout). */
static void handle_info(const char *command) {
  (void)command; /* Currently unused; reserved for future subcommands */
  const char *stm = (engine_board.current_player == WHITE) ? "white" : "black";
  int eval_cp = evaluate_board(&engine_board);
  /* Log these details. */
  log_message("UCI info search_active=%d", search_active);
  log_message("UCI info ownbook=%d bookfile=%s", option_use_book,
              (option_book_path[0] != '\0') ? option_book_path : "<none>");
  log_message("UCI info last_moves=%s",
              (last_moves_buf[0] != '\0') ? last_moves_buf : "<none>");
  log_message("UCI info side_to_move=%s eval_cp=%d", stm, eval_cp);
}

/* Public API: handle_go starts a search (possibly in ponder mode). The full
 * implementation is larger; here we implement a minimal version that parses
 * a depth and the 'ponder' flag which is sufficient for the tests in this
 * repository. */
void handle_go(const char *command) {
  if (!command) {
    return;
  }

  /* Default options */
  SearchOptions opts = {0};
  opts.ponder = 0;
  /* Absolute deadline (ms since epoch) for this search; 0 => disabled. */
  long deadline_ts = 0;

  /* Parse depth and ponder flag in a very small parser. */
  const char *depth_pos = strstr(command, "depth");
  int depth = option_default_depth;
  if (depth_pos) {
    depth_pos += DEPTH_KEYWORD_LEN; /* move past 'depth' */
    while (*depth_pos && isspace((unsigned char)*depth_pos)) {
      depth_pos++;
    }
    depth = atoi(depth_pos);
    if (depth <= 0) {
      depth = option_default_depth;
    }
  }
  if (strstr(command, "ponder") != NULL) {
    opts.ponder = 1;
  }

  /* If no explicit depth provided, try to infer from time control and arm
   * a watchdog; helper will return a deadline timestamp (or 0). */
  if (!depth_pos) {
    deadline_ts = compute_and_arm_watchdog_for_go(command, &depth);
  }

  /* Stop any currently active search before starting a new one. */
  stop_active_search_if_any();

  /* Publish the computed deadline (if any) before starting the search
   * thread so the search can check it frequently without relying solely on
   * the watchdog thread. */
  if (deadline_ts > 0) {
    atomic_store(&search_deadline_ms, deadline_ts);
    log_message("Search deadline set in %ld ms",
                deadline_ts - current_time_ms());
  }

  /* Prepare thread params */
  SearchParams *params = malloc(sizeof(SearchParams));
  if (!params) {
    return;
  }
  params->depth = depth;
  params->board_copy = malloc(sizeof(Board));
  if (params->board_copy) {
    board_copy(params->board_copy, &engine_board);
  }
  params->opts = opts;
  params->searchmoves_buf[0] = '\0';

  /* Log opening detection and book suggestion (if book is enabled/loaded). */
  const char *moves_hist = (last_moves_buf[0] != '\0') ? last_moves_buf : "";
  const char *opening_name = detect_opening_from_moves(moves_hist);
  char fen_buf[FEN_BUF_SIZE] = {0};
  if (board_to_fen(&engine_board, fen_buf, sizeof fen_buf) == 0) {
    const char *book_suggest = NULL;
    if (option_use_book) {
      book_suggest = book_get(fen_buf);
    }
    log_message("Opening: %s | book move: %s", opening_name,
                book_suggest ? book_suggest : "<none>");
  } else {
    log_message("Opening: %s | FEN unavailable", opening_name);
  }

  atomic_store(&stop_search, 0);
  search_active = 1;
  /* Defensive clamp: ensure requested depth does not exceed compile-time max */
  if (params->depth > MAX_SEARCH_DEPTH) {
    log_message(
        "handle_go: requested depth %d exceeds MAX_SEARCH_DEPTH %d; clamping",
        params->depth, MAX_SEARCH_DEPTH);
    params->depth = MAX_SEARCH_DEPTH;
  }
  if (pthread_create(&search_thread, NULL, search_thread_func, params) != 0) {
    search_active = 0;
    free(params->board_copy);
    free(params);
  }
}

int uci_is_search_active(void) { return search_active; }

/* Public helper: return non-zero if the current search deadline has passed. */
int uci_time_exceeded(void) {
  long deadline = atomic_load(&search_deadline_ms);
  if (deadline == 0) {
    return 0;
  }
  long now = current_time_ms();
  return (now >= deadline) ? 1 : 0;
}

/* Return non-zero if input starts with kw and is either an exact match (end of
 * string) or is followed by a single space when allow_args is non-zero. This
 * prevents prefix collisions like matching "uci" inside "ucinewgame". */
static inline int cmd_match(const char *input_str, const char *keyword,
                            int allow_args_flag) {
  size_t kw_len = strlen(keyword);
  if (strncmp(input_str, keyword, kw_len) != 0) {
    return 0;
  }
  char next = input_str[kw_len];
  if (next == '\0') {
    return 1;
  }
  return allow_args_flag && next == ' ';
}

void uci_loop(void) {
  char input[UCI_INPUT_MAX];

  while (1) {
    if (!fgets(input, sizeof(input), stdin)) {
      break;
    }

    input[strcspn(input, "\n")] = 0;

    log_message("Received command: %s", input);

    if (cmd_match(input, "uci", 0)) {
      handle_uci();
    } else if (cmd_match(input, "isready", 0)) {
      handle_is_ready();
    } else if (cmd_match(input, "position", 1)) {
      handle_position(input);
    } else if (cmd_match(input, "setoption", 1)) {
      handle_setoption(input);
    } else if (cmd_match(input, "ucinewgame", 0)) {
      handle_ucinewgame();
    } else if (cmd_match(input, "go", 1)) {
      handle_go(input);
    } else if (cmd_match(input, "stop", 0)) {
      handle_stop();
    } else if (cmd_match(input, "ponderhit", 0)) {
      handle_ponderhit();
    } else if (cmd_match(input, "info", 1)) {
      handle_info(input);
    } else if (cmd_match(input, "print", 0)) {
      print_board(&engine_board);
    } else if (cmd_match(input, "quit", 0)) {
      handle_quit();
      break; /* exit UCI loop on quit */
    }
  }
}

/* Handle the UCI 'ponderhit' notification from the GUI */
void handle_ponderhit(void) {
  log_message("Received ponderhit");
  ponder_hit = 1;
}

/* Handle 'ucinewgame' command: reset per-game engine state. */
void handle_ucinewgame(void) {
  log_message("Handling ucinewgame: resetting game state");
  /* Stop any active search cleanly and clear deadline/flags */
  handle_stop();

  /* Reset the game board to the initial position */
  board_init(&engine_board);

  /* Clear per-game UCI state */
  last_moves_buf[0] = '\0';

  /* Clear transposition table to avoid cross-game bias */
  tt_free();
  tt_init();
  if (option_use_book) {
    book_unload();
    if (option_book_path[0] != '\0') {
      if (!book_load(option_book_path)) {
        log_message("Failed to load book from %s", option_book_path);
      } else {
        log_message("Loaded book from %s", option_book_path);
      }
    } else {
      /* Try default book in current working directory */
      if (!book_load(DEFAULT_BOOK_FILENAME)) {
        log_message(
            "Opening book not found at default '%s'; continuing without book",
            DEFAULT_BOOK_FILENAME);
      } else {
        log_message("Loaded default opening book: %s", DEFAULT_BOOK_FILENAME);
      }
    }
  }
  log_board_state();
}

/* Helper setters for setoption handling (file-scope to keep functions valid
 * in ISO C). */
static int set_option_int_named(const char *name_buf, const char *value_buf,
                                const char *opt_name, int *opt_var, int min,
                                int max, int default_if_empty)
    __attribute__((unused));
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
                                 const char *opt_name, int *opt_var)
    __attribute__((unused));
static int set_option_bool_named(const char *name_buf, const char *value_buf,
                                 const char *opt_name, int *opt_var) {
  if (strcasecmp(name_buf, opt_name) != 0) {
    return 0;
  }
  *opt_var = parse_bool_option(value_buf);
  log_message("Set option %s=%d", opt_name, *opt_var);
  return 1;
}

/* Small wrapper to apply a boolean option by name and run an optional
 * side-effect callback. Returns 1 if handled. */
static int apply_bool_option_with_cb(const char *name_buf,
                                     const char *value_buf,
                                     const char *opt_name, int *opt_var,
                                     void (*callback)(int)) {
  if (strcasecmp(name_buf, opt_name) != 0) {
    return 0;
  }
  *opt_var = parse_bool_option(value_buf);
  log_message("Set option %s=%d", opt_name, *opt_var);
  if (callback) {
    callback(*opt_var);
  }
  return 1;
}

/* Handler for DefaultDepth setoption with compile-time clamp. Returns 1
 * if handled. */
static int handle_setoption_default_depth(const char *name_buf,
                                          const char *value_buf) {
  if (strcasecmp(name_buf, "DefaultDepth") != 0) {
    return 0;
  }
  if (value_buf[0] == '\0') {
    option_default_depth = UCI_DEFAULT_DEPTH;
  } else {
    int parsed = atoi(value_buf);
    option_default_depth = parsed;
  }
  if (option_default_depth > MAX_SEARCH_DEPTH) {
    log_message("Setoption: DefaultDepth %d exceeds compile-time max %d; "
                "clamping to %d",
                option_default_depth, MAX_SEARCH_DEPTH, MAX_SEARCH_DEPTH);
    option_default_depth = MAX_SEARCH_DEPTH;
  }
  log_message("Set option DefaultDepth=%d", option_default_depth);
  return 1;
}

/* Helpers to extract 'name' and 'value' from a setoption command. These are
 * split to keep small, testable functions and reduce cognitive complexity in
 * the higher-level handler. */
static void extract_setoption_name(const char *command, char *name_buf,
                                   size_t name_bufsz) {
  const char *name_pos = strstr(command, "name");
  name_buf[0] = '\0';
  if (!name_pos) {
    return;
  }
  const char *value_pos = strstr(command, "value");
  if (value_pos) {
    ptrdiff_t ndiff = value_pos - (name_pos + NAME_KEYWORD_LEN);
    if (ndiff <= 0) {
      return;
    }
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
  } else {
    if (snprintf(name_buf, name_bufsz, "%s", name_pos + NAME_KEYWORD_LEN) < 0) {
      name_buf[0] = '\0';
    }
  }
}

static void extract_setoption_value(const char *command, char *value_buf,
                                    size_t value_bufsz) {
  const char *value_pos = strstr(command, "value");
  value_buf[0] = '\0';
  if (!value_pos) {
    return;
  }
  const char *val_ptr = value_pos + VALUE_KEYWORD_LEN;
  while (*val_ptr && isspace((unsigned char)*val_ptr)) {
    val_ptr++;
  }
  if (snprintf(value_buf, value_bufsz, "%s", val_ptr) < 0) {
    value_buf[0] = '\0';
  }
}

/* Apply UCI setoption commands for OwnBook/BookFile */
void handle_setoption(const char *command) {
  if (!command) {
    return;
  }
  char name_buf[NAME_BUF_SIZE];
  char value_buf[VALUE_BUF_SIZE];
  extract_setoption_name(command, name_buf, sizeof name_buf);
  extract_setoption_value(command, value_buf, sizeof value_buf);
  /* Normalize name/value (trim trailing whitespace in value) */
  size_t vlen = strlen(value_buf);
  while (vlen > 0 && isspace((unsigned char)value_buf[vlen - 1])) {
    value_buf[--vlen] = '\0';
  }
  int handled = 0;
  /* OwnBook */
  handled |=
      set_option_bool_named(name_buf, value_buf, "OwnBook", &option_use_book);
  /* A/B toggles with side-effect callbacks */
  if (!handled) {
    handled |= apply_bool_option_with_cb(
        name_buf, value_buf, "EnableDevelopmentHeuristics",
        &option_ucishowcurrline, search_set_enable_dev_heuristics);
  }
  if (!handled) {
    handled |= apply_bool_option_with_cb(
        name_buf, value_buf, "EnableOpeningCaptureScaling",
        &option_ucishowrefutations, search_set_enable_opening_capture_scaling);
  }
  if (!handled) {
    handled |= apply_bool_option_with_cb(
        name_buf, value_buf, "EnableMCTSOrdering", &option_uci_limit_strength,
        search_set_enable_mcts_ordering);
  }
  /* DefaultDepth */
  if (!handled) {
    handled |= handle_setoption_default_depth(name_buf, value_buf);
  }
  if (!handled) {
    if (strcasecmp(name_buf, "BookFile") == 0) {
      /* Copy path as-is; empty value clears it */
      if (value_buf[0] == '\0') {
        option_book_path[0] = '\0';
      } else {
        strncpy(option_book_path, value_buf, sizeof option_book_path - 1);
        option_book_path[sizeof option_book_path - 1] = '\0';
      }
      log_message("Set option BookFile=%s", option_book_path);
      handled = 1;
    }
  }
  (void)handled; /* ignore if unknown */
}
