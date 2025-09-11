/* @(#)log.c - Centralized logging implementation (thread-safe helpers).
 *
 * Implements thread-safe logging used by UCI and other modules.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "log.h"
#include "board.h"
#include "constants.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* Separate mutex for file logging vs UCI stdout emission. Using a single
 * mutex for both previously allowed long-running file I/O to block UCI
 * stdout emission which can cause the GUI to appear unresponsive. Split
 * into two mutexes so stdout writes remain responsive even when log
 * file I/O is busy. */
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t uci_mutex = PTHREAD_MUTEX_INITIALIZER;

/**
 * @brief Emit a UCI-formatted message to stdout (thread-safe).
 *
 * @param format The format string for the UCI message.
 * @param ... Additional arguments for the format string.
 */
void uci_emit(const char *format, ...) {
  pthread_mutex_lock(&uci_mutex);
  va_list args;
  va_start(args, format);
  vfprintf(stdout, format, args);
  va_end(args);
  fputc('\n', stdout);
  fflush(stdout);
  pthread_mutex_unlock(&uci_mutex);
}

/**
 * @brief Write a log message to the log file.
 *
 * @param msg The log message to write.
 * @param len The length of the log message.
 */
static void write_log_file(const char *msg, size_t len) {
  FILE *logf = fopen("pokey_engine.log", "a");
  if (logf) {
    fwrite(msg, 1, len, logf);
    fclose(logf);
  } else {
    // Fallback: print to stderr if log file can't be opened
    fwrite(msg, 1, len, stderr);
  }
}

/**
 * @brief Format the current timestamp into a string.
 *
 * @param buf The buffer to write the formatted timestamp to.
 * @param buflen The size of the buffer.
 */
static void format_timestamp(char *buf, size_t buflen) {
  time_t now = time(NULL);
  struct tm local_time;
  localtime_r(&now, &local_time);
  int snprintf_rc = snprintf(buf, buflen, "[%04d-%02d-%02d %02d:%02d:%02d] ",
                             local_time.tm_year + 1900, local_time.tm_mon + 1,
                             local_time.tm_mday, local_time.tm_hour,
                             local_time.tm_min, local_time.tm_sec);
  if (snprintf_rc < 0 && buflen > 0) {
    /* On formatting error, emit a short placeholder timestamp */
    if (buflen > 1) {
      buf[0] = '[';
      buf[1] = ']';
      buf[2] = '\0';
    } else {
      buf[0] = '\0';
    }
  }
}

/**
 * @brief Format a log message with a timestamp.
 *
 * @param outbuf The buffer to write the formatted log message to.
 * @param outbuf_size The size of the output buffer.
 * @param format The format string for the log message.
 * @param args The variable argument list containing the log message parameters.
 * @return The length of the formatted log message, or 0 on error.
 */
static int format_log_message(char *outbuf, size_t outbuf_size,
                              const char *format, va_list args) {
  char timestr[TIME_STR_SIZE];
  format_timestamp(timestr, sizeof(timestr));
  int offset = snprintf(outbuf, outbuf_size, "%s", timestr);
  if (offset < 0 || (size_t)offset >= outbuf_size) {
    return 0;
  }
  int msglen;
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#pragma clang diagnostic ignored "-Wsign-conversion"
#endif
  msglen =
      vsnprintf(outbuf + offset, outbuf_size - (size_t)offset, format, args);
#ifdef __clang__
#pragma clang diagnostic pop
#endif
  if (msglen < 0) {
    return offset;
  }
  offset += msglen;
  if ((size_t)offset < outbuf_size - 1) {
    outbuf[offset++] = '\n';
    outbuf[offset] = '\0';
  } else {
    outbuf[outbuf_size - 2] = '\n';
    outbuf[outbuf_size - 1] = '\0';
    offset = (int)(outbuf_size - 1);
  }
  return offset;
}

/*
 * Externally-visible implementations that accept a va_list.
 * Other modules call these symbols directly; provide definitions so the
 * linker can resolve them (prototypes are in inc/log.h).
 */
void log_message_impl(const char *format, va_list args) {
  pthread_mutex_lock(&log_mutex);
  char outbuf[BOARD_PRINT_BUF_SIZE];
  va_list args_copy;
  va_copy(args_copy, args);
  int msglen = format_log_message(outbuf, sizeof(outbuf), format, args_copy);
  va_end(args_copy);
  if (msglen > 0) {
    write_log_file(outbuf, (size_t)msglen);
  }
  pthread_mutex_unlock(&log_mutex);
}

void uci_emit_impl(const char *format, va_list args) {
  pthread_mutex_lock(&uci_mutex);
  vfprintf(stdout, format, args);
  fputc('\n', stdout);
  fflush(stdout);
  pthread_mutex_unlock(&uci_mutex);
}

/**
 * @brief Log a formatted message to the log file (thread-safe).
 *
 * Prepends a timestamp and writes to pokey_engine.log. Falls back to stderr on
 * error.
 */
void log_message(const char *format, ...) {
  pthread_mutex_lock(&log_mutex);
  char outbuf[BOARD_PRINT_BUF_SIZE];
  va_list args;
  va_start(args, format);
  int msglen = format_log_message(outbuf, sizeof(outbuf), format, args);
  va_end(args);
  if (msglen > 0) {
    write_log_file(outbuf, (size_t)msglen);
  }
  pthread_mutex_unlock(&log_mutex);
}

/**
 * @brief Log a move in a human-readable format.
 *
 * @param move Pointer to the Move instance to log.
 */
void log_move(const Move *move) {
  if (!move) {
    return;
  }
  /* A Move with from_row == -1 represents an invalid move; skip logging */
  if (move->from_row == -1) {
    return;
  }
  log_message("Move: from (%d,%d) to (%d,%d)", move->from_row, move->from_col,
              move->to_row, move->to_col);
}

/**
 * @brief Log the current board state.
 */
void log_board_state(void) {
  char board_str[BOARD_PRINT_BUF_SIZE];
  sprint_board(&engine_board, board_str, sizeof(board_str));
  log_message("Board state:\n%s", board_str);
}
