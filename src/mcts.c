/* @(#)mcts.c - Lightweight MCTS-based move ordering (UCT + shallow rollouts).
 *
 * Minimal, inexpensive Monte Carlo Tree Search (MCTS) scoring for move
 * ordering only. Provides a tiny UCT loop per node that runs a small
 * number of shallow rollouts to estimate per-child Q values. Returned
 * scores are blended with heuristic ordering in search.c when enabled.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "mcts.h"
#include "board.h"
#include "board_fen.h"
#include "book.h"
#include "movegen.h"
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* Forward declarations for functions defined later in this file */
static float rollout_value(Board *board_ptr, int plies, int parent_color,
                           int baseline_cp, unsigned *rng);
static float eval_reward_for_board(const Board *brd_ptr, int parent_color,
                                   int baseline_cp);

/* Reward scaling constants used to map centipawns to [0,1] */
#define REWARD_SCALE 1200.0F
#define DELTA_SCALE 800.0F
#define HALF 0.5F
/* --- Tiny deterministic PRNG (xorshift32) for rollouts --- */
#define XSFT_A 13
#define XSFT_B 17
#define XSFT_C 5
#define NONZERO_SEED ((unsigned)0x9E3779B9U)
/* Arena params */
#define MCTS_ARENA_SIZE (64 * 1024)
#define MCTS_ARENA_MAX_FALLBACKS 16
/* FNV-1a style mix (not cryptographic) */
#define FNV_OFFSET_BASIS 2166136261U
#define FNV_PRIME 16777619U
#define BYTE_MASK 0xFFU
#define ROOT_TAG 0xA5U
#define NODE_TAG 0x5AU
#define MIX_A 37
#define MIX_B 23
#define MIX_C 19
#define MIX_D 11
#define ROLL_CAPTURE_BASE 1000
#define ROLL_VICTIM_MULT 10
#define ROLL_PROMO_BASE 600
#define INT_MIN_PLUS_ONE (-2147483647)
#define MAX_TIE_INDICES 128
#define UCT_EXPLORATION 1.0F
#define FALLBACK_SEED 0xBEEF1234U
#define PRIOR_WEIGHT 0.7F
#define NEG_INF_APPROX (-1.0e9F)

/* Global config (single search thread, so simple statics are fine) */
static int g_enabled = MCTS_DEFAULT_ENABLED;
static int g_root_budget = MCTS_DEFAULT_ROOT_BUDGET;
static int g_node_budget = MCTS_DEFAULT_NODE_BUDGET;
static int g_playout_depth = MCTS_DEFAULT_PLAYOUT_DEPTH;
static _Thread_local unsigned char mcts_arena_buf[MCTS_ARENA_SIZE];
static _Thread_local size_t mcts_arena_off = 0;
static _Thread_local void *mcts_arena_fallbacks[MCTS_ARENA_MAX_FALLBACKS];
static _Thread_local int mcts_arena_fallback_count = 0;

/**
 * @brief Allocate memory from the MCTS arena.
 * @details This function allocates a block of memory of the specified size
 * from a pre-allocated arena buffer. If the arena does not have enough space,
 * it falls back to using malloc and records the pointer for later cleanup.
 *
 * @param size Size of the memory block to allocate.
 * @return void* Pointer to the allocated memory, or NULL on failure.
 */
void *mcts_arena_alloc(size_t size) {
  if (size == 0) {
    return NULL;
  }
  /* Align to sizeof(void*) */
  size_t align = sizeof(void *);
  size_t off = (mcts_arena_off + (align - 1)) & ~(align - 1);
  if (off + size > MCTS_ARENA_SIZE) {
    /* Not enough space in arena; fall back to malloc and record it so we
     * can free it on reset to avoid leaks. */
    void *ptr = malloc(size);
    if (ptr && mcts_arena_fallback_count < MCTS_ARENA_MAX_FALLBACKS) {
      mcts_arena_fallbacks[mcts_arena_fallback_count++] = ptr;
    }
    return ptr;
  }
  void *ptr = &mcts_arena_buf[off];
  mcts_arena_off = off + size;
  return ptr;
}

/**
 * @brief Reset the MCTS arena.
 * @details This function resets the MCTS arena by freeing any memory
 * allocated from it and resetting the allocation pointer.
 *
 * @param void
 * @return void
 */
void mcts_arena_reset(void) {
  /* Free any malloc fallbacks recorded during allocations */
  for (int i = 0; i < mcts_arena_fallback_count; ++i) {
    if (mcts_arena_fallbacks[i]) {
      free(mcts_arena_fallbacks[i]);
      mcts_arena_fallbacks[i] = NULL;
    }
  }
  mcts_arena_fallback_count = 0;
  mcts_arena_off = 0;
}

/**
 * @brief Set the MCTS enabled state.
 *
 * @param enabled Whether MCTS is enabled (1) or disabled (0).
 */
void mcts_set_enabled(int enabled) { g_enabled = enabled ? 1 : 0; }

/**
 * @brief Set the root budget for MCTS.
 *
 * @param budget The budget value to set.
 */
void mcts_set_root_budget(int budget) {
  if (budget >= 0) {
    g_root_budget = budget;
  }
}

/**
 * @brief Set the node budget for MCTS.
 *
 * @param budget The budget value to set.
 * @return void
 */
void mcts_set_node_budget(int budget) {
  if (budget >= 0) {
    g_node_budget = budget;
  }
}

/**
 * @brief Set the playout depth for MCTS.
 *
 * @param depth The depth value to set.
 * @return void
 */
void mcts_set_playout_depth(int depth) {
  if (depth > 0) {
    g_playout_depth = depth;
  }
}

/**
 * @brief Get the current MCTS enabled state.
 *
 * @param void
 * @return int 1 if enabled, 0 if disabled.
 */
int mcts_is_enabled(void) { return g_enabled; }

/**
 * @brief Reset the MCTS iteration.
 *
 * This function resets the MCTS iteration by clearing any cached
 * information and preparing for a new search.
 */
void mcts_reset_iteration(void) {
  /* For now no persistent per-iteration cache; placeholder for future. */
}

/**
 * @brief Xorshift32 random number generator.
 *
 * @param state_ptr Pointer to the internal state.
 * @return unsigned Random number.
 */
static inline unsigned xorshift32(unsigned *state_ptr) {
  unsigned state_val = *state_ptr;
  state_val ^= state_val << XSFT_A;
  state_val ^= state_val >> XSFT_B;
  state_val ^= state_val << XSFT_C;
  *state_ptr = state_val ? state_val : NONZERO_SEED; /* avoid zero state */
  return *state_ptr;
}

/**
 * @brief Generate a deterministic seed for a given board position and its child
 * moves.
 * @details This function computes a hash-based seed value based on the
 * board position and the list of child moves. It uses a combination of FNV
 * hashing and bit manipulation to create a unique seed.
 *
 * @param board_ptr Pointer to the current board state.
 * @param children Pointer to the list of child moves.
 * @param is_root Indicates if the current node is the root.
 * @return unsigned The generated seed value.
 */
static unsigned make_seed(const Board *board_ptr, const MoveList *children,
                          int is_root) {

  unsigned hash_val = FNV_OFFSET_BASIS;
  for (int row = 0; row < BOARD_SIZE; ++row) {
    for (int col = 0; col < BOARD_SIZE; ++col) {
      hash_val ^= ((unsigned)board_ptr->squares[row][col]) & BYTE_MASK;
      hash_val *= FNV_PRIME;
    }
  }
  hash_val ^= (unsigned)board_ptr->current_player;
  hash_val *= FNV_PRIME;
  hash_val ^= (unsigned)board_ptr->castling_rights;
  hash_val *= FNV_PRIME;
  hash_val ^= ((unsigned)board_ptr->en_passant_sq) & BYTE_MASK;
  hash_val *= FNV_PRIME;
  hash_val ^= (is_root ? ROOT_TAG : NODE_TAG);
  hash_val *= FNV_PRIME;

  if (children) {
    for (size_t i = 0; i < children->count; ++i) {
      const Move *mv_ptr = &children->moves[i];

      hash_val ^=
          (unsigned)((mv_ptr->from_row * MIX_A) + (mv_ptr->from_col * MIX_B) +
                     (mv_ptr->to_row * MIX_C) + (mv_ptr->to_col * MIX_D) +
                     mv_ptr->promotion);
      hash_val *= FNV_PRIME;
    }
  }

  return hash_val ? hash_val : FALLBACK_SEED;
}

/**
 * @brief Free a fallback memory allocation.
 * @details This function frees a memory block that was allocated
 * using malloc as a fallback when the MCTS arena was full. It also
 * removes the pointer from the list of fallback allocations.
 *
 * @param ptr Pointer to the memory block to free.
 * @return void
 */
static void mcts_free_fallback(void *ptr) {
  if (!ptr) {
    return;
  }
  for (int i = 0; i < mcts_arena_fallback_count; ++i) {
    if (mcts_arena_fallbacks[i] == ptr) {
      free(ptr);
      /* shift remaining entries down */
      for (int j = i; j + 1 < mcts_arena_fallback_count; ++j) {
        mcts_arena_fallbacks[j] = mcts_arena_fallbacks[j + 1];
      }
      mcts_arena_fallbacks[--mcts_arena_fallback_count] = NULL;
      return;
    }
  }
}

/**
 * @brief Maybe free a fallback memory allocation.
 *
 * @param ptr Pointer to the memory block to free.
 * @return void
 */
static void mcts_maybe_free_fallback(void *ptr) {
  if (ptr == NULL) {
    return;
  }
  mcts_free_fallback(ptr);
}

/**
 * @brief   Evaluate a board position and convert to a [0,1] reward.
 * @details This function evaluates the given board position from the
 * perspective of the parent node's color and converts the centipawn evaluation
 * into a reward value in the range [0,1] using a logistic-like scaling
 * function. The scaling is designed to map typical centipawn values to a smooth
 * reward curve, with diminishing returns for extreme values.
 *
 * @param node Pointer to the current board position.
 * @param children Pointer to the list of child moves.
 * @param parent_color The color of the parent node.
 * @param baseline_cp The baseline centipawn value for the position.
 * @param totals Array to accumulate total rewards for each child.
 * @param visits Array to count visits for each child.
 * @param rng Pointer to the random number generator state.
 * @param plies The number of plies to simulate.
 * @param book_weights Array of book move weights.
 *                     If non-NULL, must have length equal to children->count.
 *                     Used to seed initial visits/totals with pseudo-counts.
 *                     If NULL, no book bias is applied.
 * @return void
 */
static void mcts_seed_initial_rollouts(const Board *node,
                                       const MoveList *children,
                                       int parent_color, int baseline_cp,
                                       float *totals, int *visits,
                                       unsigned *rng, int plies,
                                       const int *book_weights) {
  Board tmp;
  for (size_t i = 0; i < children->count; ++i) {
    board_copy(&tmp, node);
    Move mv_local = children->moves[i];
    board_make_move(&tmp, &mv_local);
    float prior = eval_reward_for_board(&tmp, parent_color, baseline_cp);
    float rollout_reward =
        rollout_value(&tmp, plies, parent_color, baseline_cp, rng);
    const float w_prior = PRIOR_WEIGHT;
    const float w_roll = 1.0F - w_prior;
    float mixed = (w_roll * rollout_reward) + (w_prior * prior);
    /* If book_weights provided (non-NULL), seed visits/totals using
     * pseudo-counts proportional to book weight. book_weights[i] may be 0
     * for moves not in book. */
    if (book_weights) {
      int book_w = book_weights[i];
      if (book_w <= 0) {
        visits[i] = 1;
        totals[i] = mixed;
      } else {
        /* Convert integer weight to small pseudo-count. Scale chosen small
         * to avoid overwhelming rollouts but give book a noticeable bias. */
        const int BOOK_PSEUDO_SCALE = 8;
        /* Use a safe conversion with explicit precedence */
        /* Use 64-bit intermediate to prevent overflow */
        int pseudo =
            1 + (int)(((long long)book_w * BOOK_PSEUDO_SCALE) / (1 + book_w));
        visits[i] = pseudo;
        totals[i] = mixed * (float)visits[i];
      }
    } else {
      totals[i] = mixed;
      visits[i] = 1;
    }
  }
}

/**
 * @brief Write mean rewards to the output scores array.
 *
 * @param out_scores Pointer to the output scores array.
 * @param totals Pointer to the total rewards array.
 * @param visits Pointer to the visit counts array.
 * @param child_count Number of child moves.
 * @return void
 */
static void mcts_write_mean_rewards(float *out_scores, const float *totals,
                                    const int *visits, size_t child_count) {
  for (size_t i = 0; i < child_count; ++i) {
    float mean = totals[i] / (float)visits[i];
    if (mean < 0.0F) {
      mean = 0.0F;
    }
    if (mean > 1.0F) {
      mean = 1.0F;
    }
    out_scores[i] = mean;
  }
}

/**
 * @brief Allocate and initialize transient stats arrays (visits, totals) for
 * MCTS.
 * @details This function allocates and initializes the visits and totals
 * arrays used in MCTS simulations. The arrays are allocated from the MCTS
 * arena and initialized to zero.
 *
 * @param child_count Number of child moves.
 * @param out_visits Pointer to the output visits array.
 * @param out_totals Pointer to the output totals array.
 * @return int 1 on success, 0 on failure.
 */
static int mcts_alloc_init_stats(size_t child_count, int **out_visits,
                                 float **out_totals) {
  if (child_count == 0 || !out_visits || !out_totals) {
    return 0;
  }
  int *vis = mcts_arena_alloc(sizeof(int) * child_count);
  float *tot = mcts_arena_alloc(sizeof(float) * child_count);
  if (!vis || !tot) {
    if (vis) {
      free(vis);
    }
    if (tot) {
      free(tot);
    }
    return 0;
  }
  memset(vis, 0, sizeof(int) * child_count);
  memset(tot, 0, sizeof(float) * child_count);
  *out_visits = vis;
  *out_totals = tot;
  return 1;
}

/**
 * @brief Select the best child index by UCT given totals/visits and total
 * visits.
 * @details This function computes the UCT value for each child based on
 * the provided total rewards and visit counts. It selects the child with the
 * highest UCT value.
 *
 * @param totals Array of total rewards for each child.
 * @param visits Array of visit counts for each child.
 * @param child_count Number of children.
 * @param total_visits Total visit count across all children.
 * @param exploration Exploration parameter for UCT.
 * @return size_t Index of the best child.
 */
static size_t mcts_select_best_uct(const float *totals, const int *visits,
                                   size_t child_count, int total_visits,
                                   float exploration) {
  size_t best_i = 0;
  float best_uct = NEG_INF_APPROX;
  float lnN = logf((float)total_visits);
  for (size_t i = 0; i < child_count; ++i) {
    float mean_reward = totals[i] / (float)visits[i];
    float u_term = exploration * sqrtf(lnN / (float)visits[i]);
    float uct = mean_reward + u_term;
    if (uct > best_uct) {
      best_uct = uct;
      best_i = i;
    }
  }
  return best_i;
}

/**
 * @brief Score child moves using MCTS with UCT and shallow rollouts.
 * @details This function performs MCTS simulations to score the provided
 * child moves from the given board position. It uses UCT to select moves
 * and performs shallow rollouts to estimate the value of each move. The
 * resulting scores are written to the out_scores array.
 *
 * @param node Pointer to the current board state.
 * @param children Pointer to the list of child moves.
 * @param visits Array of visit counts for each child.
 * @param totals Array of total rewards for each child.
 * @param total_visits  Pointer to the total visit count across all children.
 * @param remaining Number of remaining budget iterations.
 * @param rng Pointer to the random number generator state.
 * @param plies Number of plies to simulate.
 * @param parent_color Color of the parent node.
 * @param baseline_cp Baseline centipawn value for the position.
 * @param exploration Exploration parameter for UCT.
 * @return void
 */
static void mcts_run_budget_loop(const Board *node, const MoveList *children,
                                 int *visits, float *totals, int *total_visits,
                                 int remaining, unsigned *rng, int plies,
                                 int parent_color, int baseline_cp,
                                 float exploration) {
  Board tmp;
  while (remaining-- > 0) {
    size_t child_count = children->count;
    /* Select child with highest UCT */
    size_t best_i =
        mcts_select_best_uct((const float *)totals, (const int *)visits,
                             child_count, *total_visits, exploration);
    /* Simulate selected child */
    board_copy(&tmp, node);
    Move best_move_local = children->moves[best_i];
    board_make_move(&tmp, &best_move_local);
    float reward_val =
        rollout_value(&tmp, plies, parent_color, baseline_cp, rng);
    totals[best_i] += reward_val;
    visits[best_i] += 1;
    *total_visits += 1;
  }
}

/**
 * @brief Get the material value of a piece type.
 *
 * @param type The piece type.
 * @return int The material value of the piece.
 */
static inline int piece_type_value_local(int type) {
  switch (type) {
  case PAWN:
    return PAWN_VALUE;
  case KNIGHT:
    return KNIGHT_VALUE;
  case BISHOP:
    return BISHOP_VALUE;
  case ROOK:
    return ROOK_VALUE;
  case QUEEN:
    return QUEEN_VALUE;
  case KING:
    return KING_VALUE;
  default:
    return 0;
  }
}

/**
 * @brief Check if a move is a capture.
 *
 * @param mv_ptr Pointer to the move to check.
 * @return int Non-zero if the move is a capture, zero otherwise.
 */
static inline int is_capture_local(const Move *mv_ptr) {
  return mv_ptr->captured_piece != EMPTY;
}

/**
 * @brief Evaluate the quality of a move during rollout.
 * @details This function assigns a score to a move based on whether it
 * is a capture or a promotion. Captures are scored based on the value of
 * the victim piece and the attacker piece, while promotions are scored
 * based on the value of the promoted piece.
 *
 * @param mv_ptr Pointer to the move to evaluate.
 * @return int A score representing the move's quality.
 */
static int rollout_move_score(const Move *mv_ptr) {
  int score = 0;
  if (is_capture_local(mv_ptr)) {
    int victim = piece_type_value_local(get_piece_type(mv_ptr->captured_piece));
    int attacker = piece_type_value_local(get_piece_type(mv_ptr->piece));
    score += ROLL_CAPTURE_BASE + (victim * ROLL_VICTIM_MULT) - attacker;
  }
  if (mv_ptr->promotion) {
    score += ROLL_PROMO_BASE + piece_type_value_local(mv_ptr->promotion);
  }
  return score;
}

/**
 * @brief Select a rollout move from the given move list using a random
 *        selection strategy.
 * @details This function selects a move from the provided move list based
 * on a simple scoring heuristic that prioritizes captures and promotions.
 * In the case of ties, it randomly selects among the best-scoring moves.
 *
 * @param mlist_ptr Pointer to the move list.
 * @param rng Pointer to the random number generator state.
 * @return int Index of the selected move.
 */
static int select_rollout_move(const MoveList *mlist_ptr, unsigned *rng) {
  ptrdiff_t best_idx = -1;

  int best_score = INT_MIN_PLUS_ONE;
  size_t tie_count = 0;

  size_t tie_indices[MAX_TIE_INDICES]; /* shallow rollouts typically small
                                         branching */
  for (size_t i = 0; i < mlist_ptr->count; ++i) {
    int move_score = rollout_move_score(&mlist_ptr->moves[i]);
    if (move_score > best_score) {
      best_score = move_score;
      best_idx = (ptrdiff_t)i;
      tie_count = 1;
      tie_indices[0] = i;
    } else if (move_score == best_score) {
      if (tie_count < (sizeof tie_indices / sizeof tie_indices[0])) {
        tie_indices[tie_count++] = i;
      }
    }
  }
  if (tie_count > 1) {
    unsigned rnd_val = xorshift32(rng);
    size_t pick = (size_t)(rnd_val % tie_count);
    return (int)tie_indices[pick];
  }
  return best_idx != -1 ? (int)best_idx : 0;
}

/**
 * @brief Rollout value from the given board for up to plies.
 * @details This function performs a rollout simulation from the given board
 * position for a specified number of plies. It uses a simple move selection
 * strategy that prioritizes captures and promotions. The final board position
 * is evaluated, and the result is converted into a reward value in the range
 * [0,1] based on the evaluation difference from a baseline.
 *
 * @param board_ptr Pointer to the board state.
 * @param plies Maximum number of plies to simulate.
 * @param parent_color Color of the parent node.
 * @param baseline_cp Baseline centipawn evaluation.
 * @param rng Pointer to the random number generator state.
 * @return float Reward value in [0,1].
 */
static float rollout_value(Board *board_ptr, int plies, int parent_color,
                           int baseline_cp, unsigned *rng) {
  Board work;
  board_copy(&work, board_ptr);
  MoveListAllocator mlist_alloc = {
      .alloc = mcts_arena_alloc, .realloc = NULL, .dealloc = NULL};
  MoveList mlist;
  move_list_init_with_allocator(&mlist, &mlist_alloc);
  for (int depth_iter = 0; depth_iter < plies; ++depth_iter) {
    move_list_reset(&mlist);
    if (!moves(&work, &mlist) || mlist.count == 0) {
      /* nothing to do; break while freeing storage once below */
      break;
    }
    int idx = select_rollout_move(&mlist, rng);
    board_make_move(&work, &mlist.moves[idx]);
  }
  move_list_free(&mlist);
  /* Evaluate and remap to parent perspective */
  int eval = evaluate_board(&work); /* from side-to-move's perspective */
  int reward_cp = (work.current_player == parent_color) ? eval : -eval;
  int delta_cp = reward_cp - baseline_cp;
  /* Smooth scaling with tanh to avoid saturation at extremes */
  float scaled = (float)delta_cp / DELTA_SCALE;
  float smooth = tanhf(scaled);  /* [-1,1] */
  return HALF * (smooth + 1.0F); /* [0,1] */
}

/**
 * @brief Convert a board's static evaluation delta.
 * @details This function evaluates the given board position and computes
 * the reward value based on the difference from a baseline centipawn
 * evaluation. The reward is scaled using a hyperbolic tangent function to
 * map the evaluation difference into the range [0,1].
 *
 * @param brd_ptr Pointer to the board state.
 * @param parent_color Color of the parent node.
 * @param baseline_cp Baseline centipawn evaluation.
 * @return float Reward value in [0,1].
 */
static float eval_reward_for_board(const Board *brd_ptr, int parent_color,
                                   int baseline_cp) {
  int eval = evaluate_board(brd_ptr); /* from side-to-move's perspective */
  int reward_cp = (brd_ptr->current_player == parent_color) ? eval : -eval;
  int delta_cp = reward_cp - baseline_cp;
  float scaled = (float)delta_cp / DELTA_SCALE;
  float smooth = tanhf(scaled);
  return HALF * (smooth + 1.0F);
}

/**
 * @brief Score child moves using MCTS with UCT and shallow rollouts.
 * @details This function performs MCTS simulations to score the provided
 * child moves from the given board position. It uses UCT to select moves
 * and performs shallow rollouts to estimate the value of each move. The
 * resulting scores are written to the out_scores array.
 *
 * @param node Pointer to the current board state.
 * @param children Pointer to the list of child moves.
 * @param is_root Indicates if the current node is the root.
 * @param out_scores Array to store the resulting scores for each child move.
 * @return void
 */
void mcts_score_children(const Board *node, const MoveList *children,
                         int is_root, float *out_scores) {
  if (!children || !out_scores) {
    return;
  }
  size_t child_count = children->count;
  if (child_count == 0) {
    return;
  }
  if (!g_enabled) {
    memset(out_scores, 0, sizeof(float) * (size_t)child_count);
    return;
  }

  /* Determine simulation budget */
  int budget = is_root ? g_root_budget : g_node_budget;
  if (budget <= 0) {
    memset(out_scores, 0, sizeof(float) * (size_t)child_count);
    return;
  }

  const float exploration = UCT_EXPLORATION; /* UCT exploration constant */
  const int plies = g_playout_depth > 0 ? g_playout_depth : 8;
  const int parent_color = node->current_player;
  unsigned rng = make_seed(node, children, is_root);

  /* Stats: allocate and initialize transient arrays from the arena or
   * malloc fallback. */
  int *visits = NULL;
  float *totals = NULL;
  if (!mcts_alloc_init_stats(child_count, &visits, &totals)) {
    /* Allocation failure; return zeros for scores. */
    memset(out_scores, 0, sizeof(float) * (size_t)child_count);
    return;
  }

  /* Baseline evaluation from parent perspective (to remove large constants) */
  int baseline_cp =
      evaluate_board(node); /* node->current_player == parent_color */

  /* One initial rollout per child to seed estimates */
  int *book_weights = NULL;
  if (is_root) {
    book_weights = mcts_arena_alloc(sizeof(int) * child_count);
    if (book_weights) {
      /* Initialize to zero in case book lookup fails */
      for (size_t i = 0; i < child_count; ++i) {
        book_weights[i] = 0;
      }
      /* Attempt to fill with book weights for this node's FEN; ignore if
       * no entry. If board_to_fen fails, fall back to "startpos" key. */
      char fenbuf[256];
      if (board_to_fen(node, fenbuf, sizeof fenbuf) == 0) {
        (void)book_get_weights_for_children(fenbuf, children, book_weights);
      } else {
        (void)book_get_weights_for_children("startpos", children, book_weights);
      }
      /* Note: caller might want to use board->FEN for non-startpos; the
       * UCI layer already translates positions for immediate book lookups.
       * For MCTS we use startpos-keyed book only to keep logic simple. */
    } else {
      /* Allocation failed; leave as NULL to indicate no book seeding */
      book_weights = NULL;
    }
  }
  mcts_seed_initial_rollouts(node, children, parent_color, baseline_cp, totals,
                             visits, &rng, plies, book_weights);
  int total_visits = (int)child_count;

  /* Remaining budget: run in helper to reduce cognitive complexity */
  int remaining = budget - (int)child_count;
  mcts_run_budget_loop(node, children, visits, totals, &total_visits, remaining,
                       &rng, plies, parent_color, baseline_cp, exploration);

  /* Output mean rewards */
  mcts_write_mean_rewards(out_scores, totals, visits, child_count);

  /* Free any recorded malloc fallbacks for these pointers before reset. */
  mcts_maybe_free_fallback(visits);
  mcts_maybe_free_fallback(totals);
  mcts_maybe_free_fallback(book_weights);

  /* Reset arena so future calls reuse buffers. */
  mcts_arena_reset();
}
