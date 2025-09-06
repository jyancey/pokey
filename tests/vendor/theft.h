/* Forwarder to upstream Theft's public header with a small wrapper so
 * we can attach a project-specific counterexample hook that writes a
 * lightweight `tests/last_repro.txt` file containing the failing trial seed
 * and a printed form of the first argument (when available).
 */
#ifndef POKEY_VENDOR_THEFT_H
#define POKEY_VENDOR_THEFT_H

/* Rename the upstream counterexample symbol while we include the upstream
 * header so we can provide a project wrapper with the original name. */
#define theft_print_counterexample theft_print_counterexample_upstream
#include "theft_upstream/inc/theft.h"
#undef theft_print_counterexample

/* Our wrapper - implemented in tests/vendor/theft_repro_hooks.c - will call
 * the upstream implementation (available as
 * `theft_print_counterexample_upstream`) and also write a reproducible
 * `tests/last_repro.txt` entry using the trial seed. */
enum theft_hook_counterexample_res
pokey_theft_counterexample(const struct theft_hook_counterexample_info *info,
                           void *env);

/* Make existing test code that assigns `cfg.hooks.counterexample =
 * theft_print_counterexample;` automatically use our wrapper. */
#define theft_print_counterexample pokey_theft_counterexample

#endif /* POKEY_VENDOR_THEFT_H */
