---
post_title: 'Chess Engine Architecture and Implementation'
author1: 'Pokey Development Team'
microsoft_alias: 'pokey-dev'
ai_note: 'assisted'
summary: 'Comprehensive documentation of Pokey chess engine architecture, search algorithms, board representation, and implementation details.'
# internal-doc (slug/featured_image intentionally omitted)
post_date: '2025-09-11'
---

# Chess Engine Architecture and Implementation

This document provides a comprehensive technical overview of how the Pokey chess engine works, covering board representation, move generation, evaluation, search algorithms, and the novel MCTS integration for move ordering.

## High-Level Architecture Overview

Pokey is designed as a traditional chess engine with innovative modern elements. The core architecture follows established patterns while incorporating novel features like MCTS-based move ordering for improved search efficiency.

### Core Components and Flow

1. **UCI Interface** (`src/uci.c`)
   - Handles communication with chess GUIs via UCI protocol
   - Parses commands and manages engine state
   - Emits search progress and best moves

2. **Search Controller** (`src/search.c`)
   - Manages iterative deepening with `find_best_move()`
   - Orchestrates NegaScout search at each depth
   - Tracks and updates principal variation (PV)

3. **Move Generation** (`src/movegen.c`)
   - Fast, efficient legal move generation
   - Two-phase approach: pseudo-legal generation + legality filtering
   - Memory-efficient move list management

4. **Board Representation** (`src/board.c`)
   - Compact, efficient board state tracking
   - Fast make/unmake move operations
   - Comprehensive game state validation

5. **Position Evaluation** (`src/board_eval.c`)
   - Material evaluation with piece-square tables
   - Phase-aware positional scoring
   - Efficient incremental updates

6. **MCTS Integration** (`src/mcts.c`)
   - Novel move ordering enhancement
   - Lightweight Monte Carlo Tree Search
   - Delta-based reward shaping

## Board Representation

The engine uses a simple yet efficient board representation that balances clarity with performance.

### Board Structure

The core board state is represented in `inc/board.h`:

```c
typedef struct Board {
  int squares[BOARD_SIZE][BOARD_SIZE];  // 8x8 array of pieces
  int side_to_move;                     // WHITE or BLACK
  int castling_rights;                  // Encoded as bit flags
  int en_passant_square;                // Square behind pushed pawn or -1
  int halfmove_clock;                   // Moves since capture/pawn advance
  int fullmove_number;                  // Game move counter
} Board;
```

### Piece Encoding

Pieces are represented as integers with bit flags for efficient type and color operations:

- **Type bits (0-2)**: PAWN=1, KNIGHT=2, BISHOP=3, ROOK=4, QUEEN=5, KING=6
- **Color bit**: WHITE=0x08, BLACK=0x10

This encoding enables fast piece manipulation with simple bitwise operations:

```c
int get_piece_type(int piece) { return (piece & PIECE_TYPE_MASK); }
int get_piece_color(int piece) { return (piece & (WHITE | BLACK)); }
int is_white_piece(int piece) { return (piece & WHITE); }
int is_black_piece(int piece) { return (piece & BLACK); }
```

### Move Structure

Moves are tracked with comprehensive state for efficient make/unmake operations:

```c
typedef struct Move {
  int from_row, from_col;           // Source square
  int to_row, to_col;               // Destination square
  int piece;                        // Moving piece
  int captured_piece;               // Captured piece (or 0)
  int flags;                        // Special move flags
  int prev_castling;               // State backup for unmake
  int prev_en_passant_sq;          // Backup for unmake
} Move;
```

The move structure includes backup fields for game state, enabling fast move reversal during search - critical for efficient tree traversal.

### Recent Safety Improvements

The board representation code received defensive hardening updates in 2025:

- All pointer-difference computations now use `ptrdiff_t` before unsigned casts
- Buffer operations check `snprintf`/`vsnprintf` return values
- Array bounds are validated before indexing
- Memory allocation has proper overflow checks

These improvements ensure robust operation even under memory pressure or with malformed inputs.

## Search Algorithm: NegaScout with MCTS Enhancement

Pokey implements a NegaScout (Principal Variation Search) algorithm, enhanced with a novel MCTS-based move ordering system.

### Search Controller

The entry point is `find_best_move()` in `src/search.c`, which implements iterative deepening:

1. **Search Setup**
   - Initialize search bounds and PV tracking
   - Reset move ordering statistics (killers, history)
   - Prepare time management

2. **Iterative Deepening**
   - Progressively search depths 1,2,3...N
   - Each depth refines previous PV
   - Early exit on time/node limits

3. **Principal Variation**
   - Track best line through `SearchResult` structure
   - PV updated after each completed depth
   - Emit UCI info with score/depth/PV

### NegaScout Implementation

The core search is implemented in `negascout()` which combines alpha-beta pruning with principal variation optimization:

1. **Node Processing**
   - Terminal position check
   - Transposition table lookup
   - Static evaluation if leaf

2. **Move Generation & Ordering**
   - Generate legal moves
   - Apply MCTS-based ordering
   - Consider captures/killers/history

3. **Principal Variation Search**
   - Full-width search on first move
   - Null-window search on remaining moves
   - Re-search if null-window fails high

4. **PV Construction**
   - Best move placed in PV[0]
   - Child PV appended recursively
   - Length tracked for accurate reporting

### Move Ordering System

The move ordering combines traditional heuristics with MCTS guidance:

1. **Primary Scores**
   - Captures (MVV-LVA scoring)
   - Promotions (by piece value)
   - Killer moves (2 per ply)
   - History heuristic (depth-weighted)

2. **MCTS Enhancement**
   - Lightweight MCTS prior for each move
   - Budget-constrained rollouts
   - Delta-based reward shaping
   - Blended with traditional scores

3. **Score Calculation**

   ```c
   int score = base_score +
               (is_capture ? mvv_lva_score(move) : 0) +
               (is_killer ? killer_score(move) : 0) +
               history_score(move) +
               mcts_prior_score(move);
   ```

The MCTS prior uses delta-based reward shaping: both immediate static prior and shallow rollout rewards are computed from evaluation deltas relative to the parent node. This stabilizes scores across material imbalances while preserving meaningful move differences.

## Position Evaluation

The evaluation system in Pokey combines material counting with sophisticated positional factors through piece-square tables and phase-aware scoring.

### Core Evaluation Function

The main evaluation is implemented in `board_eval()` (`src/board_eval.c`):

```c
int evaluate_board(const Board *brd) {
    int score = 0;
    score += evaluate_material(brd);
    score += evaluate_position(brd);
    return score * (brd->side_to_move == WHITE ? 1 : -1);
}
```

### Material Values

Standard piece valuations in centipawns:

- Pawn: 100 cp
- Knight: 320 cp
- Bishop: 330 cp (slight bishop bonus)
- Rook: 500 cp
- Queen: 900 cp
- King: 20000 cp (effectively infinite)

### Piece-Square Tables

Each piece type has position-dependent bonuses stored in 64-element arrays:

1. **Pawns**
   - Center control bonuses
   - Advanced pawn encouragement
   - Passed pawn detection
   - Backwards/isolated penalties

2. **Knights**
   - Strong central square preference
   - Outpost recognition
   - Edge square penalties

3. **Bishops**
   - Diagonal control bonuses
   - Mobility scoring
   - Bad bishop penalties

4. **Rooks**
   - Open file bonuses
   - 7th rank bonuses
   - Connected rook scoring

5. **Queens**
   - Modest centralization
   - Early development penalties
   - King tropism scoring

6. **Kings**
   - Safety evaluation
   - Pawn shield detection
   - Endgame centralization

### Phase-Aware Scoring

The evaluation recognizes three main game phases:

```c
#define OPENING_MATERIAL 6200    // Full complement of pieces
#define MIDDLEGAME_MATERIAL 2500 // Several exchanges
#define ENDGAME_MATERIAL 1300    // Few pieces remain
```

Evaluation terms are interpolated based on remaining material to smoothly transition priorities:

- Opening: Development and king safety
- Middlegame: Piece coordination and attack
- Endgame: King centralization and pawn advancement

### Performance Optimizations

1. **Incremental Updates**
   - Material count maintained during make/unmake
   - Piece-square table deltas applied incrementally
   - Phase detection uses running material total

2. **Memory Access**
   - Piece-square tables arranged for cache efficiency
   - Evaluation terms grouped by access pattern
   - Critical paths avoid pointer chasing

3. **SIMD Potential**
   - Array layout compatible with vector operations
   - Evaluation terms grouped for parallel computation
   - Future SIMD optimization hooks in place

## MCTS Integration

One of Pokey's innovative features is its integration of Monte Carlo Tree Search (MCTS) techniques into the traditional alpha-beta framework, specifically for move ordering enhancement.

### Design Philosophy

The MCTS integration is designed to be:

1. **Lightweight**: Minimal overhead to preserve NegaScout performance
2. **Complementary**: Enhances rather than replaces traditional ordering
3. **Adaptive**: Self-adjusting scores based on position context
4. **Memory Efficient**: Transient allocation with arena recycling

### Core MCTS Components

The implementation in `src/mcts.c` comprises several focused components:

```c
// Key function prototypes
void mcts_select_best_uct(MCTSNode *node);
void mcts_run_budget_loop(MCTSNode *root, int budget);
void mcts_seed_initial_rollouts(MCTSNode *node);
```

### Recent Implementation Notes

The MCTS code received a focused refactor for clarity and safety:

1. **Function Decomposition**
   - UCT selection extracted to `mcts_select_best_uct`
   - Budget management in `mcts_run_budget_loop`
   - Initial state handling in `mcts_seed_initial_rollouts`

2. **Memory Management**
   - Centralized arena allocation in `mcts_alloc_init_stats`
   - Proper cleanup of transient arrays
   - Malloc fallback tracking for constrained scenarios

3. **Reward Shaping**
   - Delta-based rewards prevent score saturation
   - Relative evaluation changes vs absolute scores
   - Tanh squashing for score normalization

### Integration with Search

The MCTS prior influences move ordering through a weighted blend:

```c
int final_score = (base_heuristic * 0.7) + (mcts_score * 0.3);
```

Key properties:

- Traditional ordering remains primary
- MCTS provides refinement for similar moves
- Weights tuned empirically for performance
- Zero impact on final evaluation

## Conclusion

Pokey demonstrates how traditional chess engine architecture can be enhanced with modern techniques while maintaining clarity and efficiency. The combination of:

- Clean, efficient board representation
- Robust NegaScout implementation
- Sophisticated evaluation system
- Innovative MCTS move ordering

Creates an engine that serves both as a practical chess player and an excellent educational resource for chess programming concepts.

The recent safety improvements and MCTS integration showcase Pokey's ongoing evolution, balancing innovation with maintainability and robust operation.

## Last Updated

September 2025
