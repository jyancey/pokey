# Tests Framework (quick guide)

This repo uses a simple, consistent convention for unit test sources so they're easy to find and run.

## Naming convention

- Test source files: `*_test.c` (singular). Examples: `legal_test.c`, `make_unmake_test.c`, `castling_rights_test.c`.
- Each test file exposes a single public entrypoint the test runner calls: `int run_<stem>_test(void);` (for example `run_make_unmake_test()`).
- The top-level test runner is `tests/test_runner.c` which calls these `run_*_test()` functions in a stable order.

## How to run the full test suite

Build and run the combined test runner (this links the engine code and the tests into one binary):

```sh
make unit_tests
./unit_tests
```

## Where to find a failing reproduction

- When a property fails, the project counterexample hook writes a single-line artifact to `tests/last_repro.txt` with the trial seed and a short FEN/board + move hint. This makes it easy to reproduce failures on CI.

## Run a single test or property

There are two convenient ways to run a single test:

### 1) Use `DEBUG_PROP` (recommended when supported by the test)

Many test files include a small runtime shortcut: if the environment variable `DEBUG_PROP` matches the property name, the test will invoke the property directly (in-process) and print debug output. This is the fastest way to run a single property without rebuilding.

Example: run just the `make_unmake_property` debugging path

```sh
DEBUG_PROP=make_unmake_property ./unit_tests
```

Notes:

- The exact property name to use for `DEBUG_PROP` appears in the test source (e.g. `cfg.name = "make_unmake_property"`), or in the debug branch in the file (look for `DEBUG_PROP` checks).
- The debug path usually sets `cfg.fork.enable = 0` so hooks like the repro writer are visible in-process.

### 2) Invoke the `run_*_test()` function directly (compile a tiny driver)

If you prefer to call the `run_*_test()` function directly (for example to integrate into a debugger or to run a single test binary), create a small driver and link it with the engine/test support sources.

Example driver (save as `tests/run_one.c`):

```c
#include "test_decls.h"

int main(void) {
    return run_make_unmake_test(); /* replace with any run_*_test() */
}
```

Build a single-test binary (example command — mirrors the `unit_tests` link line but only includes the single test file):

```sh
clang -std=c23 -O2 -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc \
  src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c \
  src/search.c src/mcts.c src/search_helpers.c src/uci.c src/log.c src/uci_move.c \
  src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c \
  tests/make_unmake_test.c tests/run_one.c -o run_make_unmake_test

./run_make_unmake_test
```

(Adjust the listed source files to match the Makefile if you want an identical link set; the above is a minimal example.)

## Tips and troubleshooting

- If a property fails and you want to reproduce it, inspect `tests/last_repro.txt` (seed + board/move snapshot) and use that seed with a debug run or by setting `cfg.seed` in the test code.
- Use `VERBOSE_UCI=1` when building (via `make`) to get more UCI logging if you're debugging UCI-related tests.

If you want, I can add a Makefile helper target to build a `run_one` binary automatically given a `TEST` name (e.g. `make run_one TEST=make_unmake`).
# Tests (quick guide)

This repo uses a simple, consistent convention for unit test sources so they're easy to find and run.

Naming convention

- Test source files: `*_test.c` (singular). Examples: `legal_test.c`, `make_unmake_test.c`, `castling_rights_test.c`.
- Each test file exposes a single public entrypoint the test runner calls: `int run_<stem>_test(void);` (for example `run_make_unmake_test()`).
- The top-level test runner is `tests/test_runner.c` which calls these `run_*_test()` functions in a stable order.

How to run the full test suite

Build and run the combined test runner (this links the engine code and the tests into one binary):

```sh
make unit_tests
./unit_tests
```

Where to find a failing reproduction

- When a property fails, the project counterexample hook writes a single-line artifact to `tests/last_repro.txt` with the trial seed and a short FEN/board + move hint. This makes it easy to reproduce failures on CI.

Run a single test or property

There are two convenient ways to run a single test:

1) Use `DEBUG_PROP` (recommended when supported by the test)

- Many test files include a small runtime shortcut: if the environment variable `DEBUG_PROP` matches the property name, the test will invoke the property directly (in-process) and print debug output. This is the fastest way to run a single property without rebuilding.

Example: run just the `make_unmake_property` debugging path

```sh
DEBUG_PROP=make_unmake_property ./unit_tests
```

Notes:
- The exact property name to use for `DEBUG_PROP` appears in the test source (e.g. `cfg.name = "make_unmake_property"`), or in the debug branch in the file (look for `DEBUG_PROP` checks).
- The debug path usually sets `cfg.fork.enable = 0` so hooks like the repro writer are visible in-process.

2) Invoke the `run_*_test()` function directly (compile a tiny driver)

If you prefer to call the `run_*_test()` function directly (for example to integrate into a debugger or to run a single test binary), create a small driver and link it with the engine/test support sources.

Example driver (save as `tests/run_one.c`):

```c
#include "test_decls.h"

int main(void) {
    return run_make_unmake_test(); /* replace with any run_*_test() */
}
```

Build a single-test binary (example command — mirrors the `unit_tests` link line but only includes the single test file):

```sh
clang -std=c23 -O2 -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc \
  src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c \
  src/search.c src/mcts.c src/search_helpers.c src/uci.c src/log.c src/uci_move.c \
  src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c \
  tests/make_unmake_test.c tests/run_one.c -o run_make_unmake_test

./run_make_unmake_test
```

(Adjust the listed source files to match the Makefile if you want an identical link set; the above is a minimal example.)

Tips and troubleshooting

- If a property fails and you want to reproduce it, inspect `tests/last_repro.txt` (seed + board/move snapshot) and use that seed with a debug run or by setting `cfg.seed` in the test code.
- Use `VERBOSE_UCI=1` when building (via `make`) to get more UCI logging if you're debugging UCI-related tests.

If you want, I can add a Makefile helper target to build a `run_one` binary automatically given a `TEST` name (e.g. `make run_one TEST=make_unmake`) — say the word and I'll add it.
