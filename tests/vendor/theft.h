/* Minimal subset of Theft's public API vendored for Pokey tests.
 * This is a tiny, self-contained shim sufficient for basic property
 * trials. It intentionally omits advanced generator helpers; add more
 * of Theft if you want richer generators later.
 */
#ifndef THEFT_H
#define THEFT_H

#include "board.h"
#include "board_move.h"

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
/* Seed the internal RNG. If `seed` is 0 the function will auto-seed.
 * Returns the seed value actually used (non-zero when successful). */
unsigned long long theft_seed(unsigned long long seed);
unsigned long long theft_rand64(void);
unsigned int theft_rand_uniform(unsigned int upper);
/* Read THEFT_SEED environment variable (decimal) and seed the RNG.
 * Returns the seed used (0 if auto-seeded). */
unsigned long long theft_seed_from_env(void);
/* Retrieve the seed that was used to initialize the RNG (or 0 if not set).
 */
unsigned long long theft_used_seed(void);

/* Helper to print a minimal replay snippet for a failing case: outputs a
 * FEN string for the board and a textual move description plus the seed.
 */
void theft_report_failing_case(const Board *board, const Move *move, unsigned long long seed);

#endif /* THEFT_H */
