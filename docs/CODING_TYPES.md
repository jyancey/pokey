Coding types and signed/unsigned rules
=====================================

Purpose
-------
This short guideline explains how to use integer types consistently in the
Pokey codebase to avoid signed/unsigned bugs (for example, loops that
underflow when using `size_t`). It is intentionally terse and practical.

Rules
-----

- Use `size_t` for sizes, counts, and buffer lengths. These are inherently
  non-negative.

- Use `ptrdiff_t` (standard C signed type) for differences, signed indices,
  and loop counters that may become negative (for example: downward loops
  that terminate at -1).

- Use `ssize_t` only where the POSIX-style signed size semantics are
  desired (e.g., wrappers around read/write). Prefer `ptrdiff_t` inside
  portable C code.

- Never use an unsigned type when you intend to compare to negative values
  (e.g. `>= 0`). Prefer `ptrdiff_t` or `int` depending on the magnitude
  required.

- Be explicit about casts when converting between signed/unsigned types.
  Clamp or check for negative values before casting to `size_t`.

Examples
--------
Bad (underflow risk):

for (size_t i = n - 1; i >= 0; --i) {
    ...
}

Good (safe signed index):

for (ptrdiff_t i = (ptrdiff_t)n - 1; i >= 0; --i) {
    ...
}

Safe cast pattern when computing a remaining buffer length:

ptrdiff_t rem = end - ptr;
if (rem <= 0) return;
size_t left = (size_t)rem;

Tooling
-------

- CI should enable stricter warnings (`-Wsign-compare -Wconversion`) to
  catch suspicious mixed signed/unsigned comparisons. The Makefile supports
  enabling these via `CI_STRICT=1`.

- Consider running `clang-tidy` with checks that flag signed/unsigned
  issues as a follow-up.

Why
---
Using these rules reduces a common class of bugs (unsigned underflow and
unexpected large values when negative differences are cast to `size_t`) and
makes reasoning about boundary conditions simpler.
