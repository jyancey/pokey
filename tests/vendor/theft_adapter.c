/* @(#)theft_adapter.c - Adapter layer to use the Theft.
 *
 * This allows tests to use a single PRNG source and seed
 * for both Pokey and Theft.
 *
 * Copyright(C) 2025 John Yancey
 */
#include "theft_adapter.h"
#include "theft.h"
#include "theft_random.h"
#include "theft_run.h"
#include "theft_types.h"
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct theft *global_theft = NULL;
static uint64_t global_seed = 0;
static pthread_mutex_t theft_lock = PTHREAD_MUTEX_INITIALIZER;

/* Minimal dummy property used when initializing a theft context for the
 * adapter. It will never be executed; it's only supplied so that
 * `theft_run_init` accepts the config and allocates a valid `struct theft`.
 */
static enum theft_trial_res pokey_adapter_dummy_prop(struct theft *t,
                                                     void *arg) {
  (void)t;
  (void)arg;
  return THEFT_TRIAL_PASS;
}

void pokey_theft_init(void) {
  /* No-op; theft_run_init will initialize the context when needed. */
}

uint64_t pokey_theft_seed(uint64_t seed) {
  pthread_mutex_lock(&theft_lock);
  if (global_theft == NULL) {
    struct theft_run_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    struct theft *theft_ctx = NULL;
    cfg.name = "pokey_adapter";
    /* Use a dummy single-argument property and a builtin uint8 type_info
     * so that theft_run_init allocates a valid `struct theft` with an
     * initialized PRNG. The property will never be run. */
    cfg.prop1 = pokey_adapter_dummy_prop;
    static struct theft_type_info ti0 = {0};
    theft_copy_builtin_type_info(THEFT_BUILTIN_uint8_t, &ti0);
    cfg.type_info[0] = &ti0;
    cfg.seed = (theft_seed)seed;
    enum theft_run_init_res init_res = theft_run_init(&cfg, &theft_ctx);
    if (init_res == THEFT_RUN_INIT_OK) {
      global_theft = theft_ctx;
      global_seed = seed;
    }
  } else {
    /* Re-seed existing theft PRNG */
    theft_random_set_seed(global_theft, seed);
    global_seed = seed;
  }
  pthread_mutex_unlock(&theft_lock);
  return global_seed;
}

uint64_t pokey_theft_used_seed(void) { return global_seed; }

uint32_t pokey_theft_rand_uniform(uint32_t upper) {
  if (upper == 0) {
    return 0;
  }
  uint64_t bits = 0;
  if (global_theft == NULL) {
    /* initialize with time-based seed */
    pokey_theft_seed((uint64_t)theft_seed_of_time());
  }
  /* theft_random returns 64 random bits; use modulo for simplicity. */
  bits = theft_random(global_theft);
  return (uint32_t)(bits % (uint64_t)upper);
}

/* Legacy names expected by existing test code. */
uint64_t theft_seed_from_env(void) {
  /* Try to read THEFT_SEED env var and use pokey_theft_seed; if not set,
     return 0. */
  const char *env_val = getenv("THEFT_SEED");
  if (!env_val) {
    return 0;
  }
  const int STRTOULL_BASE = 10;
  uint64_t parsed_seed = (uint64_t)strtoull(env_val, NULL, STRTOULL_BASE);
  pokey_theft_seed(parsed_seed);
  return parsed_seed;
}

uint64_t theft_used_seed(void) { return pokey_theft_used_seed(); }

unsigned int theft_rand_uniform(unsigned int upper) {
  return pokey_theft_rand_uniform(upper);
}
