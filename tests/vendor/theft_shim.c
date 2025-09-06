#include "theft.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long long local_theft_seed = 0;

unsigned long long theft_seed_from_env(void) {
  const char *env = getenv("THEFT_SEED");
  if (!env) {
    return 0;
  }
  char *end = NULL;
  unsigned long long s = strtoull(env, &end, 10);
  if (end == env) {
    return 0;
  }
  local_theft_seed = s;
  return s;
}

unsigned long long theft_used_seed(void) { return local_theft_seed; }
