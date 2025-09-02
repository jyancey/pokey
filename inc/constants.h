/**
 * @file constants.h
 * @brief Shared project-wide constants and macros
 *
 * Central place for buffer sizes and other small compile-time constants
 * that need to be shared across multiple modules.
 */
#ifndef POKEY_CONSTANTS_H
#define POKEY_CONSTANTS_H

/* Buffer size used when printing a board into a string for logs or UI. */
#define BOARD_PRINT_BUF_SIZE 1024

/* Common UCI / parsing buffer sizes and keyword lengths shared across
 * multiple modules. Keeping these here avoids duplication and drift. */
#define UCI_INPUT_MAX 1024
#define FEN_BUF_SIZE 256
#define MOVES_BUF_SIZE 1024
#define UCI_MOVE_MAX 7
#define PROMO_TOKEN_LEN 5

/* Keyword lengths used when parsing UCI command tokens (e.g. "movetime").
 * These must match the literal keyword lengths used in UCI strings. */
#define DEPTH_KEYWORD_LEN 5
#define MOVETIME_KEYWORD_LEN 8
#define WTIME_KEYWORD_LEN 6
#define BTIME_KEYWORD_LEN 6
#define MOVESTOGO_KEYWORD_LEN 10

/* Time parsing / search defaults shared by uci_time.c and uci.c */
#define DEFAULT_MOVES_TO_GO 40
#define MAX_SEARCH_DEPTH 64
#define DECIMAL_BASE 10
#define TIME_STR_SIZE 64

/* Alias kept for compatibility with existing symbol BOARD_STR_SIZE */
#define BOARD_STR_SIZE BOARD_PRINT_BUF_SIZE

/* UCI command token lengths and small buffers used across multiple modules.
 * These are low-risk to centralize because they represent protocol literals. */
#define CMD_UCI_LEN 3
#define CMD_ISREADY_LEN 7
#define CMD_POSITION_LEN 8
#define CMD_GO_LEN 2
#define CMD_STOP_LEN 4
#define CMD_QUIT_LEN 4
#define CMD_PRINT_LEN 5
#define CMD_DEBUG_LEN 5
/* Ponderhit command length */
#define CMD_PONDERHIT_LEN 9

/* Keyword for limiting root moves in 'go' command */
#define SEARCHMOVES_KEYWORD "searchmoves"
#define SEARCHMOVES_KEYWORD_LEN 11

/* Buffers used for parsing setoption name/value fields */
#define NAME_BUF_SIZE 64
#define VALUE_BUF_SIZE 64

/* UCI/search defaults */
#define DEFAULT_SEARCH_DEPTH 20

/* Limits for advertised UCI options */
#define MULTIPV_MAX 32
#define UCI_ELO_MIN 100
#define UCI_ELO_MAX 3000
#define DEFAULT_UCI_ELO 2000

/* Engine limits */
#define HASH_MAX 1024
#define THREADS_MAX 32

#endif /* POKEY_CONSTANTS_H */
