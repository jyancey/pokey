/* @(#)uci.h - UCI protocol API
 *
 * Declarations for the UCI protocol handling and logging functions. The
 * UCI module parses commands provided via stdin, dispatches to handlers and
 * coordinates search execution and reporting.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef UCI_H
#define UCI_H

#include "log.h"

#ifdef __cplusplus
extern "C" {
#endif

void uci_loop(void);
void handle_setoption(const char *command);
void handle_ucinewgame(void);
void handle_ponderhit(void);
void handle_go(const char *command);
int uci_is_search_active(void);
int uci_time_exceeded(void);
/* Returns the last parsed moves string from the most recent 'position' cmd,
 * or an empty string if none. Ownership retained by UCI module. */
const char *uci_get_last_moves(void);
extern _Atomic int stop_search;

#ifdef __cplusplus
}
#endif

#endif /* UCI_H */
