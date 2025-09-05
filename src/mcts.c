/* @(#)mcts.c - Lightweight MCTS-based move ordering (UCT + shallow rollouts)
 *
 * Minimal, inexpensive MCTS scoring for move ordering only. Provides a
 * tiny UCT loop per node that runs a small number of shallow rollouts
 * to estimate per-child Q values. Returned scores are blended with
 * heuristic ordering in search.c when enabled.
 */
#include "mcts.h"
#include "board.h"
#include "movegen.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Reward scaling constants used to map centipawns to [0,1] */
#define REWARD_SCALE 1200.0F
#define DELTA_SCALE 800.0F
#define HALF 0.5F

/* Global config (single search thread, so simple statics are fine) */
static int g_enabled = MCTS_DEFAULT_ENABLED;
static int g_root_budget = MCTS_DEFAULT_ROOT_BUDGET;
static int g_node_budget = MCTS_DEFAULT_NODE_BUDGET;
static int g_playout_depth = MCTS_DEFAULT_PLAYOUT_DEPTH;

void mcts_set_enabled(int enabled) { g_enabled = enabled ? 1 : 0; }
void mcts_set_root_budget(int budget) {
  if (budget >= 0) {
    g_root_budget = budget;
  }
}
void mcts_set_node_budget(int budget) {
  if (budget >= 0) {
    g_node_budget = budget;
  }
}
void mcts_set_playout_depth(int depth) {
  if (depth > 0) {
    g_playout_depth = depth;
  }
}
int mcts_is_enabled(void) { return g_enabled; }

void mcts_reset_iteration(void) {
  /* For now no persistent per-iteration cache; placeholder for future. */
}

/* --- Tiny deterministic PRNG (xorshift32) for rollouts --- */
#define XSFT_A 13
#define XSFT_B 17
#define XSFT_C 5
#define NONZERO_SEED ((unsigned)0x9E3779B9U)
static inline unsigned xorshift32(unsigned *state_ptr) {
  unsigned state_val = *state_ptr;
  state_val ^= state_val << XSFT_A;
  state_val ^= state_val >> XSFT_B;
  state_val ^= state_val << XSFT_C;
  *state_ptr = state_val ? state_val : NONZERO_SEED; /* avoid zero state */
  return *state_ptr;
}

/* Build a deterministic seed from a board snapshot and child list. */
static unsigned make_seed(const Board *board_ptr, const MoveList *children,
                          int is_root) {
/* FNV-1a style mix (not cryptographic) */
#define FNV_OFFSET_BASIS 2166136261U
#define FNV_PRIME 16777619U
#define BYTE_MASK 0xFFU
#define ROOT_TAG 0xA5U
#define NODE_TAG 0x5AU
  unsigned hash_val = FNV_OFFSET_BASIS;
  for (int row = 0; row < BOARD_SIZE; ++row) {
    for (int col = 0; col < BOARD_SIZE; ++col) {
      hash_val ^= (unsigned)(board_ptr->squares[row][col] & BYTE_MASK);
      hash_val *= FNV_PRIME;
    }
  }
  hash_val ^= (unsigned)board_ptr->current_player;
  hash_val *= FNV_PRIME;
  hash_val ^= (unsigned)board_ptr->castling_rights;
  hash_val *= FNV_PRIME;
  hash_val ^= (unsigned)(board_ptr->en_passant_sq & BYTE_MASK);
  hash_val *= FNV_PRIME;
  hash_val ^= (is_root ? ROOT_TAG : NODE_TAG);
  hash_val *= FNV_PRIME;
  if (children) {
    for (int i = 0; i < children->count; ++i) {
      const Move *mv_ptr = &children->moves[i];
#define MIX_A 37
#define MIX_B 23
#define MIX_C 19
#define MIX_D 11
      hash_val ^=
          (unsigned)((mv_ptr->from_row * MIX_A) + (mv_ptr->from_col * MIX_B) +
                     (mv_ptr->to_row * MIX_C) + (mv_ptr->to_col * MIX_D) +
                     mv_ptr->promotion);
      hash_val *= FNV_PRIME;
    }
  }
#define FALLBACK_SEED 0xBEEF1234U
  return hash_val ? hash_val : FALLBACK_SEED;
}

/* Quick-and-dirty move score for rollout policy (captures/promotions first) */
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

static inline int is_capture_local(const Move *mv_ptr) {
  return mv_ptr->captured_piece != EMPTY;
}

static int rollout_move_score(const Move *mv_ptr) {
#define ROLL_CAPTURE_BASE 1000
#define ROLL_VICTIM_MULT 10
#define ROLL_PROMO_BASE 600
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

/* Select one move index with greedy-by-score and random tie-break */
static int select_rollout_move(const MoveList *mlist_ptr, unsigned *rng) {
  int best_idx = -1;
#define INT_MIN_PLUS_ONE (-2147483647)
  int best_score = INT_MIN_PLUS_ONE;
  int tie_count = 0;
#define MAX_TIE_INDICES 128
  int tie_indices[MAX_TIE_INDICES]; /* shallow rollouts typically small
                                       branching */
  for (int i = 0; i < mlist_ptr->count; ++i) {
    int move_score = rollout_move_score(&mlist_ptr->moves[i]);
    if (move_score > best_score) {
      best_score = move_score;
      best_idx = i;
      tie_count = 1;
      tie_indices[0] = i;
    } else if (move_score == best_score) {
      if (tie_count < (int)(sizeof tie_indices / sizeof tie_indices[0])) {
        tie_indices[tie_count++] = i;
      }
    }
  }
  if (tie_count > 1) {
    unsigned rnd_val = xorshift32(rng);
    int pick = (int)(rnd_val % (unsigned)tie_count);
    return tie_indices[pick];
  }
  return best_idx >= 0 ? best_idx : 0;
}

/* Rollout from the given board for up to plies, return reward in [0,1]
 * from the perspective of parent_color (the side to move at the root node). */
static float rollout_value(Board *board_ptr, int plies, int parent_color,
                           int baseline_cp, unsigned *rng) {
  Board work;
  board_copy(&work, board_ptr);
  MoveList mlist;
  for (int depth_iter = 0; depth_iter < plies; ++depth_iter) {
    move_list_init(&mlist);
    if (!moves(&work, &mlist) || mlist.count == 0) {
      move_list_free(&mlist);
      break;
    }
    int idx = select_rollout_move(&mlist, rng);
    board_make_move(&work, &mlist.moves[idx]);
    move_list_free(&mlist);
  }
  /* Evaluate and remap to parent perspective */
  int eval = evaluate_board(&work); /* from side-to-move's perspective */
  int reward_cp = (work.current_player == parent_color) ? eval : -eval;
  int delta_cp = reward_cp - baseline_cp;
  /* Smooth scaling with tanh to avoid saturation at extremes */
  float scaled = (float)delta_cp / DELTA_SCALE;
  float smooth = tanhf(scaled);  /* [-1,1] */
  return HALF * (smooth + 1.0F); /* [0,1] */
}

/* Convert a board's static evaluation delta vs baseline into a reward in [0,1].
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

void mcts_score_children(const Board *node, const MoveList *children,
                         int is_root, float *out_scores) {
  if (!children || !out_scores) {
    return;
  }
  int child_count = children->count;
  if (child_count <= 0) {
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
#define UCT_EXPLORATION 1.0F
  const float exploration = UCT_EXPLORATION; /* UCT exploration constant */
  const int plies = g_playout_depth > 0 ? g_playout_depth : 8;
  const int parent_color = node->current_player;
  unsigned rng = make_seed(node, children, is_root);

  /* Stats */
  int *visits = (int *)calloc((size_t)child_count, sizeof(int));
  float *totals = (float *)calloc((size_t)child_count, sizeof(float));
  if (!visits || !totals) {
    if (visits) {
      free(visits);
    }
    if (totals) {
      free(totals);
    }
    memset(out_scores, 0, sizeof(float) * (size_t)child_count);
    return;
  }

  /* Baseline evaluation from parent perspective (to remove large constants) */
  int baseline_cp =
      evaluate_board(node); /* node->current_player == parent_color */

  /* One initial rollout per child to seed estimates */
  Board tmp;
  for (int i = 0; i < child_count; ++i) {
    board_copy(&tmp, node);
    Move mv_local = children->moves[i];
    board_make_move(&tmp, &mv_local);
/* Mix a small immediate static prior with rollout reward to break ties.
 * This biases obvious captures/promotions even with tiny budgets. */
#define PRIOR_WEIGHT 0.7F
    float prior = eval_reward_for_board(&tmp, parent_color, baseline_cp);
    float rollout_reward =
        rollout_value(&tmp, plies, parent_color, baseline_cp, &rng);
    const float w_prior = PRIOR_WEIGHT;
    const float w_roll = 1.0F - w_prior;
    float mixed = (w_roll * rollout_reward) + (w_prior * prior);
    totals[i] = mixed;
    visits[i] = 1;
  }
  int total_visits = child_count;

  /* Remaining budget */
  int remaining = budget - child_count;
  while (remaining-- > 0) {
    /* Select child with highest UCT */
    int best_i = 0;
#define NEG_INF_APPROX (-1.0e9F)
    float best_uct = NEG_INF_APPROX;
    float lnN = logf((float)total_visits);
    for (int i = 0; i < child_count; ++i) {
      float mean_reward = totals[i] / (float)visits[i];
      float u_term = exploration * sqrtf(lnN / (float)visits[i]);
      float uct = mean_reward + u_term;
      if (uct > best_uct) {
        best_uct = uct;
        best_i = i;
      }
    }
    /* Simulate selected child */
    board_copy(&tmp, node);
    Move best_move_local = children->moves[best_i];
    board_make_move(&tmp, &best_move_local);
    float reward_val =
        rollout_value(&tmp, plies, parent_color, baseline_cp, &rng);
    totals[best_i] += reward_val;
    visits[best_i] += 1;
    total_visits += 1;
  }

  /* Output mean rewards */
  for (int i = 0; i < child_count; ++i) {
    float mean = totals[i] / (float)visits[i];
    /* Clamp to [0,1] to keep well-behaved as a prior */
    if (mean < 0.0F) {
      mean = 0.0F;
    }
    if (mean > 1.0F) {
      mean = 1.0F;
    }
    out_scores[i] = mean;
  }

  free(visits);
  free(totals);
}
