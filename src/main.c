/**
 * @file main.c
 * @brief Main entry point for the Pokey chess engine (CLI + test runner hooks).
 *
 * This module initializes small runtime resources and transfers control to
 * the UCI protocol loop implemented in `uci.c`. The file delegates most
 * functionality to other modules (board, search, uci) and remains intentionally
 * compact for testability.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

/* Write a small, guaranteed diagnostic record to /tmp so we can inspect
 * the process's stdout file descriptor state even when stdout/stderr are
 * redirected by the test harness. This uses low-level write(2) and does
 * not depend on stdio. */
static void write_startup_diag(void) {
  struct stat st;
  int r = fstat(STDOUT_FILENO, &st);
  int diagfd = open("/tmp/pokey_diag.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (diagfd >= 0) {
    char buf[256];
    int len = snprintf(
        buf, sizeof(buf),
        "STARTUP: stdout_fno=%d fstat_ok=%d ino=%llu dev=%llu isatty=%d\n",
        STDOUT_FILENO, (r == 0), (unsigned long long)(r == 0 ? st.st_ino : 0),
        (unsigned long long)(r == 0 ? st.st_dev : 0), isatty(STDOUT_FILENO));
    /* snprintf returns negative on error; ensure we don't cast a negative
     * length to size_t when calling write(). */
    if (len > 0) {
      write(diagfd, buf, (size_t)len);
    }
    close(diagfd);
  }
}

int main(void) {
  write_startup_diag();
  setvbuf(stdout, NULL, _IONBF, 0);
  uci_loop();
  return 0;
}
