/* @(#)test_stubs.c - Minimal test stubs for unit testing
 *
 * Small file that provides minimal symbol stubs used by the unit-test
 * harness (for example a no-op `uci_loop` and the `stop_search` flag).
 * These stubs keep the unit_tests executable linkable without the full
 * runtime I/O loop.
 *
 * Copyright (C) 2025 John
 */
#include "uci.h"

/* Minimal stubs for symbols used by the engine core during unit tests. */
volatile int stop_search = 0;

/* Provide a minimal uci_loop stub to avoid linking the full UCI loop. */
void uci_loop(void) { /* no-op for unit tests */ }
