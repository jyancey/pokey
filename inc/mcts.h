/* @(#)mcts.h - Lightweight MCTS-based move ordering (scaffolding).
 *
 * This file defines a minimal Monte Carlo Tree Search (MCTS) based move
 * ordering mechanism for the Pokey chess engine. The MCTS implementation is
 * designed to be lightweight and configurable, allowing for experimentation
 * with MCTS techniques to improve move ordering during the search process.
 *
 * For more information on MCTS in chess engines, see:
 * https://www.chessprogramming.org/Monte_Carlo_Tree_Search
 *
 * Copyright (C) 2025 John Yancey
 */

#ifndef POKEY_MCTS_H
#define POKEY_MCTS_H

#include "board.h"
#include "move_list.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Default MCTS parameters (internal; not exposed via UCI) */
#define MCTS_DEFAULT_ROOT_BUDGET 64
#define MCTS_DEFAULT_NODE_BUDGET 16
#define MCTS_DEFAULT_PLAYOUT_DEPTH 8

/**
 * @brief Runtime configuration for MCTS-based ordering.
 * @details This structure holds configuration parameters for the MCTS
 * move ordering mechanism, including whether MCTS is enabled, the number of
 * simulations to run at the root and internal nodes, and the maximum depth
 * for playouts.
 *
 * @param enabled Whether MCTS is enabled (1) or disabled (0).
 * @param root_budget Number of simulations to run at the root node.
 * @param node_budget Number of simulations to run at internal nodes.
 * @param playout_depth Maximum depth (in plies) for each playout simulation.
 */
typedef struct {
  int enabled;
  int root_budget;
  int node_budget;
  int playout_depth;
} MctsOrderingCfg;

void mcts_reset_iteration(void);
void mcts_score_children(const Board *node, const MoveList *children,
                         int is_root, float *out_scores);
void *mcts_arena_alloc(size_t size);
void mcts_arena_reset(void);

/* Test helpers: allow runtime adjustment of budgets for regression tests */
int mcts_get_root_budget(void);
void mcts_set_root_budget(int budget);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* POKEY_MCTS_H */
