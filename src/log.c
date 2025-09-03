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
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

/* TIME_STR_SIZE is provided by constants.h */

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Logging uses per-call fopen/fwrite; no persistent log_fd is kept. */

/* Initialize log_fd on first use. Returns the fd to use (>=0). */
/* Note: logging now uses per-call fopen/fwrite; the older ensure_log_fd
 * helper was removed to avoid unused-code warnings. */

void log_message(const char *format, ...) {
  pthread_mutex_lock(&log_mutex);
  /* Use stdio fopen/fprintf per-call to write the engine log. Using FILE*
   * avoids surprising fd aliasing: fopen opens a separate FILE stream which
   * won't alias stdout. fopen+fprintf+fclose is sufficiently fast for
   * diagnostic logging and simplifies correctness. */
  FILE *logf = fopen("pokey_engine.log", "a");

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

  /* Write to engine log via log_fd (guaranteed to be non-negative) or
   * to stderr if log_fd is STDERR_FILENO. Use a stack buffer and write(2)
   * to avoid FILE* semantics that could alias stdout. */
  char outbuf[1024];
  int outoff = 0;
  if (timestr_len > 0 && timestr_len < (int)sizeof(timestr)) {
    int n = snprintf(outbuf + outoff, sizeof(outbuf) - outoff, "%s", timestr);
    if (n > 0) outoff += n;
  }
  if (outoff < (int)sizeof(outbuf)) {
    va_list args_file;
    va_copy(args_file, args);
    int n = vsnprintf(outbuf + outoff, sizeof(outbuf) - outoff, format, args_file);
    va_end(args_file);
    if (n > 0) outoff += n;
  }
  if (outoff < (int)sizeof(outbuf)) {
    outbuf[outoff++] = '\n';
  } else {
    /* Ensure newline at end even if truncated */
    outbuf[sizeof(outbuf) - 1] = '\n';
    outoff = sizeof(outbuf);
  }
  /* Write the assembled buffer to the log fd (or stderr fallback) */
  if (logf) {
    /* DEBUG: report fileno and inode info to stderr for diagnosis */
  int lfno = fileno(logf);
  struct stat st_logf;
  if (fstat(lfno, &st_logf) == 0) {
      /* write low-level diag record so it can't be accidentally redirected */
      int diagfd = open("/tmp/pokey_diag.log", O_WRONLY | O_CREAT | O_APPEND, 0600);
      if (diagfd >= 0) {
        char diagbuf[256];
        int dlen = snprintf(diagbuf, sizeof(diagbuf),
                            "DIAG: logf=1 fileno=%d ino=%llu dev=%llu\n",
                            lfno, (unsigned long long)st_logf.st_ino,
                            (unsigned long long)st_logf.st_dev);
        write(diagfd, diagbuf, (size_t)dlen);
        close(diagfd);
      }
    }
    /* Write using stdio to the log file. Ignore fprintf errors. */
    fwrite(outbuf, 1, (size_t)outoff, logf);
    fflush(logf);
    fclose(logf);
  } else {
    /* If fopen failed, fall back to writing to stderr. */
    fprintf(stderr, "DBG: fopen failed, writing to stderr\n");
    fwrite(outbuf, 1, (size_t)outoff, stderr);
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
