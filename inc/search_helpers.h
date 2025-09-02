/* Helper APIs extracted from search.c for move-list/string utilities.
 * These functions are implementation helpers; expose them so they can be
 * tested independently. Keep signatures minimal and stable.
 */
#ifndef SEARCH_HELPERS_H
#define SEARCH_HELPERS_H

#include "search.h"

int searchmoves_allows(const char *searchmoves, const Move *move);
int collect_and_filter_root_moves(const Board *board, const char *searchmoves,
                                  MoveList *out_ml);
void build_pv_string(const SearchResult *res, char *pvbuf, size_t pvbufsz);
Move fallback_select_move(Board *search_board);

#endif /* SEARCH_HELPERS_H */
