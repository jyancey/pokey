/* Generators for minimal Theft harness: random legal moves and positions. */
#ifndef THEFT_GEN_H
#define THEFT_GEN_H

#include "theft.h"
#include "board.h"
#include "movegen.h"

/* Fill `out_move` with a random legal move for board `b`. Returns 1 on
 * success (move produced), 0 if no moves available. */
int theft_gen_random_move(Board *b, Move *out_move);

/* Produce a random position by applying up to `plies` random legal moves
 * starting from the standard starting position. Returns 1 on success. */
int theft_gen_random_position(Board *out, int plies);

#endif /* THEFT_GEN_H */
