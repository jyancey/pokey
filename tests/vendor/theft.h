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

#endif /* THEFT_H */
