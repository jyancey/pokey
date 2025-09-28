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

void log_message(const char *format, ...) POKEY_FMT_CHECK(1, 2);
void uci_emit(const char *format, ...) POKEY_FMT_CHECK(1, 2);
void log_message_impl(const char *format, va_list args) POKEY_FMT_CHECK(1, 0);
void uci_emit_impl(const char *format, va_list args) POKEY_FMT_CHECK(1, 0);
void log_board_state(void);
void log_move(const Move *move);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LOG_H */
