/* @(#)search_ordering.h - Internal helpers for phase-aware move ordering.
 *
 * This header exposes non-API helpers used by search.c and unit tests.
 * These functions are intentionally not part of the public search API,
 * but are compiled into the engine for reuse and validation.
 */
#ifndef SEARCH_ORDERING_H
#define SEARCH_ORDERING_H

#include "board.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Game phase buckets */
enum GamePhase { OPENING_PHASE = 0, MIDDLEGAME_PHASE = 1, ENDGAME_PHASE = 2 };

/* Helpers */
int material_sum_noking(const Board *brd);
enum GamePhase get_game_phase(const Board *brd);
int is_castling_move(const Move *move);
int is_center_control_move(const Move *move);
int is_development_move(const Move *move);

/* Material helpers (signed white minus black, kings excluded) */
int material_balance(const Board *brd);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* SEARCH_ORDERING_H */
