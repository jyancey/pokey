/* @(#)search_ordering.c - Helpers for phase-aware move ordering */
#include "search_ordering.h"
#include "board.h"

/* Material thresholds exclude kings (whose value would dominate) */
#define OPENING_MATERIAL_THRESHOLD 6200
#define ENDGAME_MATERIAL_THRESHOLD 1300

/* Center definitions (0-indexed board coords) */
#define STRICT_CENTER_ROW_MIN 3
#define STRICT_CENTER_ROW_MAX 4
#define CENTER_COL_MIN 2
#define CENTER_COL_MAX 5
#define EXT_CENTER_ROW_MIN 2
#define EXT_CENTER_ROW_MAX 5
#define EXT_CENTER_COL_A 3
#define EXT_CENTER_COL_B 4

/* Piece type values (mirror search.c helper) */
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

int material_sum_noking(const Board *brd) {
  int total = 0;
  for (int row_idx = 0; row_idx < BOARD_SIZE; ++row_idx) {
    for (int col_idx = 0; col_idx < BOARD_SIZE; ++col_idx) {
      int piece_val = brd->squares[row_idx][col_idx];
      if (piece_val == EMPTY) {
        continue;
      }
      int type_val = get_piece_type(piece_val);
      if (type_val == KING) {
        continue; /* exclude kings */
      }
      total += piece_type_value_local(type_val);
    }
  }
  return total;
}

enum GamePhase get_game_phase(const Board *brd) {
  int mat = material_sum_noking(brd);
  if (mat >= OPENING_MATERIAL_THRESHOLD) {
    return OPENING_PHASE;
  }
  if (mat <= ENDGAME_MATERIAL_THRESHOLD) {
    return ENDGAME_PHASE;
  }
  return MIDDLEGAME_PHASE;
}

int is_castling_move(const Move *move) {
  if (get_piece_type(move->piece) != KING) {
    return 0;
  }
  int col_diff = move->to_col - move->from_col;
  return (col_diff > 1) || (col_diff < -1);
}

int is_center_control_move(const Move *move) {
  int row_idx = move->to_row;
  int col_idx = move->to_col;
  int in_strict_center =
      (row_idx >= STRICT_CENTER_ROW_MIN && row_idx <= STRICT_CENTER_ROW_MAX) &&
      (col_idx >= CENTER_COL_MIN && col_idx <= CENTER_COL_MAX);
  int in_extended_center =
      (row_idx >= EXT_CENTER_ROW_MIN && row_idx <= EXT_CENTER_ROW_MAX) &&
      (col_idx == EXT_CENTER_COL_A || col_idx == EXT_CENTER_COL_B);
  return in_strict_center || in_extended_center;
}

int is_development_move(const Move *move) {
  int piece_t = get_piece_type(move->piece);
  int is_white = is_white_piece(move->piece) ? 1 : 0;
  int starting_rank =
      is_white ? (BOARD_SIZE - 1) : 0; /* 7 for white, 0 for black */
  if (move->from_row != starting_rank) {
    return 0; /* already developed */
  }
  switch (piece_t) {
  case KNIGHT:
  case BISHOP:
    return 1;
  case QUEEN:
    return 0; /* discourage early queen moves */
  default:
    return 0;
  }
}

/*
 * material_balance - compute material balance (white - black) excluding kings
 * returns centipawn-style sum using piece base values defined in board.h
 */
int material_balance(const Board *brd) {
  int total = 0;
  for (int row_idx = 0; row_idx < BOARD_SIZE; ++row_idx) {
    for (int col_idx = 0; col_idx < BOARD_SIZE; ++col_idx) {
      int piece = brd->squares[row_idx][col_idx];
      if (piece == EMPTY) {
        continue;
      }
      int type = get_piece_type(piece);
      if (type == KING) {
        continue; /* exclude kings */
      }
      int val = piece_type_value_local(type);
      total += is_white_piece(piece) ? val : -val;
    }
  }
  return total;
}
