---
mode: 'agent'
description: 'Analyze repository & docs to produce a concise, accurate, production-ready README with architecture, build/run, tests, contribution, and licensing.'
tools: ['file_search','read_file','grep_search','run_in_terminal']
---

# Unified README Generator

## Goals
Produce (200–800 words) README that is:
- Accurate (no invented features)
- Actionable (clear build/test/run)
- Concise (avoid verbose marketing)
- Discoverable (link to deeper docs)

## Workflow
1. Inventory project: root files (Makefile, README existing, LICENSE), `inc/`, `src/`, `tests/`, `docs/`.
2. Detect build system (Makefile targets, compiler flags) & primary language(s).
3. Extract key features from code directories & docs (limit to top 6).
4. Identify how to build, run, test (prefer existing scripts/Make targets).
5. Capture architecture summary (1–3 sentences) referencing diagrams if present.
6. Determine contribution signals (tests structure, coding standards, commit style) & include minimal guidance.
7. Add license info (or note if missing).
8. Generate README draft; if existing README present: produce improved full replacement (no diff output—final form only).

## Sections (Include only when data present)
1. Title & Short Description
2. Badges (only if discoverable: CI, coverage) — otherwise omit
3. Overview (architecture + core purpose)
4. Features (bulleted ≤6)
5. Build & Install
6. Usage (basic invocation, sample output if trivial)
7. Testing (commands, important flags)
8. Performance / Benchmark note (optional if evidence available)
9. Contributing (brief; link to coding standards / commit style)
10. License
11. Acknowledgements (optional)

## Style Rules
- Use present tense, imperative for actions.
- Wrap lines ≈100 chars (soft wrap only in editor; do not hard-break awkwardly).
- Prefer fenced code blocks with language: `sh`, `c`, `text`.
- Use relative links to local docs (e.g., `docs/How_It_Works.md`).
- Do NOT include speculative future roadmap unless explicit evidence found.

## Data Extraction Guidance
- Feature detection: look for distinctive module names / major headers.
- Build: parse Makefile for default target, `test`, `bench`, `clean`.
- Testing: list how to run full test suite & single test.
- Architecture: derive from docs and directory layout (no made-up patterns).

## Safety & Confirmation
If ambiguity on: build command, test command, or license — list 2–3 plausible options and prompt user to choose before finalizing. Otherwise proceed.

## Output Format
Return only final README markdown (no explanation wrapper). If clarification needed, ask concise question first instead of guessing.

## Example Snippets (Use When Applicable)
Build (if Makefile):
```sh
make
```
Run tests:
```sh
make test
```

Single test example (if applicable):
```sh
./tests/test_runner precise_test
```

## Post Generation
If existing README differs materially (missing key sections), note: "Improved coverage: +Features +Testing +Contribution" at bottom as a comment.

<!-- End Unified README Generator Prompt -->