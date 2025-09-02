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
 * @brief Primary UCI input loop (blocks reading stdin)
 */
void uci_loop(void);

/**
 * @brief Handle the initial 'uci' handshake command
 */
void handle_uci(void);

/**
 * @brief Respond to 'isready' command
 */
void handle_is_ready(void);

/**
 * @brief Handle 'position' command and update engine position
 *
 * @param command full UCI 'position' command string
 */
void handle_position(const char *command);

/**
 * @brief Handle 'go' command to start search
 *
 * @param command full UCI 'go' command string
 */
void handle_go(const char *command);

/**
 * @brief Request search stop
 */
void handle_stop(void);

/**
 * @brief Handle 'quit' command and cleanup
 */
void handle_quit(void);

/**
 * @brief Handle 'setoption' UCI command
 *
 * @param command full UCI 'setoption' command string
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
 * @brief Query whether a search is currently active
 *
 * @return non-zero if search is active, zero otherwise
 */
int uci_is_search_active(void);

/** Global control flag to request search interruption from other threads */
extern volatile int stop_search;

#endif
