

# Refactor Cognitive-Complexity Report

**Date:** 2025-08-31

## Summary

This document captures the results of a repo-wide cognitive-complexity scan and a prioritized decomposition plan for lowering per-function complexity and improving testability.

## Top offenders (lint reported readability-function-cognitive-complexity > 25)

- uci.c::search_thread_func — complexity 57
- uci.c::handle_go — complexity 52
- uci.c::handle_position — complexity 51
- search.c::alphabeta — complexity 34
- search.c::find_best_move — complexity 31
- uci.c::handle_setoption — complexity 29

_Note: `board_move.c::handle_castling_rights_update_on` was previously ~40 but has been decomposed; re-run complexity check after more changes._

## Prioritized decomposition plan

1) uci.c :: search_thread_func (Priority: P0)

   - Extract parsing and validation: `parse_search_params(const char*, SearchParams*)`
   - Extract reporting: `format_and_emit_info(SearchResult*, char*, size_t)`
   - Extract thread lifecycle: `start_search_thread(...)` / `stop_search_thread()`
   - Keep `search_thread_func` as a thin coordinator.
   - Tests: `tests/uci_parse_search_params.c` + thread-lifecycle integration test.

2) uci.c :: handle_go (Priority: P0)

   - Extract `parse_go_params(const char*, GoParams*)` and `compute_time_allocation(const GoParams*, const Board*)`.
   - Tests: parse boundary/malformed inputs and time-allocation edge cases.

3) uci.c :: handle_position (Priority: P1)

   - Extract `parse_position_command(const char*, Board*, MoveList*)` and `apply_moves_from_token(Board*, const char*)`.
   - Tests: `startpos`, `fen`+moves, malformed tokens.

4) search.c :: alphabeta (Priority: P1)

   - Extract termination checks `check_search_termination(...)`, per-move evaluation `evaluate_move_child(...)`, and PV update `update_pv(...)`.
   - Tests: ensure stop-search and PV behavior unchanged.

5) search.c :: find_best_move (Priority: P2)

   - Extract depth iteration and PV building into small helpers.

6) uci.c :: handle_setoption (Priority: P2)

   - Extract `parse_setoption()` and `apply_option()`.

## Safe refactor approach (per-function)

- Make a tiny, focused change per commit:

  1) Add the new static helper above the original function.
  2) Replace the block with a call to the helper.
  3) Run `make test` and `make unit_tests_asan`.
  4) Repeat until the function is a thin coordinator.

- Keep changes small (≤150 lines) and test-backed.

## Commands to re-run locally

- Lint / complexity: `make lint`
- Unit tests: `make test`
- ASAN tests: `make unit_tests_asan && ./unit_tests_asan`

## Quality gates

For each refactor changeset:

- Build success + unit tests pass.
- ASAN run is clean for the modified area.
- Linter complexity for the targeted function drops below the threshold (re-run `make lint` or `clang-tidy` on the file).

## Next recommended action

Start with `uci.c` parsing helpers (search_thread_func → parse_search_params & format_and_emit_info). It's low-risk and yields big clarity wins.

## Notes

- Many other non-critical warnings were suppressed or are style nitpicks (parameter ordering warnings, short variable names). Prioritize correctness and cognitive-complexity fixes first.

---

End of report.
