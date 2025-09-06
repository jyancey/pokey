/* @(#)uci_move.c - UCI move formatting helpers
 *
 * Small helpers to convert internal Move representations into UCI string
 * notation and vice-versa.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci_move.h"
#include "board.h"
#include <stdio.h>
#include <string.h>

#ifndef PROMO_MASK
#define PROMO_MASK 0x07
#endif

/* Convert a Move into UCI move string placed into buf (NUL-terminated).
 * bufsize must be at least 5 to contain "a1a1\0" and 6 for promotions.
 */
void format_uci_move(const Move *move, char *buf, size_t bufsize) {
  if (!buf || bufsize == 0) {
    return;
  }
  buf[0] = '\0';

  if (!move) {
    return;
  }

  if (move->from_row == -1) {
    /* Null move */
    if (bufsize > 4) {
      int snprintf_rc = snprintf(buf, bufsize, "0000");
      if (snprintf_rc < 0) {
        buf[0] = '\0';
      }
    } else if (bufsize > 0) {
      buf[0] = '\0';
    }
    return;
  }

  char promo_char = '\0';

  if (move->promotion != 0) {
    switch (move->promotion & PROMO_MASK) {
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
    default:
      promo_char = '\0';
      break;
    }
  }

  if (promo_char != '\0') {
    /* snprintf will NUL-terminate if bufsize>0; check for errors */
    int snprintf_rc = snprintf(
        buf, bufsize, "%c%c%c%c%c", 'a' + move->from_col,
        (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
        (char)('0' + (BOARD_SIZE - move->to_row)), promo_char);
    if (snprintf_rc < 0 && bufsize > 0) {
      buf[0] = '\0';
    }
  } else {
    int snprintf_rc =
        snprintf(buf, bufsize, "%c%c%c%c", 'a' + move->from_col,
                 (char)('0' + (BOARD_SIZE - move->from_row)),
                 'a' + move->to_col, (char)('0' + (BOARD_SIZE - move->to_row)));
    if (snprintf_rc < 0 && bufsize > 0) {
      buf[0] = '\0';
    }
  }
}
