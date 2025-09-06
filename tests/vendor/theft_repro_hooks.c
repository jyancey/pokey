#include "board.h"
#include "theft.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Helper: convert a Move to simple coordinate string like e2e4 or e7e8q for
 * promotions. The caller ensures buf is large enough (recommended 8+).
 */
/* Buffer sizes for reproducible outputs. */
#define REPRO_BOARD_BUF 1024
#define REPRO_MOVE_BUF 32

static void move_to_coord(const Move *movep, char *buf, size_t n) {
  if (n == 0) {
    return;
  }
  /* columns: 0 -> 'a', rows: 0 -> rank 8 so convert accordingly */
  int from_file = movep->from_col;
  int from_rank = BOARD_SIZE - movep->from_row;
  int to_file = movep->to_col;
  int to_rank = BOARD_SIZE - movep->to_row;
  if ((size_t)snprintf(buf, n, "%c%d%c%d", 'a' + from_file, from_rank,
                       'a' + to_file, to_rank) >= n) {
    /* truncated, ensure NUL termination */
    buf[n - 1] = '\0';
  }
  if (movep->promotion) {
    size_t len = strlen(buf);
    if (len + 2 < n) {
      /* promotion piece as lowercase letter (q, r, b, n) */
      buf[len] = (char)tolower('A' + (movep->promotion - 1));
      buf[len + 1] = '\0';
    }
  }
}

/* Wrapper that calls the upstream counterexample printer, then writes a
 * simple reproducible line to tests/last_repro.txt using the trial seed and
 * the printed form of the first argument (if any). This removes the need for
 * the ad-hoc `theft_shim.c` that parsed THEFT_SEED from the environment.
 */

enum theft_hook_counterexample_res
pokey_theft_counterexample(const struct theft_hook_counterexample_info *info,
                           void *env) {
  (void)env;
  /* Basic counterexample writer: print a short summary to stdout and
   * write `tests/last_repro.txt` with the trial seed and a textual form
   * of the first argument when a print callback is available. This is
   * intentionally lightweight compared to the upstream printer. */
  unsigned long long seed = (unsigned long long)info->trial_seed;

  /* Minimal stdout header for failing trial. */
  fprintf(stdout, "COUNTEREXAMPLE: prop=%s trial=%zu seed=%llu\n",
          info->prop_name ? info->prop_name : "<anon>", info->trial_id, seed);

  /* Write reproducible artifact: try to print FEN-like board snapshot and
   * the move in coordinate notation when available. Fall back to printing
   * the first argument via its print callback. */
  FILE *outp = fopen("tests/last_repro.txt", "w");
  if (outp) {
    char board_buf[REPRO_BOARD_BUF] = {0};
    /* If arg0 is a Board (best-effort), use sprint_board to capture a
     * textual snapshot. Otherwise, fall back to the type_info print.
     */
    if (info->arity >= 1 && info->type_info && info->type_info[0] &&
        info->args) {
      /* Heuristic: many properties pass a Board* as the first arg. If the
       * size looks like Board, attempt to sprint it. We can't reliably
       * inspect the dynamic type, so try-catch via known API: call
       * sprint_board assuming arg0 points to Board.
       */
      sprint_board((const Board *)info->args[0], board_buf, sizeof(board_buf));
    }

    /* Default move text empty; if arg1 is a Move, format it. Also try to
     * produce a crude SAN-like indicator using piece/promotion if helpers
     * are available. We prefer coordinate string (e2e4) and append a
     * promotion letter when appropriate. */
    char move_buf[REPRO_MOVE_BUF] = {0};
    char san_buf[REPRO_MOVE_BUF] = {0};
    if (info->arity >= 2 && info->type_info && info->type_info[1] &&
        info->args) {
      const Move *mv = (const Move *)info->args[1];
      move_to_coord(mv, move_buf, sizeof(move_buf));
      /* crude SAN: if promotion, append =Q/R/B/N */
      if (mv->promotion) {
        size_t L = strlen(move_buf);
        if (L + 2 < sizeof(san_buf)) {
          san_buf[0] = '\0';
          strncpy(san_buf, move_buf, sizeof(san_buf) - 1);
          size_t len = strlen(san_buf);
          san_buf[len] = '=';
          san_buf[len + 1] = (char)tolower('A' + (mv->promotion - 1));
          san_buf[len + 2] = '\0';
        }
      }
    }

    /* Coalesce board_buf to a single-line representation by replacing newlines
     * with \n so the CI artifact stays one line and is easy to grep. */
    char board_one_line[REPRO_BOARD_BUF] = {0};
    if (board_buf[0]) {
      size_t oi = 0;
      for (size_t i = 0;
           board_buf[i] != '\0' && oi + 2 < sizeof(board_one_line); ++i) {
        if (board_buf[i] == '\n') {
          if (oi + 2 >= sizeof(board_one_line)) {
            break;
          }
          board_one_line[oi++] = '\\';
          board_one_line[oi++] = 'n';
        } else if (board_buf[i] == '\\') {
          if (oi + 2 >= sizeof(board_one_line)) {
            break;
          }
          board_one_line[oi++] = '\\';
          board_one_line[oi++] = '\\';
        } else {
          board_one_line[oi++] = board_buf[i];
        }
      }
      board_one_line[sizeof(board_one_line) - 1] = '\0';
    }

    /* Write the single-line artifact: prefer FEN/board, then move coord and SAN
     * (if present), then seed. */
    if (board_one_line[0]) {
      fprintf(outp, "REPRO: FEN_OR_BOARD=\"%s\" ", board_one_line);
    }
    if (move_buf[0]) {
      fprintf(outp, "MOVE=%s ", move_buf);
      if (san_buf[0]) {
        fprintf(outp, "SAN=%s ", san_buf);
      }
    }
    fprintf(outp, "SEED=%llu\n", seed);

    /* If we couldn't produce board/move text, fall back to printing arg0
     * with the provided print callback for extra debugging information.
     */
    if (!board_buf[0] && info->arity >= 1 && info->type_info &&
        info->type_info[0] && info->type_info[0]->print && info->args) {
      fprintf(outp, "ARG0:\n");
      info->type_info[0]->print(outp, info->args[0], info->type_info[0]->env);
      fprintf(outp, "\n");
    }

    fclose(outp);
  }

  return THEFT_HOOK_COUNTEREXAMPLE_CONTINUE;
}
