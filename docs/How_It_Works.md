# How It Works — Pokey chess engine

This document summarizes how Pokey searches and selects the principal variation (PV), how the board and moves are represented, how positions are evaluated, and when captures/quiescence are considered during search. It points to the relevant functions in `src/` for implementation details.

## High-level call flow

- find_best_move() — iterative deepening driver (src/search.c)

  - Calls search_at_depth() for depths 1..N.

  - Collects SearchResult for the root and emits the PV via UCI.

- search_at_depth() — root-level search orchestration (src/search.c)

  - Sets up root move ordering, calls evaluate_root_moves() or the recursive search.

- evaluate_root_moves() / evaluate_moves_loop() — generate/order root moves and evaluate them (src/search.c)

  - For each legal move: board_make_move(), search recursion, board_unmake_move().


- alphabeta() — NegaScout (Principal Variation Search) recursion (src/search.c)

   - Pokey now uses the NegaScout (Principal Variation Search) algorithm for its recursive search. NegaScout is a variant of alpha-beta that uses a zero-window search for all but the first move, re-searching with a full window if a fail-high occurs. This approach can reduce the number of nodes explored when move ordering is good.

   - Returns a SearchResult: score, pv[], and pv_length.

   - Implementation sketch:

      ```c
      // For each move:
      for (int i = 0; i < move_count; ++i) {
         if (i == 0) {
            // First move: full window
            score = -alphabeta(child, depth-1, -beta, -alpha);
         } else {
            // Subsequent moves: zero window
            score = -alphabeta(child, depth-1, -alpha-1, -alpha);
            if (score > alpha && score < beta) {
               // Re-search with full window on fail-high
               score = -alphabeta(child, depth-1, -beta, -score);
            }
         }
         // ... update best score, PV, alpha, cutoff ...
      }
      ```

   - The principal variation (PV) is built by prefixing the best move and appending the PV from the best child, as before.

## Principal variation (PV)

- Definition: the PV is the engine's current best line from the root: best move, opponent reply, and so on.

- In code:

  - `SearchResult.pv[]` stores `Move` entries.

  - `SearchResult.pv_length` stores the length.

- Construction pattern:

  - A node picks a `best_move` and obtains the best child's `SearchResult` (`best_child`).

  - The node sets `pv[0] = best_move` and appends `best_child->pv[0..best_child->pv_length-1]` into its `pv[]` until capacity.

Example (conceptual, see `src/search.c` for the real implementation):

```c
/* Parent constructs its PV by prefixing the chosen move and copying the child's PV. */
result->pv_length = 0;
if (is_valid_move(best_move)) {
  result->pv[0] = best_move;
  result->pv_length = 1;
  for (int i = 0; i < best_child->pv_length && result->pv_length < MAX_PV; ++i) {
    result->pv[result->pv_length++] = best_child->pv[i];
  }
}
```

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

- Move ordering is critical for alpha‑beta efficiency. Pokey uses heuristics such as:

  - Captures first (sorted by MVV/LVA or a static capture value)

  - Killer moves and history heuristics for quiet moves

  - Hash moves (if a transposition table exists)

- Good ordering yields more beta cutoffs and smaller search trees.

## Quiescence and captures

- To avoid the horizon effect, capture sequences are normally explored by a quiescence search at leaf nodes.

- Quiescence searches only consider (mostly) captures and checks until the position is quiet or a depth/ply limit is reached.

### How Pokey does (and doesn't) implement quiescence today

- Current behavior: Pokey does not have a separate `quiescence()` / `qsearch()` function in the codebase. At depth == 0 the search falls back to a static evaluation via `handle_pre_search_checks()` which calls `evaluate_board()` and returns that score to the caller. See `src/search.c`:

  - `handle_pre_search_checks(Board *board_ptr, int depth_val, SearchResult *result_ptr)` — returns `evaluate_board()` when `depth_val == 0`.
  - `alphabeta()` calls `handle_pre_search_checks()` at the top of each node and therefore receives the static evaluation at leaf nodes.

- Relevant helpers and data flow:
  - `prepare_moves()` calls `moves()` (from `src/movegen.c`) to build the legal move list for a node.
  - `evaluate_moves_loop()` / `evaluate_move_and_maybe_prune()` drive per-move recursion by calling `alphabeta()` on child nodes.

Because there is no dedicated quiescence routine, capture sequences are not specially explored beyond what the normal depth-limited search covers. This keeps the search simpler, but can expose the engine to horizon effects on tactical positions where captures near the leaf change material balance.

### How to add quiescence (code-level guidance)

If you want to implement a classical quiescence search, here is a minimal integration plan and pseudocode that matches the engine's structure.

1. Add a `qsearch()` function in `src/search.c` (or `src/search_helpers.c`) with signature similar to:

   ```c
   SearchResult qsearch(Board *brd, int alpha, int beta);
   ```

   qsearch should:

   - Evaluate the static stand-pat score = evaluate_board(brd).

   - If stand-pat >= beta -> return a cutoff (score >= beta).

   - If stand-pat > alpha -> alpha = stand-pat.

   - Generate only capture-like moves (see notes below), iterate them, apply each capture and recursively call `qsearch()` with negated alpha/beta (negamax style). Unmake the move before continuing.

   - Return best score found.

2. Generate capture-only moves for quiescence:

   - You can reuse `movegen` but filter results to keep only moves with a non-empty `captured_piece` or promotions that capture. The `Move` struct stored by `moves()` includes captured piece fields (see `src/movegen.c`).

   - Implement a helper `collect_capture_moves(const Board *brd, MoveList *out)` that calls `moves()` then filters for captures, or implement a targeted generator that enumerates capture-type moves only.

3. Integrate with `alphabeta()` by replacing the `depth == 0` behavior:

   - In `handle_pre_search_checks()` where it currently does `if (depth_val == 0) result_ptr->score = evaluate_board(board_ptr);` change it to call the quiescence search when appropriate (for example, always call qsearch for leaf nodes, or only when `use_quiescence` option is enabled).

   - Note: `handle_pre_search_checks()` currently does not receive alpha/beta; if you call `qsearch()` from there you may need to pass sensible window values (commonly INT_MIN/INT_MAX) or refactor slightly so `alphabeta()` calls qsearch directly when depth == 0.

4. Avoid infinite capture loops and control depth in qsearch:

   - Track a maximum ply for quiescence if desired, or ensure only legal captures are considered and that the recursion decreases by the absence of further captures (most capture sequences terminate quickly).

   - Optionally implement delta-pruning: skip captures whose static captured-value + stand-pat is still <= alpha.

5. Tests to add:

   - Unit tests where a leaf capture changes the evaluation significantly (e.g., simple positions with a hang-tactic just beyond leaf depth).

   - Regression tests verifying the engine's bestmove doesn't change incorrectly on quiet positions.

### Files to change (summary)

- `src/search.c`: add `qsearch()` and integrate its call path (or have `alphabeta()` call it when depth==0).

- `src/search_helpers.c`: optional place for helper capture filtering (`collect_capture_moves`).

- `tests/`: add unit/integration tests for quiescence correctness and no regressions.

## Concurrency & UCI interaction

- The engine runs the search in a dedicated thread while the main thread handles UCI commands (src/uci.c).

- UCI protocol: the engine must respond promptly to `isready`, `stop`, `ponderhit`, and emit `bestmove` (or `bestmove 0000` as a safe fallback).

- For reliable GUI interaction, stdout is unbuffered and `uci_emit()` flushes after writing UCI lines (see `src/main.c` and `src/log.c`).

## Debugging tips for contributors

- To reproduce builds and tests:

  - `make`

  - `make unit_tests && ./unit_tests`

- Logs: `pokey_engine.log` contains engine diagnostics; reduce `search.c` debug noise if logs get large.

- If a GUI doesn't receive a `bestmove`, verify:

  - stdout is unbuffered (`setvbuf` in `main.c`)

  - `uci_emit()` flushes stdout

  - `format_uci_move` produces a valid string; fallback to `"0000"` is a defensive measure.

## Where to look in the code

- Root search and PV: `src/search.c` (`find_best_move`, `search_at_depth`, `evaluate_root_moves`, `alphabeta`, `build_result_pv`)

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

Steps:

1. Read and understand the current search flow in `src/search.c` (search_at_depth, alphabeta, quiescence).

2. Add configuration limits in `inc/constants.h` (e.g., MAX_NULL_DEPTH, RAZOR thresholds) if needed.

3. Safety checks before attempting a null move:

   - Don't apply in zugzwang-prone endgames (basic material threshold check).

   - Don't apply if in check.

   - Limit to positions with sufficient non-pawn material (tunable).

4. Implement a function `bool can_use_null(const Board *b, int depth)`.

5. In `alphabeta()` at nodes near the root (or when depth > some threshold), perform:

   - Make a null move: toggle side-to-move, adjust ply/depth (depth - R) where R is reduction (commonly 2 or 3).

   - Call recursive search with reduced depth and reversed sign alpha/beta.

   - If returned score >= beta, record a beta-cut and return (prune).

   - Restore board/side-to-move.

6. Add unit tests for positions where null move should and should not trigger (e.g., quiet positions vs known zugzwang positions).

7. Add statistics counters (optional) to measure how often null-move prunes happen and regression-test performance.

Edge cases / gotchas:

- Zugzwang: null-move can be unsound in some endgames — be conservative with material checks.

- Check handling: never null-move when side-to-move is in check.

- R reduction tuning: too large R can cause tactical misses; start with R=2.

Files to touch:

- `src/search.c` (main change)

- `inc/constants.h` (tunable params)

- `tests/` add unit tests verifying correctness and no regressions

## Checklist — adding a transposition table (TTable)

Goal: add a transposition table to cache previously-seen positions to avoid redundant search work.

Steps:

1. Design the table entry (struct TTEntry):

   - uint64_t zobrist_key

   - int16_t score

   - int16_t depth

   - uint8_t node_type (EXACT, LOWERBOUND, UPPERBOUND)

   - Move best_move (optional, for move ordering)

   - Optional: age/staleness bits for replacement schemes.

2. Implement Zobrist hashing if not present (random keys for piece/square, side, castling, en passant). Store in `inc/constants.h` or dedicated `src/zobrist.c`.

3. Allocate the table as a power-of-two sized array (size chosen via configuration or UCI option). Use mmap/heap allocation as appropriate.

4. Lookup strategy:

   - Compute index = zobrist_key & (table_size - 1)

   - If keys match, use entry for move ordering or to return cached score depending on node_type and depth.

5. Replacement policy:

   - Prefer deeper-depth entries or use simple always-replace or age-based replacement.

6. When storing an entry, set node_type:

   - EXACT if result came within alpha/beta window.

   - LOWERBOUND if score >= beta.

   - UPPERBOUND if score <= alpha.

7. Integrate with `alphabeta()`:

   - At node entry, lookup and if entry depth >= remaining depth, use it to cut or adjust alpha/beta.

   - Use stored best_move to improve move ordering.

8. Tests:

   - Unit tests for hash collisions and retrieval correctness.

   - Performance tests to verify speedup on real positions.

Edge cases / gotchas:

- Mate scores must be stored relative to current ply (distance-to-mate adjustment) to avoid incorrect reuse.

- Always use the same Zobrist key conventions everywhere (board updates must update the key incrementally for speed).

- Beware of storing scores when using iterative deepening — prefer overwriting when new depth is >= old depth.

Files to touch:

- `src/search.c` (lookup/store integration)

- `src/zobrist.c` + `inc/zobrist.h` (if not present)

- `inc/constants.h` (TT size defaults)

- `tests/` add TTable unit/perf tests

## Checklist — adding an opening book

Goal: add an opening-book mechanism so the engine can play precomputed opening moves from a compact book (PolyGlot, JSON, or custom format) before falling back to search.

Steps:

1. Choose a book format and a probe key strategy:
   - PolyGlot (.bin) is widely supported (requires Zobrist keys consistent with PolyGlot conventions), or
   - Simple FEN->moves JSON/CSV for easier tooling if Zobrist isn't implemented.

2. Add configuration/UI controls:
   - Add a UCI option `UseBook` (on/off) and `BookFile` (path) in `src/uci.c` / `inc/uci.h`.
   - Consider options for `BookRandomness` and `BookWeight`.

3. Implement a book module:
   - Create `src/book.c` and `inc/book.h` with a small API:
     - `bool book_load(const char *path);`
     - `void book_unload(void);`
     - `bool book_probe(const Board *b, Move *out_move);` // returns a chosen book move if available
   - If using PolyGlot, implement PolyGlot probe code (parse .bin headers and entries) or reuse a small reader.
   - If using FEN/JSON, keep an in-memory hash (e.g., unordered_map keyed by FEN or Zobrist key).

4. Integrate with search/UCI flow:
   - At the start of `find_best_move()` or in the UCI `go` handler, if `UseBook` is enabled, call `book_probe()`.
   - If it returns a move, emit `bestmove <move>` immediately (and log) without launching a search.
   - Optionally: use book moves only for the first N plies or when root depth < D.

5. Move legality and conversion:
   - Convert book move notation to engine `Move` objects using existing move parsing utilities (ensure promotion/castling formats match).
   - Always validate the probed move is legal in the current position before returning it.

6. Randomization and selection policy:
   - If multiple moves exist for the same key, choose based on weight/frequency with optional randomness.
   - Respect `BookRandomness` option to make play less deterministic.

7. Persistence & learning (optional):
   - Add lightweight learning counters (win/loss) per book entry and a periodic save to an append file.
   - Keep learning optional and documented for reproducibility.

8. Tests & regression checks:
   - Add unit tests that load a small test book and verify `book_probe()` returns legal moves for sample positions.
   - Add integration tests that run a short game with `UseBook=1` to verify early termination and `bestmove` emission.

Edge cases / gotchas:

- Key consistency: PolyGlot requires exact Zobrist keys; if Zobrist isn't available, prefer FEN-based books.
- Book move legality: always validate the move against current legal move list — don't assume book moves are legal after transpositions or illegal FENs.
- Book vs ponder: decide how book moves interact with pondering/ponderhit — typically books are used only for mainline play.
- UCI behavior: when emitting `bestmove` from a book, still follow UCI rules (emit ponder if supported, flush stdout).

Files to touch:

- `src/book.c`, `inc/book.h` — book loading/probing implementation
- `src/uci.c` — UCI options (`UseBook`, `BookFile`, `BookRandomness`) and integration in `go`/`find_best_move`
- `tests/` — add `book_tests.c` and small test book files under `tests/data/book/`
- `Makefile` — add build rule for `book_tests` if necessary

Quick test / usage example:

- Run the engine with a test book and UCI options (example shown for local testing):

```bash
# start engine in terminal and send UCI commands manually or from a GUI
# In UCI: setoption name UseBook value true
# setoption name BookFile value tests/data/book/test.bin
# position startpos
# go
# engine should emit bestmove from the book if available
```

Security / licensing note:

- Many public opening books carry licenses or usage restrictions — confirm license compatibility before bundling or redistributing a book file in the repository.

## Checklist — adding Syzygy endgame tablebases

Goal: integrate Syzygy (WDL/DTZ) endgame tablebase probing so the engine can detect exact wins/losses/draws in endgames and play optimal moves without search when table data is available.

Background & choices:

- Syzygy provides two common table types: WDL (win/draw/loss outcomes) and DTZ (distance-to-zero, useful for 50-move rule handling). For best practical results, support both: probe WDL for quick outcome checks and DTZ for move selection that respects 50-move rule and black/white DTZ semantics.
- You can either link to an existing Syzygy probing library (recommended) or implement a minimal on-disk probe reader. Using a well-tested library reduces bugs and is faster to ship.

Steps:

1. Decide and add a UCI option and config for tablebase paths:

   - `UseTablebase` (bool)
   - `TBPath` (path or comma-separated list of directories)
   - `PreferDTZ` (bool) — whether to use DTZ moves when available

   Add these options in `src/uci.c` / `inc/uci.h` so GUIs can configure them at runtime.

2. Choose probe strategy / library:

   - Option A (recommended): Link or vendor a small Syzygy probe library (e.g., `syzygy` C probe or a lightweight MIT-licensed probe) and expose a thin wrapper in `src/tb.c`.
   - Option B: Implement on-disk probing yourself (read TB blocks and index). This is more work and error-prone.

3. Implement a tablebase module API (`inc/tb.h`, `src/tb.c`):

   - `bool tb_init(const char *path_list);` // initialize and open available TB directories
   - `void tb_shutdown(void);`
   - `int tb_probe_wdl(const Board *b);` // returns WDL enum (WIN/DRAW/LOSS/UNKNOWN)
   - `int tb_probe_dtz(const Board *b);` // returns DTZ in plies or special code for unknown
   - `bool tb_get_move_wdl(const Board *b, Move *out_move);` // optional: best move from TB

   Keep the API small and documented.

4. Board -> TB input mapping:

   - Syzygy probes typically use a board-key computed from piece placements, side to move, castling rights, and en-passant. Use an existing library's conversion or implement a converter that turns your `Board` into the probe format (FEN or the library struct).
   - Important: En-passant handling must follow Syzygy expectations; often TB probing ignores en-passant unless relevant to legal captures.

5. Integration point (where to probe):

   - Probe early in `find_best_move()` before launching a search. If `UseTablebase` is enabled and a TB result is available for the current side and position:
     - If WDL says LOSS for side-to-move: pick a move that maximizes practical chances (or allow search). If WDL says WIN and a TB move is available, emit that move immediately.
     - Prefer to use DTZ for move selection when available to avoid 50-move-rule issues (DTZ tells you how many plies to a zeroing event).
   - Alternatively probe in `alphabeta()` at node entry: if a tablebase provides an exact outcome and the entry depth is sufficient, you may use it to return a terminal score.

6. Mapping TB results to engine scores:

   - WDL -> centipawn mapping is necessary to integrate with alpha/beta:
     - WIN: large positive score (e.g., +MATE_VALUE - dtz), LOSS: large negative, DRAW: 0.
     - When using DTZ, encode distance-to-zero as mate-ish adjustments (e.g., WIN with a smaller margin if DTZ is large). Ensure consistency with mate distance handling in the rest of the engine.

7. Move selection from TB:

   - If a list of TB-legal moves is provided, prefer moves that minimize DTZ (shortest path to the desired outcome) when `PreferDTZ` is true.
   - Validate returned moves against the engine's legal move generator before emitting (defensive check).

8. Performance & caching:

   - Probing can be relatively cheap but may still be expensive for large TB sets. Cache recent probes keyed by a hash of the board (Zobrist key or FEN) to avoid duplicate disk hits.
   - Make cache size configurable and thread-safe if the engine uses multiple threads in the future.

9. Tests & validation:

   - Unit tests that load a minimal test TB set (or mock probe) and verify `tb_probe_wdl()` and `tb_probe_dtz()` return expected values for known positions.
   - Integration tests that set `UseTablebase=1` and verify the engine emits TB moves early and obeys DTZ-based selection.

10. Licensing & distribution:

    - Syzygy table files are large and may have distribution/licensing considerations; do not add TB files to the repo. Document in README how to obtain TBs and configure `TBPath`.
    - If bundling or linking a probing library, verify its license compatibility with your project (prefer permissive licenses).

Files to touch:

- `inc/tb.h` — TB API declarations
- `src/tb.c` — TB init/shutdown/probe wrappers
- `src/uci.c` — add UCI options (`UseTablebase`, `TBPath`, `PreferDTZ`) and UCI handling
- `src/search.c` / `src/uci.c` — probe integration (start of `find_best_move()` and/or node entry in `alphabeta()`)
- `tests/` — `tb_tests.c` and small TB mocks or integration tests
- `README.md` or `docs/How_It_Works.md` — document how to download/point to TB files and expected behavior

Quick test / usage example:

```bash
# start engine, then via UCI:
# setoption name UseTablebase value true
# setoption name TBPath value /path/to/syzygy
# position startpos moves 1. e4 e5 2. Nf3 Nc6 ... (an endgame FEN)
# go
# engine should probe TB and, if exact outcome/move exists, emit bestmove from TB
```

Edge cases / gotchas:

- DTZ vs WDL: DTZ is more useful for real play (handles 50-move issues), WDL is smaller and faster to probe but less precise for rule-sensitive play.
- En-passant and castling bits must follow TB conventions.
- Tablebases are large; prefer probing libraries that support directory lists and lazy-loading.

## Quick testing & validation

To run the test suite after implementing either feature:

```bash
make
make unit_tests
./unit_tests
```

Add a small regression test for null-move and TTable that asserts the engine returns the same `bestmove` on sample positions as before (or within tolerances for speedups).

## Quick performance checklist (after implementation)

- Run a set of perft or depth-limited tests and record nodes/sec before/after.

- Monitor `pokey_engine.log` for any suspicious increases in tactical misses or incorrect bestmoves.

- Use AddressSanitizer build (`make unit_tests_asan`) to check for memory issues with TTable pointers.

---

## Images

SVG diagrams are included under `docs/images/`:

- `docs/images/search_tree.svg` — search tree with highlighted PV path.
- `docs/images/pv_walkthrough.svg` — iterative-deepening PV walkthrough.

You can embed these images in the markdown using standard image syntax, for example:

```markdown
![Search tree](images/search_tree.svg)
![PV walkthrough](images/pv_walkthrough.svg)
```
