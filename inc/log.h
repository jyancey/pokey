/**
 * @file log.h
 * @brief Centralized logging API
 *
 * Shared logging helpers extracted from `uci.c` so all modules can use a
 * single, thread-safe logging implementation.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_LOG_H
#define POKEY_LOG_H


/* Forward-declare struct Move so we avoid including board.h here; log.c
 * will include board.h for full definitions. */
#include "board.h"

/**
 * @brief Thread-safe logging helper used across the project.
 *
 * Writes to `pokey_engine.log` when possible; falls back to stderr.
 * Prefixes messages with a timestamp.
 *
 * @param format printf-style format string
 */
void log_message(const char *format, ...);

/**
 * @brief Log the current board state via the centralized logger
 */
void log_board_state(void);

/**
 * @brief Log a move via the centralized logger
 *
 * @param move pointer to Move to log
 */
void log_move(const Move *move);

#endif /* POKEY_LOG_H */
