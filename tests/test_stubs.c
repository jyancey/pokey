#include "uci.h"

/* Minimal stubs for symbols used by the engine core during unit tests. */
volatile int stop_search = 0;

/* Provide a minimal uci_loop stub to avoid linking the full UCI loop. */
void uci_loop(void) { /* no-op for unit tests */ }
