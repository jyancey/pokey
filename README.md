# Pokey — A Small Poorly Krafted Chess Engine

Pokey is a small, single-binary chess engine implemented in C for learning and experimentation. It now uses the NegaScout (Principal Variation Search) algorithm for move selection, which is a more efficient variant of alpha-beta search.


This repository contains the engine sources (`src/`), public headers
(`inc/`), unit tests (`tests/`), and an on-disk Doxygen build under
`docs/doxygen/` (generated, not tracked).

## Features

- NegaScout (Principal Variation Search) algorithm for efficient move selection
- Iterative deepening
- UCI protocol support
- Fast board evaluation
- Simple, readable C codebase
- Optional MCTS-based move ordering prior (disabled by default). See docs/How_It_Works.md for details on the delta-based reward mapping used to avoid saturation.

- Safety hardening and refactors (recent)

  - The MCTS ordering code received a focused refactor to extract small helpers for UCT selection and budget loops to improve clarity and reduce function complexity. See `docs/How_It_Works.md` → "Recent implementation notes" for details.
  - Defensive hardening was applied across the codebase: pointer-difference computations now use `ptrdiff_t` before any unsigned casts, and snprintf/vsnprintf return values are checked to avoid casting negative returns into `size_t`. The per-thread arena alloc helper records malloc fallbacks and frees them on reset to avoid leaks under constrained memory.

## Requirements

- clang (or a C compiler compatible with C23)
- GNU Make
- (optional) AddressSanitizer for debugging: supported via `unit_tests_asan`
- (optional) Doxygen to generate API documentation

## Useful Makefile targets

- `make` — build the engine (`pokey`)
- `make unit_tests` — build the combined unit test runner
- `make unit_tests_asan` — build ASAN-enabled test runner
- `make docs` — run Doxygen and write HTML to `docs/doxygen`
- `make docs-clean` — remove generated docs
- `make clean` / `make real-clean` — remove build artifacts

## Quick build

Build the engine:

```bash
make
```

## Tests

Unit tests live under `tests/`. The test runner (`tests/test_runner.c`) is
used to execute suites. See the `Makefile` for the stable list of test
sources that are included in the runner.

Build and run the test runner (fast tests):

```bash
make unit_tests
./unit_tests
```

Build and run ASAN-enabled tests (useful for debugging memory issues):

```bash
make unit_tests_asan
./unit_tests_asan
```

## Generate documentation (Doxygen)

The repository includes a `Doxyfile`. To generate HTML docs locally:

```bash
make docs
```

The generated HTML is written to `docs/doxygen/html/index.html`.
If you need to remove the generated docs locally:

```bash
make docs-clean
```

Note: `docs/doxygen/` is ignored by `.gitignore` to avoid committing
generated files. If docs were previously committed, remove them with:

```bash
git rm -r --cached docs/doxygen || true
git commit -m "Remove generated Doxygen output" || true
```

## Contributing

- Keep header files (`inc/*.h`) as the source of truth for public API
  documentation (Doxygen picks these up).
- Keep implementation comments short to avoid duplicated Doxygen tags
  (headers should document parameters and return values).

## License

See the top-level copyright headers in each source file.

## Using

Pawn Appetit (GUI) setup

- In Pawn Appetit, add a new engine and select UCI as the protocol.
- Point the engine path to the built `pokey` executable (absolute path is safest).
- Set the engine command-line to the executable only (no extra args required).
- After starting the engine in the GUI it will query options; recommended defaults:
  - Hash: 32 (or larger if you add TT support)
  - Threads: 1 (the engine currently uses a single search thread by default)
  - Ponder: off unless you want background pondering

If Pawn Appetit sends `ucinewgame`, the engine will now reset internal state.

### MCTS move ordering via UCI (optional)

You can enable a lightweight MCTS-based prior for move ordering (it only affects ordering, not evaluation):

- `MCTSOrdering` (check): enable/disable the prior
- `MCTSRootBudget` (spin): rollouts at the root node
- `MCTSNodeBudget` (spin): rollouts at non-root nodes
- `MCTSPlayoutDepth` (spin): shallow rollout plies

Example UCI interaction (minimal):

```text
uci
setoption name MCTSOrdering value true
setoption name MCTSRootBudget value 128
setoption name MCTSNodeBudget value 32
setoption name MCTSPlayoutDepth value 8
isready
position startpos
go depth 6
```

Notes

- The prior uses a delta-based mapping (child_eval − parent_eval) squashed with tanh to avoid saturation; details in `docs/How_It_Works.md`.
