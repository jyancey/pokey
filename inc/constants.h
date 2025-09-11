/* @(#)constants.h - Project-wide constants and buffer size definitions.
 *
 * This file contains various constants and buffer size definitions used
 * throughout the project. These constants help maintain consistency and
 * avoid magic numbers in the code.
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef CONSTANTS_H
#define CONSTANTS_H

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
#define CMD_INFO_LEN 4
#define CMD_UCINEWGAME_LEN 9

#define SEARCHMOVES_KEYWORD "searchmoves"
#define SEARCHMOVES_KEYWORD_LEN 11

/* Setoption and option parsing keywords */
#define NAME_KEYWORD_LEN 5      /* "name" */
#define VALUE_KEYWORD_LEN 6     /* "value" */
#define SETOPTION_KEYWORD_LEN 9 /* "setoption" */

/* UCI parsing tokens and buffers */
#define FEN_PREFIX "fen "
#define MOVES_PREFIX "moves"
#define STARTPOS_TOKEN "startpos"
#define TOKEN_DELIMS " \t\n"
#define UCI_TOKEN_BUF_SIZE 64
#define MIN_MOVE_LEN 4
#define FILE_A 'a'
#define FILE_H 'h'
#define RANK_1 '1'
#define RANK_8 '8'
#define DIGIT_ZERO '0'

#define NAME_BUF_SIZE 64
#define VALUE_BUF_SIZE 64

#define DEFAULT_SEARCH_DEPTH 20
/* UCI default search depth and bounds — keep in sync with compile-time */
#define UCI_DEFAULT_DEPTH DEFAULT_SEARCH_DEPTH
/* Ensure UCI upper bound does not exceed the engine's compile-time max */
#define UCI_MAX_DEFAULT_DEPTH MAX_SEARCH_DEPTH

#define MULTIPV_MAX 32
#define UCI_ELO_MIN 100
#define UCI_ELO_MAX 3000
#define DEFAULT_UCI_ELO 2000

#define HASH_MAX 1024
#define THREADS_MAX 32

/* Opening book defaults */
#define BOOK_PATH_MAX 256
#define DEFAULT_BOOK_FILENAME "pokey.book"
#define BOOK_BUCKETS 4096U
#define BOOK_LINE_MAX 1024

/* Castling rights string buffer size for FEN emission */
#define CASTLING_RIGHTS_BUF_SIZE 8

/* Move encoding mask for promotions */
#define PROMO_MASK 0x07

/* Optional: PV print buffer for UCI info lines */
#define PV_PRINT_BUF_SIZE 256

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* CONSTANTS_H */
