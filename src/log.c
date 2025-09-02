/**
 * @file log.c
 * @brief Centralized logging implementation
 *
 * Implements thread-safe logging used by UCI and other modules.
 */
#include "board.h"
#include "log.h"
#include "constants.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

/* TIME_STR_SIZE is provided by constants.h */

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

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

  /* Write to file (if available) using a copy of args */
  if (log_file) {
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, log_file);
    }
    va_list args_file;
    va_copy(args_file, args);
    vfprintf(log_file, format, args_file);
    va_end(args_file);
    fputc('\n', log_file);
    fflush(log_file);
  } else {
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, stderr);
    }
    va_list args_err;
    va_copy(args_err, args);
    vfprintf(stderr, format, args_err);
    va_end(args_err);
    fputc('\n', stderr);
    fflush(stderr);
  }

#ifdef VERBOSE_UCI
  /* In verbose builds, echo logs to stderr (not stdout) to avoid
   * interleaving internal debug text with UCI protocol lines which are
   * emitted on stdout. GUIs expect only valid UCI on stdout. */
  if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
    fputs(timestr, stderr);
  }
  va_list args_out;
  va_copy(args_out, args);
  vfprintf(stderr, format, args_out);
  va_end(args_out);
  fputc('\n', stderr);
  fflush(stderr);
#endif

  /* Echo logs to stderr only when POKEY_DEBUG=1 to avoid noisy normal runs. */
  const char *dbg = getenv("POKEY_DEBUG");
  if (dbg && strcmp(dbg, "1") == 0) {
    if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
      fputs(timestr, stderr);
    }
    va_list args_dbg;
    va_copy(args_dbg, args);
    vfprintf(stderr, format, args_dbg);
    va_end(args_dbg);
    fputc('\n', stderr);
  }

  va_end(args);
  pthread_mutex_unlock(&log_mutex);
}

void log_board_state(void) {
  char board_str[BOARD_PRINT_BUF_SIZE];
  sprint_board(board_str, sizeof(board_str));
  log_message("Board state:\n%s", board_str);
}

void log_move(const Move *move) {
  if (!move) {
    return;
  }
  /* A Move with from_row == -1 represents an invalid move; skip logging */
  if (move->from_row == -1) {
    return;
  }
  log_message("Move: from (%d,%d) to (%d,%d)", move->from_row,
              move->from_col, move->to_row, move->to_col);
}

void uci_emit(const char *format, ...) {
  pthread_mutex_lock(&log_mutex);
  va_list args;
  va_start(args, format);
  vfprintf(stdout, format, args);
  va_end(args);
  fputc('\n', stdout);
  fflush(stdout);
  pthread_mutex_unlock(&log_mutex);
}
