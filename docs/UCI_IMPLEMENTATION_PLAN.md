# UCI Implementation Plan

**Date:** 2025-09-01

## Purpose
A concise, prioritized plan to align the engine's `uci.c` implementation with the UCI specification (`engine-interface.txt`). Use small, test-backed commits and run the project's quality gates after each change.

## Feature mapping (quick)

- Implemented

  - `uci` handshake (id, option lines for Hash/Threads, `uciok`)

  - `isready` -> `readyok`

  - `position` parsing: `startpos`, `fen`, moves parsing and application

  - `go` basic: `depth`, `movetime`, launches background search and watchdog

  - `stop`, `quit`, `setoption` (basic Hash/Threads), `ucinewgame` stub, logging

  - Search thread prints `bestmove`

- Partial / Incomplete

  - `bestmove` uses "none" for nullmove (should be `0000`)

  - Limited advertised options (only Hash/Threads)

  - Time allocation naive (no increment handling or safety margin)

  - `setoption` lacks type-aware handling for common UCI options

  - No active `info` line emission during search

  - `ucinewgame` is a stub

- Missing / Spec-level

  - `ponder` / `ponderhit`

  - `searchmoves` enforcement

  - `nodes`, `mate` limits in `go`

  - `info` emission (pv, nodes, score, multipv, bounds)

  - `multipv` support

  - Full option metadata and registration/copyprotection (optional)

## Prioritized implementation steps

Each step = small commit (<150 lines), run `make test` and `make unit_tests_asan` after changes.

### Priority A — High-value, low-risk

- A1 — Fix null-move `bestmove` token

  - Print `0000` for no-move/null rather than `none`.

  - Tests: integration test capturing `bestmove 0000` on no-move case.

- A2 — Advertise standard UCI options

  - Add `option` lines for: `Ponder`, `OwnBook`, `MultiPV`, `UCI_ShowCurrLine`, `UCI_ShowRefutations`, `UCI_LimitStrength`, `UCI_Elo`, `UCI_AnalyseMode` in `handle_uci`.

  - Tests: unit test capturing `option` lines and `uciok`.

- A3 — Make `setoption` robust & type-aware (minimal)

  - Recognize boolean/check and spin options for common keys (Ponder, UCI_AnalyseMode, MultiPV, UCI_Elo), store their values.

  - Tests: unit tests for `handle_setoption` storing variables.

### Priority B — Medium risk / integration

- B1 — `searchmoves` support

  - Parse `searchmoves` and pass a filter to the search layer; add optional filter parameter to `find_best_move`.

  - Tests: ensure `go searchmoves ...` returns bestmove from restricted set.

- B2 — Nodes / mate limits

  - Parse `nodes` and `mate`, stop search appropriately.

  - Tests: node-limited and mate-limited search tests.

- B3 — `info` emission hooks

  - Add an emitter callback interface; ensure `search.c` calls it at iterative-depth or node intervals.

  - Tests: integration test validating `info` lines appear during search.

### Priority C — Advanced / polish

- C1 — `ponder` and `ponderhit` semantics

- C2 — `multipv`/k-best reporting

- C3 — Implement `ucinewgame` internals (clear TT/history)

- C4 — Improved time management (increment / safety margins)

### Lower priority / optional

- `copyprotection`, `registration`, richer option metadata and GUI-facing defaults/vars.

## First patch (recommended immediate change)

Apply A1 + A2 in a single small patch:

- Replace printing of "none" with `0000` in `search_thread_func`.

- Add the advertised `option` lines in `handle_uci` and add minimal static option variables for the new keys.

- Tests: add simple `tests/uci_handshake_test.c` and `tests/uci_bestmove_null_test.c` (or integrate into existing test runner).

- Run: `make test` and `make unit_tests_asan && ./unit_tests_asan`.

## Tests & Quality Gates

- After each commit: `make` / `make test` must pass.

- Run ASAN target: `make unit_tests_asan && ./unit_tests_asan` and verify no reports.

- For changes that touch search: verify search correctness with small smoke tests and `info` output when added.

## Risks & mitigations

- API changes to `search.c` are higher risk; add optional parameters with backward compatibility (NULL/zero = default behavior).

- Concurrent printing and search callbacks: use single stdout formatting path and a mutex if needed to avoid interleaving.

- Thread coordination (ponder, stop): use volatile flags and simple join logic; defer complex locking.

## Next action

Implement Patch A1 + A2 (nullmove formatting + option advertisement). I can make that change now and run the tests if you want.

---

End of file.
