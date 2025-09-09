/* Integration-style test: start a real search thread in ponder mode and
 * signal ponderhit to verify threaded behavior end-to-end. This test runs
 * the actual search thread code (uci.c) and uses real search implementation.
 *
 * This test is intentionally simple: it starts a search at small depth and
 * then signals ponderhit after a short sleep to ensure the search proceeds.
 *
 * Copyright (C) 2025 John Yancey
 */

#include "board.h"
#include "test_decls.h"
#include "theft.h"
#include "uci.h"
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static enum theft_trial_res integration_ponder_property(struct theft *ctx,
                                                        void *env) {
  (void)ctx;
  (void)env;
  /* Prepare a simple position (startpos) in the engine_board and then call
   * handle_go with 'ponder' so it creates a real search thread. We'll wait a
   * short time and then call handle_ponderhit to resume the search. */
  board_from_fen(&engine_board, "startpos");

  /* Launch search as if GUI sent: go depth 2 ponder */
  handle_go("go depth 2 ponder");

  /* Sleep briefly to allow search thread to enter ponder wait */
  sleep(1);

  /* Signal ponderhit */
  handle_ponderhit();

  /* Wait for the search to finish by polling uci_is_search_active(). */
  const int MAX_TRIES = 50;
  const useconds_t SLEEP_US = 100000U; /* 100ms */
  int tries = 0;
  while (uci_is_search_active() && tries < MAX_TRIES) {
    usleep(SLEEP_US);
    tries++;
  }

  if (uci_is_search_active()) {
    printf("FAIL: search still active after wait\n");
    return THEFT_TRIAL_FAIL;
  }

  printf("PASS: integration ponder flow completed\n");
  return THEFT_TRIAL_PASS;
}

int run_integration_ponder_test(void) {
  struct theft_run_config cfg = {0};
  cfg.name = "integration_ponder_property";
  cfg.prop1 = integration_ponder_property;
  static struct theft_type_info ti_copy = {0};
  theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti_copy);
  cfg.type_info[0] = &ti_copy;
  cfg.hooks.counterexample = theft_print_counterexample;
  cfg.hooks.trial_post = theft_hook_trial_post_print_result;
  cfg.fork.enable = false;
  cfg.trials = 1;
  enum theft_run_res res = theft_run(&cfg);
  return (res == THEFT_RUN_PASS) ? 0 : 1;
}
