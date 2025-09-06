/* Minimal Theft-like implementation for running simple property trials.
 * Not a complete Theft replacement; intended only to provide randomized
 * trials for early property-based tests in Pokey.
 */
#include "theft.h"
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal xorshift64* RNG for reproducible randomness when seeded. */
static unsigned long long theft_rng_state = 0;
static unsigned long long theft_initial_seed = 0;

unsigned long long theft_seed(unsigned long long seed) {
  unsigned long long used = seed;
  if (used == 0) {
    /* Auto-seed using libc rand fallback; user should supply a seed for
     * reproducibility. */
    used = (((unsigned long long)rand() << 32) ^ (unsigned long long)rand());
  }
  theft_rng_state = used;
  theft_initial_seed = used;
  /* Log the seed so CI/test logs include the reproducible seed. */
  fprintf(stderr, "THEFT: using seed %llu\n", used);
  return used;
}

unsigned long long theft_rand64(void) {
  if (theft_rng_state == 0) {
    /* lazy auto-seed */
    theft_seed(0);
  }
  unsigned long long x = theft_rng_state;
  x ^= x >> 12;
  x ^= x << 25;
  x ^= x >> 27;
  theft_rng_state = x;
  return x * 2685821657736338717ULL;
}

unsigned int theft_rand_uniform(unsigned int upper) {
  if (upper == 0) {
    return 0;
  }
  unsigned long long r = theft_rand64();
  return (unsigned int)(r % upper);
}

unsigned long long theft_seed_from_env(void) {
  const char *env = getenv("THEFT_SEED");
  if (!env) {
    return 0;
  }
  unsigned long long seed = 0;
  char *end = NULL;
  seed = strtoull(env, &end, 10);
  if (end == env) {
    return 0;
  }
  theft_seed(seed);
  theft_initial_seed = seed;
  return seed;
}

unsigned long long theft_used_seed(void) { return theft_initial_seed; }

/* Helper: produce a FEN-like string for the board and a move string, then
 * print a concise replay hint (FEN + move + seed) so failures can be
 * reproduced. */
void theft_report_failing_case(const Board *board, const Move *move,
                               unsigned long long seed) {
  if (!board) {
    return;
  }
  char fen[256];
  char *p = fen;
  /* piece placement */
  for (int r = 0; r < BOARD_SIZE; ++r) {
    int empty = 0;
    for (int c = 0; c < BOARD_SIZE; ++c) {
      int piece = board->squares[r][c];
      if (piece == EMPTY) {
        empty++;
      } else {
        if (empty > 0) {
          p += sprintf(p, "%d", empty);
          empty = 0;
        }
        char ch = '?';
        int type = piece & PIECE_TYPE_MASK;
        int color = piece & (WHITE | BLACK);
        switch (type) {
        case PAWN:
          ch = 'p';
          break;
        case KNIGHT:
          ch = 'n';
          break;
        case BISHOP:
          ch = 'b';
          break;
        case ROOK:
          ch = 'r';
          break;
        case QUEEN:
          ch = 'q';
          break;
        case KING:
          ch = 'k';
          break;
        default:
          ch = '?';
        }
        if (color == WHITE) {
          ch = (char)toupper((unsigned char)ch);
        }
        *p++ = ch;
      }
    }
    if (empty > 0) {
      p += sprintf(p, "%d", empty);
    }
    if (r != BOARD_SIZE - 1) {
      *p++ = '/';
    }
  }
  /* side to move */
  p += sprintf(p, " %c ", board->current_player == WHITE ? 'w' : 'b');
  /* castling rights */
  int cr = board->castling_rights;
  if (cr == 0) {
    p += sprintf(p, "- ");
  } else {
    if (cr & CASTLE_WHITE_KING) {
      p += sprintf(p, "K");
    }
    if (cr & CASTLE_WHITE_QUEEN) {
      p += sprintf(p, "Q");
    }
    if (cr & CASTLE_BLACK_KING) {
      p += sprintf(p, "k");
    }
    if (cr & CASTLE_BLACK_QUEEN) {
      p += sprintf(p, "q");
    }
    p += sprintf(p, " ");
  }
  /* en-passant */
  if (board->en_passant_sq == EP_NONE) {
    p += sprintf(p, "- ");
  } else {
    int er = board->en_passant_sq / BOARD_SIZE;
    int ec = board->en_passant_sq % BOARD_SIZE;
    p += sprintf(p, "%c%d ", 'a' + ec, BOARD_SIZE - er);
  }
  /* half/fullmove counters */
  p += sprintf(p, "%d %d", board->halfmove_clock, board->fullmove_number);

  /* move string */
  char movebuf[32] = "";
  if (move) {
    char f = 'a' + move->from_col;
    int fr = BOARD_SIZE - move->from_row;
    char t = 'a' + move->to_col;
    int tr = BOARD_SIZE - move->to_row;
    sprintf(movebuf, "%c%d%c%d", f, fr, t, tr);
    if (move->promotion) {
      char prom = 'q';
      switch (move->promotion) {
      case QUEEN:
        prom = 'q';
        break;
      case ROOK:
        prom = 'r';
        break;
      case BISHOP:
        prom = 'b';
        break;
      case KNIGHT:
        prom = 'n';
        break;
      }
      size_t len = strlen(movebuf);
      movebuf[len] = prom;
      movebuf[len + 1] = '\0';
    }
  }

  unsigned long long used = seed ? seed : theft_initial_seed;
  fprintf(stdout, "REPRO: FEN=\"%s\" MOVE=%s SEED=%llu\n", fen,
          move ? movebuf : "-", used);

  /* Also write the same line to tests/last_repro.txt so CI can collect it as
   * an artifact. Overwrite previous contents. */
  FILE *f = fopen("tests/last_repro.txt", "w");
  if (f) {
    fprintf(f, "REPRO: FEN=\"%s\" MOVE=%s SEED=%llu\n", fen,
            move ? movebuf : "-", used);
    fclose(f);
  }
}

int theft_run_trials(theft_property prop, void *arg, size_t trials) {
  /* Ensure RNG is at least initialized; allow THEFT_SEED to control it. */
  if (theft_rng_state == 0) {
    unsigned long long auto_seed = theft_seed_from_env();
    if (auto_seed == 0) {
      /* No env var set; perform an auto-seed and log it */
      theft_seed(0);
    }
  }
  for (size_t i = 0; i < trials; ++i) {
    /* In a full implementation we'd generate inputs; here we call the
     * property with a NULL state and let the property itself pull from
     * rand()/other helpers in tests. */
    int ok = prop(arg, NULL);
    if (!ok) {
      return (int)(i + 1); /* non-zero indicates the failing trial */
    }
  }
  return 0;
}
