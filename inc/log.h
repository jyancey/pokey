/* @(#)log.h - Centralized logging API
 *
 * Shared logging helpers extracted from `uci.c` so all modules can use a
 * single, thread-safe logging implementation.
 */
#ifndef POKEY_LOG_H
#define POKEY_LOG_H


/* Forward-declare struct Move so we avoid including board.h here; log.c
 * will include board.h for full definitions. */
#include "board.h"

/* Thread-safe logging helper used across the project. Writes to
 * `pokey_engine.log` when possible; falls back to stderr. Prefixes
 * messages with a timestamp. */
void log_message(const char *format, ...);

/* Helpers that build on log_message */
void log_board_state(void);
void log_move(const Move *move);

#endif /* POKEY_LOG_H */
