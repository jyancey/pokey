---
applyTo: '**'
description: 'Operational tool set reference for Copilot actions in this repo (navigation, edits, execution, validation, tracking).'
---

# Copilot Tool Set Reference

Pragmatic, task-focused guide for choosing and applying available automation tools in this repository. Complements `./.github/copilot-instructions.md` (hierarchy & core directives) and other domain instruction files.

## Golden Principles
- User directive precedence: if the user says "do X with tool Y", do it (unless unsafe).
- Smallest effective action: prefer the minimal read/edit/run that advances the task.
- Batch related reads (3–5) before acting; checkpoint after material edits.
- Declare intent before multi-file edits or multi-command batches.
- Never fabricate file paths, symbols, or commands—verify first.
- Stop guessing early: gather missing context instead of speculative rewrites.

## Tool Categories & When To Use

### 1. Discovery & Context
- file_search: Locate files by glob when uncertain of exact path.
- grep_search: Fast textual/regex scan across code (use alternation for variants).
- semantic_search: Broader semantic lookup (slower; use when names unknown).
- list_dir: Inspect structure when exploring new folders.
- read_file: Retrieve authoritative contents (prefer larger single spans over many tiny reads).

Use Pattern: start wide (file_search/grep_search) → narrow (read_file) → summarize.

### 2. Code Navigation / Impact Analysis
- list_code_usages: Map symbol references before modifying public APIs.
- test_search: Jump between implementation and its tests.

### 3. Editing & Creation
- apply_patch: Primary surgical edits (group logically related changes per file; avoid churn).
- insert_edit_into_file: Fallback for complex inline modifications when patch diff is ambiguous.
- create_file / create_directory: Introduce new artifacts (only when absent).
- edit_notebook_file: Update Jupyter notebooks (never misuse apply_patch on .ipynb).

Rules:
1. Preserve untouched regions (no style rewrites).
2. Limit each patch to purposeful deltas (feature, fix, or support infra).
3. After >3 files edited in a burst: checkpoint.

### 4. Execution & Validation
- run_in_terminal: Compile, run tests, quick smoke commands (avoid verbose logs; add filters).
- create_and_run_task: Establish reusable tasks when recurring manual commands emerge.
- get_errors: Post-edit static analysis for a file.
- test_failure: Retrieve failing test diagnostics after a run.

### 5. Python / Notebook (Only if Python surfaces)
- configure_python_environment, get_python_executable_details, install_python_packages: Always configure before package install or execution.
- configure_notebook, run_notebook_cell: Execute cells sequentially; re-run only impacted cells after edits.

### 6. Refactoring & Hygiene (Python Only)
- mcp_pylance_mcp_s_pylanceInvokeRefactoring: source.unusedImports / fixAll—use sparingly & only in scope of active task.

### 7. PR & Long-Running Work
- github-pull-request_activePullRequest: Fetch current PR details when asked about "current changes" or status.
- github-pull-request_copilot-coding-agent: Final handoff for async continuation (invoke only when user includes the trigger hashtag).

### 8. VS Code / Extension Intelligence
- get_vscode_api: Answer extension API queries.
- vscode_searchExtensions_internal: Recommend or justify extension choices (new workspace bootstrap).

## C Build & Test Flow Integration

Ground rules: always leverage existing Makefile targets; never reinvent ad‑hoc compile commands unless diagnosing a specific compilation issue. Prefer `run_in_terminal` with concise targets; only create tasks (`create_and_run_task`) once a pattern repeats.

### Core Make Targets (Reference)
- `make` / `make all`: build engine binary `pokey`.
- `make test`: build `pokey`, build `unit_tests`, then run all tests.
- `make unit_tests`: build test binary (no run).
- `make run_one TEST=<name>`: build a single test executable `run_<name>` (fast iterate). Example test names: `make_unmake`, `mcts`, `uci_move_roundtrip` (omit `_test.c` suffix).
- `make unit_tests_asan` / `make test_asan`: Address/UBSan build (slower, for memory/UB hunts).
- `make lint`: clang-tidy (or fallback syntax-only) over engine sources.
- `make test_uci`: runs UCI + perft shell scripts.
- `make docs`: generate Doxygen (requires `doxygen` installed).
- `make clean` / `make realclean`: remove build artifacts (`realclean` also deletes engine + logs).

### Typical Copilot Action Sequences
1. Quick feature validation (fast path):
	- Edit C source with `apply_patch`.
	- `run_in_terminal`: `make -j && make run_one TEST=<focused>` if narrowing regression surface; else `make test -j`.
	- If failure isolated to a single test, loop with `run_one` until green, then full `make test`.
2. Memory / UB investigation:
	- `run_in_terminal`: `make test_asan -j` (or `make unit_tests_asan` then run manually for selective runs).
	- Reproduce crash with `./unit_tests_asan` or build a focused `run_one` using the default (non-ASAN) path only if ASAN instrumentation not required for speed.
3. UCI integration regression:
	- `run_in_terminal`: `make test_uci` (shell scripts drive engine; keep output compact—pipe through `tail -n 100` if chat log size matters and failure is late).
4. Documentation update confirmation:
	- After editing headers/comments, optionally `make docs`. Skip in routine loops unless doc changes are part of task requirements.

### Fast Iteration Pattern (Single Test)
Use when patch likely affects a narrow area (e.g., move generation or evaluation tweak):
```
make run_one TEST=make_unmake   # build focused binary
./run_make_unmake               # execute (returns 0 on success)
```
Then run the full suite before marking task complete: `make test`.

### Environment Toggles
- Verbose UCI: `VERBOSE_UCI=1 make test` (only when diagnosing protocol sequencing; avoid polluting normal CI logs).

### Lint / Static Analysis Guidance
- Invoke `make lint` after structural or API changes touching many files.
- For a single-file syntax validation while iterating, rely on compiler error from incremental `make` (faster than full clang-tidy run).

### When to Clean
- Avoid `make clean` unless switching between ASAN and non-ASAN builds produced stale object confusion or removing warning flag experiments.
- `realclean` only when you must ensure zero residue (rare; e.g., reproducibility verification).

### Memory / UB Debugging Workflow
1. Rebuild with sanitizers: `make unit_tests_asan -j`.
2. Run failing path: `./unit_tests_asan` or targeted scenario (cannot use `run_one` with ASAN presently—full binary contains instrumentation).
3. If report references freed allocation in vendored Theft code, confirm reproduction persists without property-based test (e.g., use deterministic seed or a simpler deterministic test) before deeper dive.

### Tool Usage Mapping
- Build / test invocation: `run_in_terminal`.
- Repetitive daily command (e.g., `make test`): consider defining a VS Code task via `create_and_run_task` once stable.
- Source edits: `apply_patch` (group related C file changes; avoid editing >5 files before a validation run).
- Triage failing test: read corresponding `tests/<name>_test.c` with `read_file`, optionally search symbol with `grep_search` first.

### Anti-Patterns (C Context)
- Rebuilding with ASAN for every micro change (slow). Use only when needed.
- Running full `make test` before a quick `run_one` for obviously localized changes.
- Cleaning between every build (destroys incremental compilation advantage).
- Adding new warning flags ad hoc inside commands—edit `Makefile` only if task explicitly requires.

### Minimal Decision Matrix
| Goal | Command | Rationale |
|------|---------|-----------|
| Fast compile + full regression | `make test -j` | Builds engine + tests; runs suite.
| Focused test loop | `make run_one TEST=<t>` then `./run_<t>` | Tight feedback cycle.
| Memory / UB check | `make test_asan -j` | Sanitizers catch latent issues.
| Protocol validation | `make test_uci` | Exercises UCI scripts & perft.
| Static analysis | `make lint` | clang-tidy or syntax-only fallback.
| Docs regeneration | `make docs` | Produce updated Doxygen output.

### Completion Reminder (C Changes)
After any material C change set: ensure at least one green path (`make run_one` or full `make test`). Only omit full suite when explicitly instructed to optimize turnaround, and document the deferral.

---
This section binds tool selection to concrete Makefile targets; prefer these flows before inventing new build steps.

## Decision Flow Cheat Sheet
1. Need file/symbol? → file_search / grep_search → read_file.
2. Unsure of usage impact? → list_code_usages.
3. Ready to change code? → apply_patch (group cohesive edits) → get_errors (if available) → run_in_terminal (build/tests).
4. Failure? → test_failure (if tests) → targeted fix (≤3 iterations) → summarize root cause if still failing.
5. Multi-step feature? → Implement smallest vertical slice → validate → proceed.

## Batching & Checkpoints
- Reads: batch 3–5 related context acquisitions → brief status (what learned + next action).
- Edits: after patching >3 files or completing a feature slice → checkpoint (delta summary, validation status, next step).
- Avoid repeating unchanged plan sections—report only deltas.

## Tracking & Documentation
If working from a plan file in `.copilot-tracking/plans/**`:
- Before first edit: read both plan + matching changes file fully.
- After each task completion: mark `[x]` and append Added/Modified/Removed entry to changes file (see `task-implementation.instructions.md`).
- Divergences: explicitly justify under a "Divergences" section.

## Quality Gates (Lightweight)
Sequence post-change (fast to slow):
1. get_errors (file-level) / static checks (if available)
2. run_in_terminal (unit tests / build)
3. Targeted smoke (e.g., CLI invocation with minimal flags)
4. Broader / integration tests only when behavior boundary touched

## Risk Mitigation Patterns
- Public API edits: enumerate usages first; stage rename via compatibility wrapper when feasible.
- Large deletes: confirm absence of references (grep_search + list_code_usages) before removal.
- Generated artifacts: never commit unless repo conventions require; prefer reproducible steps.

## Anti-Patterns (Avoid)
- Excess tiny read_file calls for adjacent lines.
- Broad speculative refactors not requested by user/plan.
- Creating tasks/workflows without user or plan backing.
- Running unfiltered commands producing >50KB noisy output.
- Introducing new dependencies without explicit necessity.

## Minimal Examples (Conceptual, Not Commands)
- "Find symbol then modify": grep_search → list_code_usages → apply_patch → get_errors → run_in_terminal.
- "Add test for bug": reproduce (run_in_terminal) → create_file test → run tests → patch source → re-run.

## Escalation & Block Handling
If blocked:
1. State precise missing datum (file? symbol? expected behavior?).
2. Gather with appropriate search/read.
3. If still ambiguous due to user intent conflict: ask a single focused clarification.

## Completion Criteria (Per Action Burst)
- Intent declared
- Context gathered and cited
- Minimal surgical change applied
- Validation performed or reason skipped (e.g., non-build doc edit)
- Delta summarized & next step clear (or task fully resolved)

## CI Workflow Alignment

Purpose: ensure local automation patterns (targets + tools) mirror CI so failures reproduce quickly and Copilot suggests workflow-safe actions.

### Recommended Workflow Stages (GitHub Actions)
1. Prep & Checkout
2. Build & Unit Tests (`make test -j`)
3. Focused Protocol Tests (`make test_uci`) — gated to run on main + PRs touching `src/uci*` or `tests/test_uci*.sh`.
4. Lint (`make lint`) — allow soft-fail initially (non-zero converted to annotations) if introducing new warnings policy.
5. (Optional) Sanitizers Nightly (`make test_asan -j`) — scheduled + manual dispatch, not on every push (cost/time).
6. (Optional) Docs (`make docs`) — run only when `inc/**`, `src/**`, or `Doxyfile` change and publish artifact.

### Local ↔ CI Mapping
| Activity | Local Command | CI Job Purpose | Notes |
|----------|---------------|----------------|-------|
| Fast edit validation | `make run_one TEST=<t>` | (Not usually a job) | Developer-only acceleration. |
| Full regression | `make test -j` | build-test | Mandatory gate (fail stops pipeline). |
| Protocol/Perft | `make test_uci` | protocol | Quarantines slower shell-based checks. |
| Lint / Static | `make lint` | lint | Convert warnings to review annotations. |
| Sanitizers | `make test_asan -j` | asan (nightly) | Surfaces hidden memory/UB issues without slowing every PR. |
| Docs | `make docs` | docs | Artifact upload, optional link in PR comment. |

### Conditional Execution Heuristics
- Run protocol job only if diffs touch: `src/uci*`, `tests/test_uci*`, `tests/test_perft.sh`.
- Skip docs unless headers (`inc/*.h`) or `Doxyfile` changed.
- Allow lint to always run (fast) but can be path-filtered to `src/** inc/**`.

### Caching Guidance (When Implementing Workflows)
- Use `actions/cache` keyed on: OS + compiler version (clang) + hash of `Makefile` + hash of all `src/** inc/**` (excluding tests) for object files if you later add an out-of-tree build cache directory.
- Currently objects build in-place; simplest first pass: no cache (fast compile set is small). Add only if build time > ~30s.

### Failure Triage Order in CI
1. Build/test failure: reproduce locally with `make test`; if only one test failing, switch to `make run_one TEST=<name>`.
2. Protocol failure: run `make test_uci`; inspect which shell script failed; replicate single script locally.
3. Lint failure: run `make lint`; address highest-signal warnings first (API misuse, UB hints) before style nits.
4. ASAN failure (nightly): replicate with `make test_asan -j`; if flaky, attempt deterministic reduction using `run_one` (non-ASAN) to separate logic vs instrumentation issues.

### Copilot Behavior Expectations in CI Context
- Prefer suggesting Make targets, not raw clang invocations.
- When user asks for "add CI step": map to an existing target or create one in the Makefile first (keeps workflows thin).
- Encourage isolating long-running checks (ASAN, docs) to separate, non-blocking or scheduled workflows.

### Adding a New Target & CI Step (Process Summary)
1. Add minimal Make target (mirrors existing pattern, no duplication).
2. Validate locally with `run_in_terminal`.
3. Update workflow YAML (new job or extend existing) with explicit `needs` and scoped `paths` filter.
4. Document target usage here if it alters developer loop expectations.

### Anti-Patterns (CI Alignment)
- Embedding multi-line raw build commands in workflow instead of invoking `make <target>`.
- Running ASAN on every push by default.
- Coupling docs generation to test success (docs should not block core quality gates unless enforced intentionally).
- Adding caching before measuring baseline runtime.

### Minimal Example (Conceptual Workflow Skeleton)
```
name: build-test
on: [push, pull_request]
jobs:
	build-test:
		runs-on: ubuntu-latest
		steps:
			- uses: actions/checkout@v4
			- name: Build & Tests
				run: make test -j
	lint:
		runs-on: ubuntu-latest
		steps:
			- uses: actions/checkout@v4
			- run: make lint || true  # convert to annotations later
```

Extend with optional jobs (protocol, asan, docs) as repository maturity and runtime budget evolve.

---
Use this as an operational quick reference; default to `copilot-instructions.md` hierarchy when overlap occurs.
