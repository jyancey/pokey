/* Generators for minimal Theft harness: random legal moves and positions.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef THEFT_GEN_H
#define THEFT_GEN_H

#include "board.h"
#include "movegen.h"
#include "theft.h"

/* Fill `out_move` with a random legal move for board `b` using the
 * Theft RNG context `t`. Returns 1 on success (move produced), 0 if
 * no moves available. */
int theft_gen_random_move(struct theft *t, Board *b, Move *out_move);

/* Produce a random position by applying up to `plies` random legal moves
 * starting from the standard starting position. Uses Theft RNG `t`.
 * Returns 1 on success. */
int theft_gen_random_position(struct theft *t, Board *out, int plies);

#endif /* THEFT_GEN_H */
