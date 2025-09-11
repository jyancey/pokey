# Move Evaluation Improvements for Pokey Chess Engine

This document analyzes the current move ordering issues and provides specific recommendations to improve opening play and reduce excessive capture preference.

## Current Problems Identified

### 1. **Massive Capture Bias** (`src/search.c:33`)
```c
#define SCORE_CAPTURE_BASE 1000000  // Captures get 1 million points!
#define SCORE_PROMO_BASE 800000     // Promotions get 800k
#define SCORE_KILLER_PRIMARY 700000  // Killers only get 700k
```

**Problem**: Any capture automatically scores 1,000,000+ points, while development moves get tiny scores from piece-square tables (max ~50 points). This makes captures 20,000x more valuable than positional moves.

**Root Cause**: The engine treats a pawn capture as equally important as avoiding checkmate, completely overwhelming any positional considerations.

### 2. **Missing Development Evaluation**
Your piece-square tables encourage development but are completely overwhelmed by capture scores. The engine has no explicit awareness of:
- **Piece development state**: Whether pieces are on starting squares vs developed positions
- **Opening phase detection**: No differentiation between opening, middlegame, and endgame priorities
- **Tempo considerations**: No concept of time/initiative in the opening
- **King safety**: No special emphasis on castling in the opening

### 3. **Opening Book Limitations**
Your `simple.book` has very few entries and doesn't cover common development patterns beyond the first few moves:
- Only covers 1.e4 responses
- Missing knight development patterns (Nf3, Nc3)
- No bishop development entries
- No castling guidance
- Limited depth (2-3 moves)

### 4. **No Game Phase Awareness**
The current evaluation treats all positions identically:
- Opening positions evaluated like endgames
- No phase-specific move prioritization
- Material exchanges treated same regardless of game stage
- Early queen moves not penalized

## Analysis of Current Move Scoring (`src/search.c:187`)

```c
static int score_move(const Move *move, int depth) {
  int score = 0;
  score += mvv_lva_score(move);      // 1,000,000+ for any capture
  score += promotion_bonus(move);    // 800,000+ for promotions
  score += killer_bonus_at_depth(move, depth); // 700,000 max
  score += history_bonus(move);      // Very small values
  return score;
}
```

**Score Hierarchy Issues**:
1. **Any capture**: 1,000,000+ points (even QxP losing the queen)
2. **Promotions**: 800,000+ points
3. **Killer moves**: 700,000 points max
4. **Development**: ~50 points from piece-square tables
5. **History**: Negligible values

This explains why the engine captures pawns with the queen rather than developing pieces - the scoring system is fundamentally unbalanced.

## Specific Improvements

### 1. **Phase-Aware Move Ordering**

#### Game Phase Detection
```c
#define OPENING_MATERIAL_THRESHOLD 6200  // Both sides have most pieces
#define MIDDLEGAME_MATERIAL_THRESHOLD 2500  // Transition point
#define ENDGAME_MATERIAL_THRESHOLD 1300   // Few pieces left

typedef enum GamePhase {
    OPENING_PHASE,
    MIDDLEGAME_PHASE, 
    ENDGAME_PHASE
} GamePhase;
```

#### Material Count Implementation
Count remaining material to determine game phase:
- **Opening**: 6200+ total material (most pieces on board)
- **Middlegame**: 2500-6200 material (pieces exchanged)
- **Endgame**: <1300 material (few pieces remaining)

### 2. **Rebalanced Move Ordering Scores**

```c
// Current (problematic) values:
#define SCORE_CAPTURE_BASE 1000000    // Way too high!

// Proposed balanced values:
#define SCORE_CAPTURE_BASE 50000      // Reduced from 1,000,000
#define SCORE_GOOD_CAPTURE 30000      // QxP, RxN, etc. (positive trades)
#define SCORE_BAD_CAPTURE 5000        // QxN when losing material
#define SCORE_DEVELOPMENT 25000       // NEW: Reward piece development
#define SCORE_CASTLING 20000          // NEW: Encourage castling  
#define SCORE_CENTER_CONTROL 15000    // NEW: Central square control
#define SCORE_KILLER_PRIMARY 10000    // Reduced but still significant
#define SCORE_PROMO_BASE 40000        // Reduced but still high priority
```

**Rationale**: Makes development moves competitive with bad captures while preserving tactical calculation ability.

### 3. **Development Detection Functions**

#### Piece Development Status
```c
static int is_piece_developed(const Board *brd, int piece, int row, int col) {
    int piece_type = get_piece_type(piece);
    int is_white = is_white_piece(piece);
    
    switch (piece_type) {
        case KNIGHT:
            // Knights developed if off back rank
            return (is_white && row != 7) || (!is_white && row != 0);
            
        case BISHOP:
            // Bishops developed if off back rank
            if ((is_white && row == 7) || (!is_white && row == 0)) return 0;
            return 1;
            
        case QUEEN:
            // Queen should stay back in opening
            return 0; // Discourage early queen moves
            
        case KING:
            // King "developed" if castled
            return (is_white && (row != 7 || col != 4)) || 
                   (!is_white && (row != 0 || col != 4));
    }
}
```

#### Development Move Recognition
```c
static int is_development_move(const Board *brd, const Move *move) {
    int piece_type = get_piece_type(move->piece);
    int from_row = move->from_row;
    
    // Check if moving from starting position
    int is_white = is_white_piece(move->piece);
    int starting_rank = is_white ? 7 : 0;
    
    if (from_row != starting_rank) return 0; // Already developed
    
    switch (piece_type) {
        case KNIGHT:
        case BISHOP:
            return 1; // Any minor piece move from back rank
        case QUEEN:
            return 0; // Discourage early queen development
        default:
            return 0;
    }
}
```

### 4. **Enhanced Move Scoring Function**

#### Phase-Aware Scoring
```c
static int score_move(const Board *brd, const Move *move, int depth) {
    int score = 0;
    GamePhase phase = get_game_phase(brd);
    
    // Captures: phase-dependent evaluation
    if (is_capture_move(move)) {
        int mvv_lva = mvv_lva_score(move);
        
        if (phase == OPENING_PHASE) {
            // Be selective about captures in opening
            if (mvv_lva > SCORE_CAPTURE_BASE + 4000) {
                score += mvv_lva * 0.6; // Good captures: reduced emphasis
            } else {
                score += mvv_lva * 0.3; // Bad captures: heavily penalized
            }
        } else {
            score += mvv_lva; // Full tactical value in middle/endgame
        }
    }
    
    // Development bonuses (opening phase only)
    if (phase == OPENING_PHASE) {
        if (is_development_move(brd, move)) {
            score += SCORE_DEVELOPMENT;
        }
        if (is_castling_move(move)) {
            score += SCORE_CASTLING;
        }
        if (is_center_control_move(move)) {
            score += SCORE_CENTER_CONTROL;
        }
        
        // Penalize early queen moves
        if (get_piece_type(move->piece) == QUEEN && !is_capture_move(move)) {
            score -= SCORE_DEVELOPMENT;
        }
    }
    
    // Existing bonuses
    score += promotion_bonus(move);
    score += killer_bonus_at_depth(move, depth);
    score += history_bonus(move);
    
    return score;
}
```

### 5. **Supporting Functions**

#### Center Control Detection
```c
static int is_center_control_move(const Move *move) {
    int to_row = move->to_row, to_col = move->to_col;
    // Central squares: d4, d5, e4, e5 and extended center
    return ((to_row == 3 || to_row == 4) && (to_col >= 2 && to_col <= 5)) ||
           ((to_row >= 2 && to_row <= 5) && (to_col == 3 || to_col == 4));
}
```

#### Castling Move Detection  
```c
static int is_castling_move(const Move *move) {
    int piece_type = get_piece_type(move->piece);
    if (piece_type != KING) return 0;
    
    int col_diff = abs(move->to_col - move->from_col);
    return col_diff > 1; // King moves more than 1 square = castling
}
```

### 6. **Enhanced Opening Book Entries**

Add these entries to `simple.book` for better opening coverage:

```
# Development-focused opening lines
startpos g1f3 12    # King's knight development - high priority
startpos b1c3 10    # Queen's knight development  
startpos f1e2 8     # King's bishop development
startpos c1f4 8     # Queen's bishop development
startpos e1g1 15    # Castling kingside (if supported)

# After 1.e4 e5 - proper development
rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2 g1f3 15
rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2 b8c6 12
rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2 g8f6 10

# Discourage bad moves with very low weights
rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1 d8h4 1  # Early queen
```

## Implementation Strategy

### **Phase 1: Immediate Fixes (High Impact, Low Risk)**
1. **Reduce capture bias**: Change `SCORE_CAPTURE_BASE` from 1,000,000 to 50,000
2. **Test basic functionality**: Verify engine still plays tactically sound moves
3. **Expand opening book**: Add 20-30 development-focused entries

**Expected Result**: Significant improvement in opening play within hours of implementation.

### **Phase 2: Add Development Logic (Medium Effort)**
1. **Implement game phase detection**: Add material counting function
2. **Add development move recognition**: Detect pieces leaving starting squares
3. **Integrate into move scoring**: Reward development in opening phase only

**Expected Result**: Engine will naturally develop pieces and castle early.

### **Phase 3: Advanced Features (Lower Priority)**
1. **Center control evaluation**: Reward central square occupation
2. **Early queen penalties**: Actively discourage premature queen development
3. **Tempo considerations**: Consider initiative and time factors

### **Phase 4: Refinement and Tuning**
1. **Balance testing**: Ensure tactical strength preserved
2. **Parameter tuning**: Adjust score values based on play testing
3. **Book expansion**: Add more sophisticated opening lines

## Expected Results After Implementation

### **Opening Play Improvements**
- ✅ **Natural Development**: Knights and bishops developed before random captures
- ✅ **King Safety**: Castling prioritized in opening positions
- ✅ **Center Control**: Pawns and pieces fighting for central squares
- ✅ **Reduced Queen Sorties**: No more early queen adventures
- ✅ **Positional Understanding**: Makes developing moves when no tactics exist

### **Preserved Strengths**
- ✅ **Tactical Calculation**: Still finds combinations and threats
- ✅ **Material Evaluation**: Still avoids losing pieces unnecessarily
- ✅ **Search Depth**: No impact on search algorithm efficiency
- ✅ **Endgame Play**: Phase detection ensures endgame priorities unchanged

### **Performance Metrics**
- **Opening Phase**: Should reach developed positions 4-6 moves faster
- **Tactical Accuracy**: Should remain unchanged or improve slightly
- **Playing Style**: More positional in opening, equally tactical in middlegame
- **Book Usage**: Better coverage of common opening variations

## Testing and Validation

### **Unit Tests to Add**
1. **Phase Detection**: Verify correct opening/middlegame/endgame identification
2. **Development Recognition**: Test piece development status detection
3. **Move Scoring**: Validate balanced scores for development vs captures
4. **Integration**: Ensure changes don't break existing search functionality

### **Play Testing Protocol**
1. **Self-Play**: Engine vs previous version in opening positions
2. **Book Coverage**: Verify improved opening repertoire
3. **Tactical Regression**: Ensure no loss of tactical strength
4. **Human Evaluation**: More natural-feeling opening play

### **Success Metrics**
- Opening development completed 2-3 moves earlier on average
- Castling frequency increased from ~60% to ~85% in appropriate positions
- Early queen moves reduced by 70%+ in opening positions
- Maintained or improved tactical calculation strength

## File Changes Required

### **Primary Changes**
- `src/search.c`: Modify `score_move()` function and add phase detection
- `simple.book`: Expand with development-focused opening entries

### **New Functions to Add**
- `get_game_phase()`: Material-based phase detection
- `is_development_move()`: Recognize development moves
- `is_center_control_move()`: Identify central square control
- `is_castling_move()`: Detect castling moves

### **Constants to Update**
- Rebalance all `SCORE_*` constants in `src/search.c`
- Add new scoring categories for development features

## Conclusion

The root cause of Pokey's capture obsession is a **20,000x scoring imbalance** between captures and positional moves. By implementing phase-aware evaluation with balanced scoring, the engine will develop a much more natural opening style while preserving its tactical calculation abilities.

The proposed changes maintain the engine's educational value while significantly improving its chess understanding, making it both a better learning tool and a stronger player.

---

*Analysis and recommendations prepared September 2025 for the Pokey chess engine improvement project.*