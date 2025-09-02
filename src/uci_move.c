/**
 * @file uci_move.c
 * @brief UCI move formatting helpers
 *
 * Small helpers to convert internal Move representations into UCI string
 * notation and vice-versa. Kept independent to allow reuse by tests and
 * the UCI protocol layer without pulling in large dependencies.
 *
 * @copyright Copyright (C) 2025 John Yancey
 */
#include "uci_move.h"
#include "board.h"
#include <stdio.h>
#include <string.h>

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
      snprintf(buf, bufsize, "0000");
    } else if (bufsize > 0) {
      buf[0] = '\0';
    }
    return;
  }

  char promo_char = '\0';
  /* local promo mask mirrors uci.c/board convention */
#ifndef PROMO_MASK
#define PROMO_MASK 0x07
#endif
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
    /* snprintf will NUL-terminate if bufsize>0; guard done above */
    snprintf(buf, bufsize, "%c%c%c%c%c", 'a' + move->from_col,
             (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
             (char)('0' + (BOARD_SIZE - move->to_row)), promo_char);
  } else {
    snprintf(buf, bufsize, "%c%c%c%c", 'a' + move->from_col,
             (char)('0' + (BOARD_SIZE - move->from_row)), 'a' + move->to_col,
             (char)('0' + (BOARD_SIZE - move->to_row)));
  }
}
