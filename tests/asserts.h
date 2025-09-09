/* Minimal in-repo test assertions to avoid an external dependency.
 *
 * Notes:
 * - These macros assume the test function defines a local `int failures`
 *   variable (the existing test runner pattern uses this). When an assertion
 *   fails the macro prints a diagnostic to stderr and increments `failures`.
 * - This is intentionally small and portable; later we can replace it with a
 *   richer test harness if desired.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef TEST_ASSERTS_H
#define TEST_ASSERTS_H

#include <stdio.h>

/* Primary assertion: on failure print file/line/expression and increment
 * the local `failures` counter in the calling test. Tests in this repo
 * generally follow the pattern: `int failures = 0;` so this keeps the
 * integration trivial. */
#define TEST_ASSERT(expr)                                                      \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "ASSERT FAILED: %s:%d: %s\n", __FILE__, __LINE__,        \
              #expr);                                                          \
      failures++;                                                              \
    }                                                                          \
  } while (0)

/* Non-fatal expectation -- same behavior for now. */
#define TEST_EXPECT(expr) TEST_ASSERT(expr)

/* Run a property trial using the vendored theft implementation. The
 * `prop` argument should be a function matching `int prop(void *arg, void
 * *state)` and return 1 on success, 0 on failure. `trials` controls how many
 * random runs to perform. On failure this macro prints a diagnostic and
 * increments the local `failures` counter.
 */
#ifdef THEFT_H
#include "vendor/theft.h"
#define PROPERTY_TRIAL(prop, arg, trials)                                      \
  do {                                                                         \
    int _theft_res =                                                           \
        theft_run_trials((theft_property)(prop), (arg), (trials));             \
    if (_theft_res != 0) {                                                     \
      fprintf(stderr, "PROPERTY FAILED: %s:%d: %s (failing trial=%d)\n",       \
              __FILE__, __LINE__, #prop, _theft_res);                          \
      failures++;                                                              \
    }                                                                          \
  } while (0)
#else
/* If Theft isn't available, the macro evaluates the property once. */
#define PROPERTY_TRIAL(prop, arg, trials)                                      \
  do {                                                                         \
    if (!(prop)((arg), NULL)) {                                                \
      fprintf(stderr, "PROPERTY FAILED (single run): %s:%d: %s\n", __FILE__,   \
              __LINE__, #prop);                                                \
      failures++;                                                              \
    }                                                                          \
  } while (0)
#endif

#endif /* TEST_ASSERTS_H */
