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
void log_board_state(void);
void log_message(const char *format, ...);

/* Global control flag to request search interruption from other threads */
extern volatile int stop_search;

#endif
