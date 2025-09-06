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

---
Use this as an operational quick reference; default to `copilot-instructions.md` hierarchy when overlap occurs.
