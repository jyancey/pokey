#ifndef POKEY_THEFT_ADAPTER_H
#define POKEY_THEFT_ADAPTER_H

#include <stdint.h>

/* Legacy thin adapter API used by existing tests. Implemented on top
 * of upstream Theft API. */

/* Seed theft's global PRNG; 0 means auto-seed. Returns the seed used. */
uint64_t pokey_theft_seed(uint64_t seed);

/* Return the seed used or 0 if not set. */
uint64_t pokey_theft_used_seed(void);

/* Return a uniform uint32 < upper */
uint32_t pokey_theft_rand_uniform(uint32_t upper);

/* Initialize the adapter (called before tests start). */
void pokey_theft_init(void);

/* Legacy functions expected by existing tests (forwarded to adapter).
 * Providing prototypes here avoids -Wmissing-prototypes when compiling. */
uint64_t theft_seed_from_env(void);
uint64_t theft_used_seed(void);
unsigned int theft_rand_uniform(unsigned int upper);

#endif
