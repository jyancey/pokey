/*
 * @file mcts_deadline_test.c
 * @brief Regression test: ensure mcts_score_children returns promptly under
 * a tight budget (protects deadline/watchdog regressions).
 */

#include "board.h"
#include "mcts.h"
#include "movegen.h"
#include "test_decls.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Simple FEN with low branching to keep test deterministic */
static const char *FEN_SIMPLE = "8/8/8/8/8/8/4K3/4k3 w - - 0 1";

int run_mcts_deadline_test(void) {
  Board brd;
  if (board_from_fen(&brd, FEN_SIMPLE) != 0) {
    printf("FAIL: could not parse FEN\n");
    return 1;
  }

  MoveList mlist;
  move_list_init(&mlist);
  if (!moves(&brd, &mlist)) {
    printf("FAIL: move generation failed\n");
    return 1;
  }

  size_t child_count = mlist.count;
  float *scores = (float *)mcts_arena_alloc(sizeof(float) * child_count);
  if (!scores) {
    printf("FAIL: alloc scores\n");
    move_list_free(&mlist);
    return 1;
  }

  /* Set an extremely small budget to exercise early-exit paths */
  int saved_root = mcts_get_root_budget();
  mcts_set_root_budget(1); /* allow 1 iteration only */

  mcts_reset_iteration();
  memset(scores, 0, sizeof(float) * child_count);

  struct timespec ts_start;
  struct timespec ts_end;
  clock_gettime(CLOCK_MONOTONIC, &ts_start);
  mcts_score_children(&brd, &mlist, 1, scores);
  clock_gettime(CLOCK_MONOTONIC, &ts_end);

  /* Restore global budget */
  mcts_set_root_budget(saved_root);

  const long MS_PER_SEC = 1000L;
  const long NS_PER_MS = 1000000L;
  long elapsed_ms = ((ts_end.tv_sec - ts_start.tv_sec) * MS_PER_SEC) +
                    ((ts_end.tv_nsec - ts_start.tv_nsec) / NS_PER_MS);

  /* We expect mcts to finish quickly with 1 iteration; fail if >200ms */
  const long MCTS_MAX_MS = 200L;
  if (elapsed_ms > MCTS_MAX_MS) {
    printf("FAIL: mcts took too long: %ld ms\n", elapsed_ms);
    mcts_arena_reset();
    move_list_free(&mlist);
    return 1;
  }

  printf("PASS: mcts deadline test elapsed=%ld ms\n", elapsed_ms);
  mcts_arena_reset();
  move_list_free(&mlist);
  return 0;
}
