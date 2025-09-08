/**
 * @file uci.h
 * @brief UCI protocol API
 *
 * Declarations for the UCI protocol handling and logging functions. The
 * UCI module parses commands provided via stdin, dispatches to handlers and
 * coordinates search execution and reporting.
 *
 * @author John Yancey
 * @copyright Copyright (C) 2025 John Yancey
 */
#ifndef UCI_H
#define UCI_H

#include "log.h"

/**
 * @brief Primary UCI input loop.
 *
 * Blocks reading stdin and dispatches UCI commands to internal handlers.
 */
void uci_loop(void);

/**
 * @brief Handle the UCI 'setoption' command.
 *
 * Parses the provided command string and updates engine options.
 */
void handle_setoption(const char *command);

/**
 * @brief Notify engine of a new game start via UCI
 */
void handle_ucinewgame(void);

/**
 * @brief Handle 'ponderhit' which resumes/continues a pondered search
 */
void handle_ponderhit(void);

/**
 * @brief Handle 'go' UCI command (exposed for integration tests)
 *
 * @param command full UCI 'go' command string
 */
void handle_go(const char *command);

/**
 * @brief Query whether a search is currently active
 *
 * @return non-zero if search is active, zero otherwise
 */
int uci_is_search_active(void);

/** Global control flag to request search interruption from other threads */
/* Use C11 _Atomic for the stop flag to avoid volatile-based races */
extern _Atomic int stop_search;

#endif
