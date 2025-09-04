/* @(#)log.h - Centralized logging API
 *
 * Shared logging helpers extracted from `uci.c` so all modules can use a
 * single, thread-safe logging implementation.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef POKEY_LOG_H
#define POKEY_LOG_H

#include "board.h"

void log_message(const char *format, ...);
void log_board_state(void);
void log_move(const Move *move);
void uci_emit(const char *format, ...);

#endif /* POKEY_LOG_H */
