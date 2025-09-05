/* Minimal Theft-like implementation for running simple property trials.
 * Not a complete Theft replacement; intended only to provide randomized
 * trials for early property-based tests in Pokey.
 */
#include "theft.h"
#include <stdlib.h>
#include <stdint.h>

/* Minimal xorshift64* RNG for reproducible randomness when seeded. */
static unsigned long long theft_rng_state = 0;

void theft_seed(unsigned long long seed) {
  if (seed == 0) {
    /* Auto-seed using libc rand fallback; user should supply a seed for
     * reproducibility. */
  theft_rng_state = (((unsigned long long)rand() << 32) ^ (unsigned long long)rand());
  } else {
    theft_rng_state = seed;
  }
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
  if (upper == 0) { return 0;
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
  if (end == env) { return 0;
}
  theft_seed(seed);
  return seed;
}

int theft_run_trials(theft_property prop, void *arg, size_t trials) {
  /* Ensure RNG is at least initialized; allow THEFT_SEED to control it. */
  if (theft_rng_state == 0) {
    theft_seed_from_env();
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
