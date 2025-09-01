/* @(#)test_stubs.c - Minimal test stubs for unit testing
 *
 * Small file that provides minimal symbol stubs used by the unit-test
 * harness (for example a no-op `uci_loop` and the `stop_search` flag).
 * These stubs keep the unit_tests executable linkable without the full
 * runtime I/O loop.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "uci.h"

/* Minimal test stubs (only keep symbols that are not provided by uci.c
 * when we link the real UCI implementation). When `uci.c` is linked into
 * the unit_tests binary, do not provide `uci_loop` or `handle_ponderhit`
 * here to avoid duplicate symbol errors. */

/* This file intentionally does not define engine globals (stop_search,
 * ponder_hit, uci_loop, etc.) when the real `uci.c` is linked into the
 * `unit_tests` binary. Leave this file present for very small test-only
 * helpers in the future, but don't define symbols that conflict with
 * the real engine implementation. */
