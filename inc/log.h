/* @(#) log.h - Centralized logging API
 *
 * Thread-safe logging helpers used by the UCI frontend and internal code.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef LOG_H
#define LOG_H

#include "board.h"
#include <stdarg.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__) || defined(__clang__)
#define POKEY_FMT_CHECK(fmtpos, argpos)                                        \
  __attribute__((format(printf, fmtpos, argpos)))
#else
#define POKEY_FMT_CHECK(fmtpos, argpos)
#endif

/**
 * Log a formatted message to the engine log file (thread-safe).
 *
 * @param format printf-style format string.
 */
void log_message(const char *format, ...) POKEY_FMT_CHECK(1, 2);

/**
 * Emit a UCI-formatted line to stdout (thread-safe). This is used to send
 * protocol messages back to the GUI.
 */
void uci_emit(const char *format, ...) POKEY_FMT_CHECK(1, 2);

/* Low-level implementations that accept a va_list. Public wrappers above
 * forward to these functions; prototypes are provided for the linker. */
void log_message_impl(const char *format, va_list args) POKEY_FMT_CHECK(1, 0);
void uci_emit_impl(const char *format, va_list args) POKEY_FMT_CHECK(1, 0);

/**
 * Dump the current engine board to the log file.
 */
void log_board_state(void);

/**
 * Log a human-readable representation of a single move.
 */
void log_move(const Move *move);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LOG_H */
