/* Simple generators for the vendored Theft harness.
 * Uses the engine's move generation to pick and apply random legal moves.
 */
#include "theft_gen.h"
#include "theft.h"
#include "theft_adapter.h"
#include <stdint.h>
#include <stdlib.h>

int theft_gen_random_move(Board *board_ptr, Move *out_move) {
  MoveList ml;
  move_list_init(&ml);
  Board tmp;
  board_copy(&tmp, board_ptr);
  if (!moves(&tmp, &ml) || ml.count == 0) {
    move_list_free(&ml);
    return 0;
  }
  /* Use theft's RNG via adapter so tests can be seeded for reproducible runs.
   */
  unsigned int sel = pokey_theft_rand_uniform((unsigned int)ml.count);
  size_t idx = (size_t)sel;
  *out_move = ml.moves[idx];
  move_list_free(&ml);
  return 1;
}

int theft_gen_random_position(Board *out, int plies) {
  /* Start from initial position and apply up to `plies` random legal moves. */
  board_from_fen(out,
                 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  for (int i = 0; i < plies; ++i) {
    Move m;
    if (!theft_gen_random_move(out, &m)) {
      return 0; /* no moves available */
    }
    board_make_move(out, &m);
  }
  return 1;
}
