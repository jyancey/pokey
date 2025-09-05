/* Minimal subset of Theft's public API vendored for Pokey tests.
 * This is a tiny, self-contained shim sufficient for basic property
 * trials. It intentionally omits advanced generator helpers; add more
 * of Theft if you want richer generators later.
 */
#ifndef THEFT_H
#define THEFT_H

#include <stddef.h>

typedef int theft_trial_res;

/* A property function should return 1 for success and 0 for failure. */
typedef int (*theft_property)(void *arg, void *state);

/* Run `trials` attempts of the given property. Returns 0 on success,
 * non-zero on failure. */
int theft_run_trials(theft_property prop, void *arg, size_t trials);

/* Deterministic RNG helpers for reproducible trials.
 * - theft_seed(seed): seed the internal RNG (0 means auto-seed).
 * - theft_rand64(): returns next 64-bit random value.
 * - theft_rand_uniform(upper): returns uniform [0, upper) using internal RNG.
 */
void theft_seed(unsigned long long seed);
unsigned long long theft_rand64(void);
unsigned int theft_rand_uniform(unsigned int upper);
/* Read THEFT_SEED environment variable (decimal) and seed the RNG.
 * Returns the seed used (0 if auto-seeded). */
unsigned long long theft_seed_from_env(void);

#endif /* THEFT_H */
