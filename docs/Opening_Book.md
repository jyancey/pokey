# Opening Book System

This document explains how Pokey's opening book system works, its file format, and how to add new openings to the book.

## Overview

Pokey uses a simple text-based opening book system that maps chess positions (in FEN notation) to recommended moves with associated weights. The system supports:

- Standard chess openings
- Custom opening lines
- Weighted move selection
- Position matching by piece placement

## File Format

The opening book uses a simple text format with one entry per line:

```text
<FEN> <UCI_MOVE> [WEIGHT]
```

Where:

- `FEN` is either:
  - A full FEN position string
  - The special keyword `startpos` for the initial position
  - A piece-placement FEN prefix (matches any position with that piece arrangement)
- `UCI_MOVE` is a move in UCI format (e.g., `e2e4`, `e7e8q` for promotion)
- `WEIGHT` is an optional integer (defaults to 1) indicating move preference

### Example Entries

```text
# Initial position responses
startpos e2e4 10          # e4 with high weight
startpos d2d4 8           # d4 with medium weight
startpos c2c4 6           # c4 with lower weight

# After 1.e4
rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1 e7e5 10  # e5 reply
rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1 c7c5 9   # Sicilian

# Development moves
startpos g1f3 5           # Nf3 development
startpos b1c3 4           # Nc3 development
```

## How It Works

### Technical Details

#### Move Selection

The engine uses a deterministic weighted random selection algorithm to choose between available moves. For test reproducibility, this selection can be seeded (default seed is 0xC0FFEE if unspecified). The probability of selecting each move is proportional to its weight relative to the total weight of all available moves for a position.

#### Position Matching

1. When looking up a position:
   - First tries exact FEN match
   - Then tries matching piece placement prefix
   - Returns the best-weighted move for the matched position

2. Weights determine move selection:
   - Higher weights = more likely to be chosen
   - Proportional selection when multiple moves exist
   - Minimum weight is 1 (automatically corrected if lower)

### Book Loading

The book is loaded:

1. Automatically from `pokey.book` in the current directory at startup
2. Or via UCI option `BookFile` to specify a custom path
3. Changes require engine restart to take effect

## Adding New Openings

To add new openings to the book:

1. Create or edit `pokey.book` (or your custom book file)
2. Add entries in the format `<FEN> <MOVE> [WEIGHT]`
3. Use `#` for comments to document opening names/variations
4. Group related variations together for maintainability

### Example: Adding a New Opening Line

```text
# Ruy Lopez
startpos e2e4 10                # 1.e4
# After 1.e4 e5
rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1 e7e5 10
# After 1.e4 e5 2.Nf3
rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2 g1f3 9
# After 1.e4 e5 2.Nf3 Nc6
rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2 b8c6 8
# After 1.e4 e5 2.Nf3 Nc6 3.Bb5
r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3 f1b5 10
```

### Weight Guidelines

- Main line moves: 8-10
- Strong alternatives: 5-7
- Playable but less common: 3-4
- Experimental lines: 1-2

## Testing Book Entries

1. Build the engine with the book:

   ```bash
   make
   cp your_book.book pokey.book
   ```

2. Test via UCI interface:

   ```text
   position startpos
   go depth 1
   ```

   The engine will log the detected opening and book move.

## Implementation Details

- Simple hash table with chaining for collisions
- FNV-1a hash function for position lookup
- Memory-efficient string storage
- Thread-safe read-only access
- O(1) average case position lookup

For internal implementation details, see:

- `src/book.c` - Core implementation
- `inc/book.h` - Public interface
- `tests/book_test.c` - Unit tests and examples
