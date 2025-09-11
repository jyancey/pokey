/* @(#)constants.h - Project-wide constants and buffer size definitions.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef POKEY_CONSTANTS_H
#define POKEY_CONSTANTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Buffer size used when printing a board into a string for logs or UI. */
#define BOARD_PRINT_BUF_SIZE 1024

/* Common UCI / parsing buffer sizes and keyword lengths shared across
 * multiple modules. */
#define UCI_INPUT_MAX 1024
#define FEN_BUF_SIZE 256
#define MOVES_BUF_SIZE 1024
#define UCI_MOVE_MAX 7
#define PROMO_TOKEN_LEN 5

#define DEPTH_KEYWORD_LEN 5
#define MOVETIME_KEYWORD_LEN 8
#define WTIME_KEYWORD_LEN 6
#define BTIME_KEYWORD_LEN 6
#define WINC_KEYWORD_LEN 5
#define BINC_KEYWORD_LEN 5
#define MOVESTOGO_KEYWORD_LEN 10

#define DEFAULT_MOVES_TO_GO 40
#define MAX_SEARCH_DEPTH 64
#define DECIMAL_BASE 10
#define TIME_STR_SIZE 64

#define BOARD_STR_SIZE BOARD_PRINT_BUF_SIZE

#define CMD_UCI_LEN 3
#define CMD_ISREADY_LEN 7
#define CMD_POSITION_LEN 8
#define CMD_GO_LEN 2
#define CMD_STOP_LEN 4
#define CMD_QUIT_LEN 4
#define CMD_PRINT_LEN 5
#define CMD_DEBUG_LEN 5
#define CMD_PONDERHIT_LEN 9

#define SEARCHMOVES_KEYWORD "searchmoves"
#define SEARCHMOVES_KEYWORD_LEN 11

#define NAME_BUF_SIZE 64
#define VALUE_BUF_SIZE 64

#define DEFAULT_SEARCH_DEPTH 20

#define MULTIPV_MAX 32
#define UCI_ELO_MIN 100
#define UCI_ELO_MAX 3000
#define DEFAULT_UCI_ELO 2000

#define HASH_MAX 1024
#define THREADS_MAX 32

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* POKEY_CONSTANTS_H */
