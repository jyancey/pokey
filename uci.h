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

void uci_loop(void);
void handle_uci(void);
void handle_is_ready(void);
void handle_position(const char *command);
void handle_go(const char *command);
void handle_stop(void);
void handle_quit(void);
void handle_setoption(const char *command);
void handle_ucinewgame(void);
void handle_ponderhit(void);
int uci_is_search_active(void);
void log_board_state(void);
void log_message(const char *format, ...);

/* Global control flag to request search interruption from other threads */
extern volatile int stop_search;

#endif
