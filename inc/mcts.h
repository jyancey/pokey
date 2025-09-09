/**
 * @file mcts.h
 * @brief Lightweight MCTS-based move ordering (scaffolding).
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef POKEY_MCTS_H
#define POKEY_MCTS_H

#include "board.h"
#include "move_list.h"
#include <stddef.h>

/* Defaults (used for UCI advertisement as well) */
#define MCTS_DEFAULT_ENABLED 0
#define MCTS_DEFAULT_ROOT_BUDGET 1000
#define MCTS_DEFAULT_NODE_BUDGET 16
#define MCTS_DEFAULT_PLAYOUT_DEPTH 12

/**
 * @brief Runtime configuration for MCTS-based ordering.
 */
typedef struct {
  int enabled;       /**< 0/1 */
  int root_budget;   /**< simulations at root */
  int node_budget;   /**< simulations at internal nodes */
  int playout_depth; /**< max plies in a rollout */
} MctsOrderingCfg;

/* Configuration setters */
void mcts_set_enabled(int enabled);
void mcts_set_root_budget(int budget);
void mcts_set_node_budget(int budget);
void mcts_set_playout_depth(int depth);

/* Query */
int mcts_is_enabled(void);

/* Lifecycle */
void mcts_reset_iteration(void);

/**
 * @brief Score children at a node for ordering; out_scores length must equal
 * children->count.
 */
void mcts_score_children(const Board *node, const MoveList *children,
                         int is_root, float *out_scores);

/* Arena helpers */
void *mcts_arena_alloc(size_t size);
void mcts_arena_reset(void);

#endif /* POKEY_MCTS_H */
