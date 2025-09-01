# Universal Chess Interface (UCI) — Quick Reference

_Adapted from the UCI specification (April 2006) and reformatted for readability._

## Overview

- UCI is a text-based protocol for communication between a chess GUI and an engine.
- Communication happens over standard input/output (stdin/stdout).
- The engine must parse commands line-by-line; each command ends with a newline (\n).
- Arbitrary whitespace between tokens is allowed; token parsing should be robust.
- The engine must always accept input even while thinking (searching).
- The engine starts in a passive/forced mode and must only search after a `go` command.

## Move format

- Moves are in long algebraic notation: `e2e4`, `e7e8q` (promotion), castling `e1g1`.
- Nullmove (explicit) must be represented as `0000`.

## GUI → Engine: Commands

All GUI-to-engine commands are plain text lines. Engines should ignore unknown tokens and continue parsing the rest of the line.

### 1) `uci`

- Switch the engine to UCI mode.
- Engine must respond with identification (`id`) then zero or more `option` lines and finally `uciok`.

Example response (engine):

```text
id name MyEngine
id author Someone
option name Hash type spin default 1 min 1 max 128
uciok
```

### 2) `debug [on|off]`

- Toggle debug mode (engine can send extra `info string` output when enabled).
- Allowed at any time, including during search.

### 3) `isready`

- Synchronization command. Engine must reply `readyok` when it has processed prior commands.
- When engine is initializing long-running resources (e.g., tablebases), GUI uses this to wait.
- If sent while searching, engine must still reply immediately with `readyok` (without stopping search).

### 4) `setoption name <id> [value <x>]`

- Change engine options.
- `name` and `value` are case-insensitive; values may contain spaces.
- Sent only when engine is waiting (not searching).

Example:

```text
setoption name Hash value 32
setoption name Clear Hash
```

### 5) `register ...`

- Registration flow for copy-protected engines. Tokens: `later`, `name <x>`, `code <y>`.
- Examples: `register later`, `register name Foo code 12345`

### 6) `ucinewgame`

- Signals a new game (clear caches/TT/history if used).
- GUI should follow `ucinewgame` with `isready` to wait for engine completion.

### 7) `position [fen <fenstring> | startpos] [moves <m1> ... <mk>]`

- Sets up the internal board to the FEN or start position and applies the optional moves sequence.
- `startpos` is shorthand for standard initial position.
- If position is from a different game than previously sent, GUI should have sent `ucinewgame`.

### 8) `go [params...]`

- Start searching on the current position. Parameters are optional; missing params mean "no restriction."
- Common parameters:

  - `searchmoves <move1> ...` — restrict search to these moves only
  - `ponder` — enter pondering mode (do not stop automatically)
  - `wtime <ms>` / `btime <ms>` — time remaining for white/black in ms
  - `winc <ms>` / `binc <ms>` — increment per move in ms
  - `movestogo <x>` — moves until next time control
  - `depth <x>` — search x plies
  - `nodes <x>` — search x nodes
  - `mate <x>` — search for mate in x moves
  - `movetime <ms>` — search exactly x milliseconds
  - `infinite` — search until `stop`

### 9) `stop`

- Request the engine to stop searching as soon as possible and return `bestmove` + optional `ponder`.

### 10) `ponderhit`

- Sent when the user played the move the engine was pondering; engine should switch from pondering to normal search (continue searching).

### 11) `quit`

- Engine should terminate as soon as possible.

## Engine → GUI: Responses

### `id name <x>` / `id author <x>`

- Sent after `uci` to identify the engine.

### `option name ... type ...` (multiple forms)

- The engine announces tunable parameters via `option` lines after `uci`.
- Types include: `check` (bool), `spin` (integer), `combo` (enumeration), `button`, `string`.
- Additional tokens: `default`, `min`, `max`, and `var` for combo choices.

Example:

```text
option name Nullmove type check default true
option name Selectivity type spin default 2 min 0 max 4
option name Style type combo default Normal var Solid var Normal var Risky
```

### `uciok`

- Sent when the engine finished the identification & option exchange and is ready to operate in UCI mode.

### `readyok`

- Reply to `isready` when engine has finished processing previous commands.

### `bestmove <move> [ponder <move2>]`

- Sent when search finishes for a `go` command.
- `move` is the engine's chosen move; `ponder` optionally contains the recommended ponder move.
- For null/no-move use `0000`.

### `info ...`

- Used to stream search information during thinking. Any subset of fields may be present; multiple fields can be sent in one line.
- Common fields:

  - `depth <x>` — current search depth (plies)
  - `seldepth <x>` — selective depth
  - `time <ms>` — elapsed search time (ms)
  - `nodes <x>` — nodes searched
  - `nps <x>` — nodes per second
  - `pv <m1> ...` — principal variation (best line)
  - `score cp <x>` or `score mate <y>` — evaluation in centipawns or mate distance (moves)
  - `multipv <n>` — multi-PV index
  - `hashfull <x>`, `tbhits <x>`, `sbhits <x>`, `cpuload <x>`, `currmove <m>`, `currmovenumber <n>`
  - `string <text>` — arbitrary textual info; rest of line is the string
  - `refutation <m1> <m2> ...` — refutation line
  - `currline <cpunr> <moves...>` — current line per CPU (for multi-threaded engines)

- `info` lines should be sent periodically and before `bestmove` as a final summary.

### `copyprotection` / `registration`

- Optional commands for copy-protected or licensed engines; typical flow is `copyprotection checking` → `copyprotection ok|error` and `registration checking` → `registration ok|error`.

## Options & GUI interaction notes

- GUIs build option dialogs from `option` lines; options with prefix `UCI_` are special and may be handled by the GUI.
- Engines should not assume the GUI will always send `ucinewgame` — treat it as optional but useful.
- Unknown `option` names should be ignored gracefully by the engine.

## Robustness and parsing guidance

- Engines must handle arbitrary whitespace and be liberal in parsing.
- Ignore unknown tokens; continue parsing the rest of the line.
- For safety, trim and validate tokens (ranges, numeric conversions) and log parse failures.
- When changing options at startup that require initialization (e.g., tablebase paths), the GUI may call `isready` and wait for `readyok`.

## Examples (typical GUI↔engine exchange)

1) Engine startup and options exchange

```text
GUI: uci
Engine: id name MyEngine
Engine: id author Someone
Engine: option name Hash type spin default 1 min 1 max 128
Engine: option name NalimovPath type string default <empty>
Engine: uciok
```

2) Setting options and ready sync

```text
GUI: setoption name Hash value 32
GUI: setoption name NalimovPath value d:\\tb;c:\\tb
GUI: isready
Engine: readyok
```

3) Play/search example

```text
GUI: ucinewgame
GUI: position startpos moves e2e4 e7e5
GUI: go infinite
... engine streams info lines ...
GUI: stop
Engine: info string final stats
Engine: bestmove g1f3 ponder d8f6
```

## Implementation checklist for engine authors

- [ ] Implement `uci` handshake: `id`, `option` lines, `uciok`.
- [ ] Implement `isready` → `readyok` semantics.
- [ ] Implement `position` parsing (`startpos`, `fen`, moves list) and safe move application.
- [ ] Implement `go` parameter parsing (depth, movetime, nodes, mate, movestogo, wtime/btime/winc/binc, searchmoves, ponder).
- [ ] Implement `bestmove` output; use `0000` for nullmove.
- [ ] Emit `info` lines with PV, depth, nodes, score, nps regularly.
- [ ] Implement `setoption` parsing and option state management.
- [ ] Add tests for the above and run with sanitizers where appropriate.

---

_End of document._
