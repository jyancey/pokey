# Code Review Remediation Plan — High Priority Summary

**Date:** 2025-09-08

This file summarizes the high-priority fixes from `code_review_report.md` and presents a concise remediation checklist, actions, quick validation commands, and time estimates.

## Checklist

- Triage and reduce clang-tidy / lint warnings (start with `src/board_move.c`).
- Audit and harden book parsing in `src/book.c` against buffer/overflow issues and add tests/fuzzing.
- Make shared counters and stop flags thread-safe (replace `volatile` with C11 atomics) and validate with sanitizers.

## High-level plan

- Triage-first: run clang-tidy to get an actionable list and fix correctness/UB issues immediately.
- Safety-first: harden parsers (bounded operations), add unit tests and a small fuzz harness.
- Consistency-first: replace `volatile` shared variables with `stdatomic.h` types and add concurrency tests + TSAN runs.

## Concrete tasks (short)

1. Lint warning volume (priority: High)

- Run `clang-tidy` across the codebase; save and triage the report into: correctness, performance, style/false-positive.
- Fix correctness/UB warnings first. Add justified `NOLINT` comments for true false positives.
- Add a reproducible helper `tools/clang-tidy-run.sh` and tune `.clang-tidy` to reduce noise.
- Add a CI lint job that fails on new high-severity warnings.

1. Book parsing safety (priority: High)

- Audit `src/book.c` for `fgets`, fixed buffers, and unchecked tokenization.
- Replace unbounded operations with bounded APIs (`snprintf`, `strnlen`) or pointer-based parsing.
- Add unit tests (`tests/book_parse_test.c`) and a small fuzz harness plus a seeded corpus (`tests/data/book_fuzz_corpus/`).

1. Thread-safety and atomics (priority: High)

- Find `volatile` shared variables (e.g., `nodes_searched`) and replace them with `atomic_*` types from `<stdatomic.h>`.
- Use `atomic_fetch_add_explicit(..., memory_order_relaxed)` for counters and appropriate orders for flags.
- Add a multithreaded test (`tests/concurrency_test.c`) and validate with TSAN/ASAN builds.

## Quick commands (local)

```zsh
# Find likely parsing sites
grep -n "fgets(" -R src | grep book || true

# Find volatile/shared counters
grep -n "volatile" -R src || true
grep -n "nodes_searched" -R src || true

# Run clang-tidy for a single file
clang-tidy -p . src/board_move.c -- 2>&1 | tee tidy-board-move.txt

# Run tests and sanitizers (if Makefile supports these targets)
make test || true
make test_asan || true
```

## Validation & quality gates

- Build: `make -j` (must succeed).
- Lint: `make lint` (reduce actionable warnings; no new critical warnings).
- Unit tests: `make test` (all pass).
- Concurrency: run TSAN/ASAN and ensure no races.
- Fuzzing: run short local fuzz sessions; schedule extended runs nightly.

## Estimates

- Lint triage + top fixes: 0.5–3 days triage; 1–5 days fixes depending on severity.
- Book parser hardening + tests/fuzz harness: 0.5–2 days.
- Atomic conversions + concurrency tests: 0.5–2 days.

## Next recommended step

- Run a focused `clang-tidy` scan for `src/board_move.c` and produce a prioritized top-20 actionable warning list. I can run that and return the list if you want.

## Risks & assumptions

- Assumes `Makefile` supports `make lint` and sanitizer targets; otherwise add small Make targets.
- Concurrency fixes may need tuning to avoid performance regressions in hot loops.

---
Document created for team reference and follow-up.

