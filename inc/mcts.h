/* @(#)mcts.h - Lightweight MCTS-based move ordering (scaffolding)
 *
 * Provides a tiny Monte Carlo Tree Search scoring hook used only for
 * move ordering in the main search. It runs a small number of per-node
 * simulations to estimate per-child Q values and feeds that back as an
 * ordering prior. Intended to be inexpensive and optional.
 */
#ifndef POKEY_MCTS_H
#define POKEY_MCTS_H

#include "board.h"
#include "movegen.h"

/* Defaults (used for UCI advertisement as well) */
#define MCTS_DEFAULT_ENABLED 0
#define MCTS_DEFAULT_ROOT_BUDGET 1000
#define MCTS_DEFAULT_NODE_BUDGET 16
#define MCTS_DEFAULT_PLAYOUT_DEPTH 12

typedef struct {
  int enabled;       /* 0/1 */
  int root_budget;   /* simulations at root */
  int node_budget;   /* simulations at internal nodes */
  int playout_depth; /* max plies in a rollout */
} MctsOrderingCfg;

/* Configuration setters (thread-safe enough for single search thread) */
void mcts_set_enabled(int enabled);
void mcts_set_root_budget(int budget);
void mcts_set_node_budget(int budget);
void mcts_set_playout_depth(int depth);

/* Query */
int mcts_is_enabled(void);

/* Lifecycle */
void mcts_reset_iteration(
    void); /* call at start of each iterative deepening depth */

/* Score children at a node for ordering; out_scores length must equal
 * children->count. */
void mcts_score_children(const Board *node, const MoveList *children,
                         int is_root, float *out_scores);

/* Lightweight per-thread scratch arena for short-lived MCTS allocations.
 * Callers may use mcts_arena_alloc() during a single node scoring call and
 * then call mcts_arena_reset() to reuse memory for the next node. The arena
 * is thread-local and lock-free. */
void *mcts_arena_alloc(size_t size);
void mcts_arena_reset(void);

#endif /* POKEY_MCTS_H */
