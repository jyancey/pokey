/* @(#)main.c - Main entry point for Pokey(CLI + test runnerhooks).
 *
 * This module initializes small runtime resources and transfers control to
 * the UCI protocol loop implemented in `uci.c`. The file delegates most
 * functionality to other modules (board, search, uci) and remains intentionally
 * compact for testability.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "book.h"
#include "log.h"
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
  enum { DIAG_BUF_SZ = 256 };
  const mode_t DIAG_FILE_MODE = (mode_t)0644;
  struct stat stat_buf;
  int fstat_rc = fstat(STDOUT_FILENO, &stat_buf);
  int diagfd = open("/tmp/pokey_diag.log", O_WRONLY | O_CREAT | O_APPEND,
                    DIAG_FILE_MODE);
  if (diagfd >= 0) {
    char buf[DIAG_BUF_SZ];
    int len = snprintf(
        buf, sizeof(buf),
        "STARTUP: stdout_fno=%d fstat_ok=%d ino=%llu dev=%llu isatty=%d\n",
        STDOUT_FILENO, (fstat_rc == 0),
        (unsigned long long)(fstat_rc == 0 ? stat_buf.st_ino : 0),
        (unsigned long long)(fstat_rc == 0 ? stat_buf.st_dev : 0),
        isatty(STDOUT_FILENO));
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
  /* Attempt to load a default opening book from the current directory. */
  {
    const char *default_book = "simple.book";
    if (!book_load(default_book)) {
      log_message(
          "Opening book not found at default '%s'; continuing without book",
          default_book);
    } else {
      log_message("Loaded default opening book: %s", default_book);
    }
  }
  uci_loop();
  return 0;
}
