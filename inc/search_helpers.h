/* @(#)search_helpers.h - Helper APIs for move-list/string utilities
 *
 * These functions are implementation helpers; expose them so they can be
 * tested independently. Keep signatures minimal and stable.
 *
 * Copyright (C) 2025 John Yancey
 */
#ifndef SEARCH_HELPERS_H
#define SEARCH_HELPERS_H

#include "search.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Check whether a UCI-style space-separated `searchmoves` string
 * allows the supplied `move`.
 *
 * @param searchmoves space-separated UCI moves or NULL
 * @param move pointer to Move to test
 * @return 1 if allowed, 0 otherwise
 */
int searchmoves_allows(const char *searchmoves, const Move *move);

/**
 * @brief Collect root moves into `out_ml` and filter by `searchmoves`.
 *
 * @param board pointer to Board to generate moves for
 * @param searchmoves NULL or space-separated UCI moves to filter by
 * @param out_ml pointer to initialized MoveList to populate
 * @return 1 on success, 0 on allocation failure
 */
int collect_and_filter_root_moves(const Board *board, const char *searchmoves,
                                  MoveList *out_ml);

/**
 * @brief Build a space-separated PV string from a SearchResult into pvbuf.
 *
 * @param res pointer to SearchResult containing PV
 * @param pvbuf output buffer to receive the PV string
 * @param pvbufsz size of pvbuf in bytes
 */
void build_pv_string(const SearchResult *res, char *pvbuf, size_t pvbufsz);

/**
 * @brief Choose a fallback move (first legal move) from `search_board`.
 *
 * @param search_board pointer to Board to inspect for legal moves
 * @return Move representing the fallback or an invalid Move if none
 */
Move fallback_select_move(Board *search_board);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* SEARCH_HELPERS_H */
