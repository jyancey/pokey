# How It Works — Pokey chess engine

This document summarizes how Pokey searches and selects the principal variation (PV), how the board and moves are represented, how positions are evaluated, and when captures/quiescence are considered during search. It points to the relevant functions in `src/` for implementation details.

## High-level call flow

- `find_best_move()` — iterative deepening driver (`src/search.c`)

  - Calls `search_at_depth()` for depths 1...N.

  - Collects `SearchResult` for the root and emits the PV via UCI.

- `search_at_depth()` — root-level search orchestration (`src/search.c`)

  - Sets up root move ordering, calls `evaluate_root_moves()` or the recursive search.

- `evaluate_root_moves()` / `evaluate_moves_loop()` — generate/order root moves and evaluate them (`src/search.c`)

  - For each legal move: `board_make_move()`, search recursion, `board_unmake_move()`.

- `negascout()` — NegaScout (Principal Variation Search) recursion (`src/search.c`)

  - Pokey uses the NegaScout (Principal Variation Search) algorithm for its recursive search. NegaScout is a variant of alpha‑beta that runs a zero‑window search for all but the first move and re‑searches with a full window on fail‑high. With good move ordering this reduces nodes explored.

  - Returns a `SearchResult` containing a score, a PV array, and `pv_length`.

  - Implementation sketch (conceptual):

    // For each move:
    for (int i = 0; i < move_count; ++i) {
      if (i == 0) {
        // First move: full window
        score = -negascout(child, depth-1, -beta, -alpha);
      } else {
        // Subsequent moves: zero-window search
        score = -negascout(child, depth-1, -alpha-1, -alpha);
        if (score > alpha && score < beta) {
          // Re-search with full window on fail-high
          score = -negascout(child, depth-1, -beta, -score);
        }
      }
      // ... update best score, PV, alpha, cutoff ...
    }

  - The PV is constructed by prefixing the chosen move and appending the child's PV up to capacity.

## Principal variation (PV)

- Definition: the PV is the engine's current best line from the root: best move, opponent reply, and so on.

- In code:

  - `SearchResult.pv[]` stores `Move` entries.

  - `SearchResult.pv_length` stores the length.

- Construction pattern:

  - A node picks a `best_move` and obtains the best child's `SearchResult` (`best_child`).

  - The node sets `pv[0] = best_move` and appends `best_child->pv[0..best_child->pv_length-1]` into its `pv[]` until capacity.

Example (conceptual, see `src/search.c` for the real implementation):

    /* Parent constructs its PV by prefixing the chosen move and copying the child's PV. */
    result->pv_length = 0;
    if (is_valid_move(best_move)) {
        result->pv[0] = best_move;
        result->pv_length = 1;
        for (int i = 0; i < best_child->pv_length && result->pv_length < MAX_PV; ++i) {
            result->pv[result->pv_length++] = best_child->pv[i];
        }
    }

## Board & move representation (overview)

- Board: compact array-backed structure (see `inc/board.h` and `src/board.c`). Typical helpers:

  - `board_make_move(Board*, Move)` / `board_unmake_move(Board*, Move)`

  - `sprint_board(char *buf, size_t n, const Board*)` — textual snapshot used by logging.

- Move: a small struct encoding from/to squares, flags for promotion/castling, and captured piece if any.

Refer to `inc/board.h` and `inc/constants.h` for buffer sizes (`BOARD_PRINT_BUF_SIZE`) and other limits.

## Evaluation

- The evaluation function (`board_eval`) returns a material + positional score from the side-to-move perspective (see `src/board_eval.c`).

- It is intentionally fast and kept separate from search to allow quick leaf evaluations during iterative deepening.

Key points:

- Material terms dominate; piece-square tables and simple mobility/king-safety heuristics are used.

- Evaluation values are in centipawns; search compares scores with alpha/beta thresholds.

## Move ordering and pruning

- Move ordering is critical for search efficiency. Pokey uses heuristics such as:

  - Captures first (sorted by MVV/LVA or a static capture value)

  - Killer moves and history heuristics for quiet moves

  - Hash moves (if a transposition table exists)

- Good ordering yields more beta cutoffs and smaller search trees.

### Current move ordering in Pokey

Pokey scores and sorts moves at every node before the NegaScout loop to maximize cutoffs:

- Captures: MVV‑LVA scoring puts captures first. The victim piece value (bigger is better) minus the attacker value is added on top of a large capture base so captures always precede quiet moves.
- Promotions: Promotion moves get a strong bonus proportional to the promoted piece value (below captures, above killers) to prefer e.g. promote‑to‑queen over promote‑to‑rook.
- Killer moves: Two killer quiet moves are tracked per ply (depth) — quiet moves that previously caused beta cutoffs. If a current quiet move matches a killer, it’s boosted.
- History heuristic: A from→to history table for quiet moves accrues a depth‑weighted bonus each time a quiet move causes a beta cutoff. The table is reset at the start of each iterative deepening depth.

Integration points in code (see `src/search.c`):

- `order_moves(...)` sorts the `MoveList` using the combined score before iterating moves in `negascout(...)` (and at the root via `prepare_moves(...)`).
- `update_killers_and_history(...)` updates killers/history on beta cutoffs for quiet moves only.
- `heuristics_reset()` clears killers/history at the start of each iteration in `find_best_move(...)`.

These heuristics improve NegaScout effectiveness by making the first move more likely to be on the PV and by causing earlier beta cutoffs on inferior branches.

Optional MCTS prior for ordering:

- When enabled via the `MCTSOrdering` UCI option, Pokey blends a lightweight MCTS-based prior with the heuristic score to bias ordering. Tuning knobs include `MCTSRootBudget`, `MCTSNodeBudget`, and `MCTSPlayoutDepth`. The prior only influences move order, never evaluation, so correctness is unchanged.

- Note on reward shaping: the MCTS prior uses a delta-based mapping to keep scores well-scaled and avoid saturation. Concretely, both the immediate static prior and shallow rollout rewards are computed from the evaluation delta relative to the parent node (child_eval − parent_eval), then squashed with a tanh and mapped to [0,1]. This stabilizes the prior across positions with large material imbalances while preserving meaningful differences between moves (e.g., captures vs. quiet moves).

### Recent implementation notes

This repository recently received a small refactor and hardening pass focused on the lightweight MCTS prior and surrounding safety code. Relevant implementation details:

- The MCTS scoring code in `src/mcts.c` was refactored: the UCT selection and budget loop were extracted into small helpers (`mcts_select_best_uct`, `mcts_run_budget_loop`, `mcts_seed_initial_rollouts`) to improve clarity and reduce function complexity. There is also a small allocation helper (`mcts_alloc_init_stats`) that centralizes arena allocation and initialization for transient stats arrays.
- The sentinel pattern used in rollout selection was changed from an unsigned sentinel (`(size_t)-1`) to a signed index (`ptrdiff_t best_idx = -1`) to avoid negative→unsigned conversion pitfalls.
- Memory-safety hardening: transient arena allocations that fall back to malloc are recorded and freed on reset; helper functions ensure any malloc fallbacks are freed before the arena is reset to avoid leaks.
- Defensive formatting and casts across the codebase: snprintf/vsnprintf return values and pointer-difference casts were audited and hardened in several source files so negative return values are not cast to `size_t` and pointer differences use `ptrdiff_t` before any unsigned conversion.

These changes are low-risk and aim to make the MCTS prior easier to maintain and safer under stricter compile-time warnings (CI_STRICT). See `src/mcts.c` for the exact helper names and call sites.

## Concurrency & UCI interaction

- The engine runs the search in a dedicated thread while the main thread handles UCI commands (`src/uci.c`).

- UCI protocol: the engine must respond promptly to `isready`, `stop`, `ponderhit`, and emit `bestmove` (or `bestmove 0000` as a safe fallback).

- For reliable GUI interaction, stdout is unbuffered and `uci_emit()` flushes after writing UCI lines (see `src/main.c` and `src/log.c`).

## Debugging tips for contributors

To reproduce builds and tests:

    make
    make unit_tests && ./unit_tests

Logs: `pokey_engine.log` contains engine diagnostics; reduce `search.c` debug noise if logs get large.

If a GUI doesn't receive a `bestmove`, verify:

- stdout is unbuffered (`setvbuf` in `main.c`)

- `uci_emit()` flushes stdout

- `format_uci_move` produces a valid string; fallback to "0000" is a defensive measure.

## Where to look in the code

- Root search and PV: `src/search.c` (`find_best_move`, `search_at_depth`, `evaluate_root_moves`, `negascout`, `build_result_pv`)

- Move formatting and UCI: `src/uci_move.c`, `src/uci.c`

- Logging and UCI emission: `src/log.c` and `inc/log.h`

- Board & evaluation: `src/board.c`, `src/board_move.c`, `src/board_eval.c`, `inc/board.h`

## Diagrams

![Search tree](images/search_tree.svg)

![PV walkthrough](images/pv_walkthrough.svg)

This is the structure the engine builds as it bubbles results back to the root.

## Example PV walkthrough (concrete)

Position (initial moves shown):

FEN: startpos (standard chess starting position)

Search iteration depth 1:

- Evaluate legal moves, find best move: `e2e4`

- Root PV: [e2e4]

Search iteration depth 2:

- After deeper search child returns PV [e7e5, g1f3]

- Root chooses `e2e4` and appends child PV -> Root PV: [e2e4, e7e5, g1f3]

Search iteration depth 3:

- Child returns [e7e5, g1f3, b8c6]

- Root PV becomes [e2e4, e7e5, g1f3, b8c6]

At each iteration the engine emits the current PV via UCI `info` lines. The final `bestmove` emitted is the PV[0] (formatted as a UCI move string) or `0000` as a safe fallback when no valid move was selected.

Notes:

- PV length grows with depth but is capped by the engine's PV array capacity.

- The PV shown to the GUI is the engine's current headline line and will update every time a deeper search completes or when a better root move is found.


## Checklist — adding null-move pruning

Goal: implement null-move pruning to speed up search by performing a shallow evaluation assuming the side to move "passes".

Steps (high-level):

- Read and understand the current search flow in `src/search.c` (`search_at_depth`, `alphabeta`, `quiescence`).

- Add configuration limits in `inc/constants.h` (e.g., `MAX_NULL_DEPTH`, RAZOR thresholds) if needed.

- Safety checks before attempting a null move:

  - Don't apply in zugzwang-prone endgames (basic material threshold check).

  - Don't apply if in check.

  - Limit to positions with sufficient non-pawn material (tunable).

- Implement a function `bool can_use_null(const Board *b, int depth)`.

- In `alphabeta()` at nodes near the root (or when depth > some threshold), perform the null-move flow:

  - Make a null move: toggle side-to-move, adjust ply/depth (depth - R) where R is reduction (commonly 2 or 3).

  - Call recursive search with reduced depth and reversed sign alpha/beta.

  - If returned score >= beta, record a beta-cut and return (prune).

  - Restore board/side-to-move.

- Add unit tests for positions where null move should and should not trigger (e.g., quiet positions vs known zugzwang positions).

- Add statistics counters (optional) to measure how often null-move prunes happen and regression-test performance.

Edge cases / gotchas:

- Zugzwang: null-move can be unsound in some endgames — be conservative with material checks.

- Check handling: never null-move when side-to-move is in check.

- R reduction tuning: too large R can cause tactical misses; start with R=2.

Files to touch:

- `src/search.c` (main change)

- `inc/constants.h` (tunable params)

- `tests/` add unit tests verifying correctness and no regressions)

*** End Patch
