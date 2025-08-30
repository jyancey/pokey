/* uci.c - Implementation of UCI protocol handling
 *
 * This file contains functions to handle UCI commands, manage the search process,
 * and log relevant information for debugging and analysis.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <strings.h>
#include <time.h>
#include <pthread.h>
#include "uci.h"
#include "board.h"
#include "search.h"

/* Global variable to track search status */
static int search_active = 0;
volatile int stop_search = 0;
static pthread_t search_thread;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Engine options (example) */
static int option_hash = 16;
static int option_threads = 1;

/* Suppress warnings about unused engine options until they are implemented. */
static void use_engine_options(void)
{
    (void)option_hash;
    (void)option_threads;
}

/* Structure to pass parameters into the search thread */
typedef struct
{
    int depth;
    Board *board_copy;
} SearchParams;

/* Thread function that runs the search and prints bestmove */
static void *search_thread_func(void *arg)
{
    SearchParams params = *(SearchParams *)arg;
    Board *thread_board_ptr = params.board_copy;
    free(arg);

    log_message("Search thread started (depth=%d)", params.depth);

    /* thread_board_ptr is a heap-allocated Board belonging to this thread. Pass it directly. */
    Move best_move = find_best_move(thread_board_ptr, params.depth);

    if (!stop_search)
    {
        char uci_move[7];
        if (best_move.from_row == -1)
        {
            strcpy(uci_move, "none");
        }
        else
        {
            char promo_char = '\0';
            if (best_move.promotion != 0)
            {
                switch (best_move.promotion & 0x07)
                {
                case ROOK:
                    promo_char = 'r';
                    break;
                case BISHOP:
                    promo_char = 'b';
                    break;
                case KNIGHT:
                    promo_char = 'n';
                    break;
                case QUEEN:
                    promo_char = 'q';
                    break;
                }
            }

            if (promo_char != '\0')
                snprintf(uci_move, sizeof(uci_move), "%c%c%c%c%c", 'a' + best_move.from_col, '8' - best_move.from_row, 'a' + best_move.to_col, '8' - best_move.to_row, promo_char);
            else
                snprintf(uci_move, sizeof(uci_move), "%c%c%c%c", 'a' + best_move.from_col, '8' - best_move.from_row, 'a' + best_move.to_col, '8' - best_move.to_row);
        }

        log_message("Search thread best move: %s", uci_move);
        printf("bestmove %s\n", uci_move);
        fflush(stdout);
    }
    else
    {
        log_message("Search thread ended due to stop request");
    }

    /* Free the heap-allocated Board owned by this thread */
    if (thread_board_ptr)
        free(thread_board_ptr);
    search_active = 0;
    stop_search = 0;
    return NULL;
}

void uci_loop(void)
{
    char input[1024];

    while (1)
    {
        if (!fgets(input, sizeof(input), stdin))
        {
            break;
        }

        /* Remove newline */
        input[strcspn(input, "\n")] = 0;

        /* Log the command */
        log_message("Received command: %s", input);

        /* Parse command */
        if (strncmp(input, "uci", 3) == 0)
        {
            handle_uci();
        }
        else if (strncmp(input, "isready", 7) == 0)
        {
            handle_is_ready();
        }
        else if (strncmp(input, "position", 8) == 0)
        {
            handle_position(input);
        }
        else if (strncmp(input, "go", 2) == 0)
        {
            handle_go(input);
        }
        else if (strncmp(input, "stop", 4) == 0)
        {
            handle_stop();
        }
        else if (strncmp(input, "quit", 4) == 0)
        {
            handle_quit();
        }
        else if (strncmp(input, "print", 5) == 0)
        {
            print_board();
        }
        else if (strncmp(input, "debug", 5) == 0)
        {
            /* Debug command - just echo it */
            printf("debug: %s\n", input);
            fflush(stdout);
        }
    }
}

void handle_uci(void)
{
    log_message("Handling UCI command");
    printf("id name Pokey Engine\n");
    printf("id author YanceyPantsy\n");
    /* Advertise options so GUIs can set them */
    printf("option name Hash type spin default %d min 1 max 1024\n", option_hash);
    printf("option name Threads type spin default %d min 1 max 32\n", option_threads);
    printf("uciok\n");
    /* Suppress unused variable warnings until options are implemented. */
    use_engine_options();
    fflush(stdout);
}

void handle_is_ready(void)
{
    log_message("Handling isready command");
    printf("readyok\n");
    fflush(stdout);
}

void handle_position(const char *command)
{
    log_message("Handling position command: %s", command);

    const char *moves_start = strstr(command, "moves");

    /* Parse position command */
    if (strstr(command, "startpos"))
    {
        init_board();
        log_message("Initialized board with start position");
    }
    else if (strstr(command, "fen"))
    {
        const char *fen_start = strstr(command, "fen") + 4; /* Skip "fen " */
        char fen_buffer[256];

        if (moves_start)
        {
            /* FEN is between "fen " and " moves" */
            size_t len = moves_start - fen_start;
            /* Trim trailing whitespace */
            while (len > 0 && isspace((unsigned char)fen_start[len - 1]))
            {
                len--;
            }
            if (len < sizeof(fen_buffer))
            {
                strncpy(fen_buffer, fen_start, len);
                fen_buffer[len] = '\0'; /* Ensure null termination */
                load_fen(fen_buffer);
                log_message("Initialized board with FEN: %s", fen_buffer);
            }
            else
            {
                log_message("FEN string too long to parse.");
            }
        }
        else
        {
            /* No "moves" part, the rest of the command is the FEN */
            load_fen(fen_start);
            log_message("Initialized board with FEN: %s", fen_start);
        }
    }

    /* Parse moves if present */
    if (moves_start)
    {
        /* Advance pointer past "moves" and any whitespace */
        const char *p = moves_start + 5;
        while (*p && isspace((unsigned char)*p))
        {
            p++;
        }

        /* Create a mutable copy for strtok */
        char moves_buffer[1024];
        strncpy(moves_buffer, p, sizeof(moves_buffer) - 1);
        moves_buffer[sizeof(moves_buffer) - 1] = '\0';

        log_message("Parsing moves: %s", moves_buffer);

        char *move_token = strtok(moves_buffer, " \t\n");
        while (move_token != NULL)
        {
            if (strlen(move_token) < 4)
            {
                log_message("Skipping invalid move token: %s", move_token);
                move_token = strtok(NULL, " \t\n");
                continue;
            }

            int from_col = move_token[0] - 'a';
            int from_row = '8' - move_token[1];
            int to_col = move_token[2] - 'a';
            int to_row = '8' - move_token[3];

            int promotion_piece_type = 0;
            if (strlen(move_token) == 5)
            {
                switch (tolower((unsigned char)move_token[4]))
                {
                case 'q':
                    promotion_piece_type = QUEEN;
                    break;
                case 'r':
                    promotion_piece_type = ROOK;
                    break;
                case 'b':
                    promotion_piece_type = BISHOP;
                    break;
                case 'n':
                    promotion_piece_type = KNIGHT;
                    break;
                }
            }

            /* Read current globals into a Board and construct the move from it */
            Board cur;
            board_from_globals(&cur);

            Move move = {.from_row = from_row, .from_col = from_col, .to_row = to_row, .to_col = to_col, .piece = cur.squares[from_row][from_col], .captured_piece = cur.squares[to_row][to_col], .promotion = promotion_piece_type, .prev_castling_rights = cur.castling_rights, .prev_en_passant_sq = cur.en_passant_sq};

            /* Apply the move to a temporary Board copy and then copy the updated
             * state back into the global arrays so the rest of the program sees
             * the move. */
            Board tmp;
            board_copy(&tmp, &cur);
            board_make_move(&tmp, &move);
            for (int r = 0; r < BOARD_SIZE; r++)
                for (int c = 0; c < BOARD_SIZE; c++)
                    board[r][c] = tmp.squares[r][c];

            current_player = tmp.current_player;
            castling_rights = tmp.castling_rights;
            en_passant_sq = tmp.en_passant_sq;
            move_token = strtok(NULL, " \t\n");
        }
        log_board_state();
    }
}

void handle_go(const char *command)
{
    log_message("Handling go command: %s", command);

    /* Default depth for search */
    int depth = 20;

    /* Parse depth if specified in command */
    const char *depth_pos = strstr(command, "depth");
    if (depth_pos)
    {
        /* Extract the number after "depth" */
        char *endptr;
        int parsed_depth = strtol(depth_pos + 5, &endptr, 10);
        if (parsed_depth > 0 && parsed_depth <= 10)
        {
            depth = parsed_depth;
        }
    }

    if (search_active)
    {
        log_message("Search already active, ignoring 'go' request");
        return;
    }

    /* Launch search in a background thread */
    search_active = 1;
    stop_search = 0;

    log_message("Starting search (background) with depth %d", depth);

    /* Allocate a heap Board copy and populate it from globals; the thread will own it */
    Board *thread_board = malloc(sizeof(Board));
    if (!thread_board)
    {
        log_message("Failed to allocate Board for search thread");
        search_active = 0;
        return;
    }
    board_from_globals(thread_board);

    SearchParams *params = malloc(sizeof(SearchParams));
    if (!params)
    {
        free(thread_board);
        search_active = 0;
        return;
    }
    params->depth = depth;
    params->board_copy = thread_board;
    if (pthread_create(&search_thread, NULL, search_thread_func, params) != 0)
    {
        log_message("Failed to create search thread");
        search_active = 0;
        free(params);
        free(thread_board);
    }
}

void handle_stop(void)
{
    log_message("Handling stop command");

    if (search_active)
    {
        stop_search = 1;
        /* Wait for thread to finish */
        pthread_join(search_thread, NULL);
        log_message("Search stopped and thread joined");
        printf("info string Search stopped by user\n");
        fflush(stdout);
    }
    else
    {
        log_message("No active search to stop");
    }
}

void handle_quit(void)
{
    log_message("Handling quit command");
    if (search_active)
    {
        stop_search = 1;
        pthread_join(search_thread, NULL);
    }
    exit(0);
}

void handle_setoption(const char *command)
{
    log_message("handle_setoption: %s", command);
    /* Parse commands like: setoption name Hash value 32 */
    const char *name_pos = strstr(command, "name");
    const char *value_pos = strstr(command, "value");
    if (!name_pos)
        return;

    char name_buf[64] = {0};
    char value_buf[64] = {0};
    if (value_pos)
    {
        size_t name_len = value_pos - (name_pos + 5);
        if (name_len >= sizeof(name_buf))
            name_len = sizeof(name_buf) - 1;
        strncpy(name_buf, name_pos + 5, name_len);
        name_buf[name_len] = '\0';

        /* skip value keyword and whitespace */
        const char *v = value_pos + 6;
        while (*v && isspace((unsigned char)*v))
            v++;
        strncpy(value_buf, v, sizeof(value_buf) - 1);
    }
    else
    {
        strncpy(name_buf, name_pos + 5, sizeof(name_buf) - 1);
    }

    /* Trim trailing spaces */
    for (int i = (int)strlen(name_buf) - 1; i >= 0 && isspace((unsigned char)name_buf[i]); i--)
        name_buf[i] = '\0';
    for (int i = (int)strlen(value_buf) - 1; i >= 0 && isspace((unsigned char)value_buf[i]); i--)
        value_buf[i] = '\0';

    if (strcasecmp(name_buf, "Hash") == 0)
    {
        int v = atoi(value_buf);
        if (v > 0)
            option_hash = v;
        log_message("Set option Hash=%d", option_hash);
    }
    else if (strcasecmp(name_buf, "Threads") == 0)
    {
        int v = atoi(value_buf);
        if (v > 0)
            option_threads = v;
        log_message("Set option Threads=%d", option_threads);
    }
    else
    {
        log_message("Unknown option: %s", name_buf);
    }
}

void handle_ucinewgame(void)
{
    log_message("handle_ucinewgame called");
    /* Reset internal caches, TT, history if implemented. */
}

/* Logging functions */
void log_message(const char *format, ...)
{
    static FILE *log_file = NULL;

    /* Open log file if not already open */
    pthread_mutex_lock(&log_mutex);
    if (log_file == NULL)
    {
        log_file = fopen("pokey_engine.log", "w");
        if (log_file == NULL)
        {
            /* If we can't open log file, just print to stderr */
            fprintf(stderr, "Warning: Could not open log file\n");
            fflush(stdout);
        }
    }

    /* Get current time */
    time_t now = time(NULL);
    struct tm *local_time = localtime(&now);

    /* Print timestamp */
    if (log_file)
    {
        fprintf(log_file, "[%04d-%02d-%02d %02d:%02d:%02d] ",
                local_time->tm_year + 1900,
                local_time->tm_mon + 1,
                local_time->tm_mday,
                local_time->tm_hour,
                local_time->tm_min,
                local_time->tm_sec);
    }
    else
    {
        fprintf(stderr, "[%04d-%02d-%02d %02d:%02d:%02d] ",
                local_time->tm_year + 1900,
                local_time->tm_mon + 1,
                local_time->tm_mday,
                local_time->tm_hour,
                local_time->tm_min,
                local_time->tm_sec);
    }

    /* Print formatted message */
    va_list args;
    va_start(args, format);

    if (log_file)
    {
        vfprintf(log_file, format, args);
        fprintf(log_file, "\n");
        fflush(log_file);
    }
    else
    {
        vfprintf(stderr, format, args);
        fprintf(stderr, "\n");
        fflush(stderr);
    }

    va_end(args);
    pthread_mutex_unlock(&log_mutex);
}

void log_board_state(void)
{
    char board_str[1024];
    sprint_board(board_str, sizeof(board_str));
    log_message("Board state:\n%s", board_str);
}

void log_move(Move move)
{
    log_message("Move: from (%d,%d) to (%d,%d)", move.from_row, move.from_col, move.to_row, move.to_col);
}
