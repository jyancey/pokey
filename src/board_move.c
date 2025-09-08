/**
 * @file board_move.c
 * @brief Move application and undo helpers (board-local).
 *
 * These helpers are used by the public wrappers in `board.c` to keep
 * instance-local semantics suitable for multithreaded testing and
 * temporary board copies.
 *
 * Copyright (C) 2025 John Yancey
 */
#include "board_move.h"
#include "log.h"
#include <assert.h>
#include <stdlib.h>

/* Use castling target column macros from public header for clarity */

/**
 * @brief Handle castling move on a Board instance.
 *
 * This function updates the board state for a castling move, including
 * moving the king and rook to their new positions.
 *
 * @param board_ptr Pointer to the Board instance to modify.
 * @param move_ptr Pointer to the Move instance describing the castling move.
 */
static void handle_castling_move_on(Board *board_ptr, Move *move_ptr) {
  if (!board_ptr || !move_ptr) {
    return;
  }
  if (move_ptr->to_col > move_ptr->from_col) {
    int rook_row = move_ptr->from_row;
    board_ptr->squares[rook_row][KING_SIDE_ROOK_TO_COL] =
        board_ptr->squares[rook_row][KING_SIDE_ROOK_FROM_COL];
    board_ptr->squares[rook_row][KING_SIDE_ROOK_FROM_COL] = EMPTY;
  } else {
    int rook_row = move_ptr->from_row;
    board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_TO_COL] =
        board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_FROM_COL];
    board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_FROM_COL] = EMPTY;
  }
}

/**
 * @brief Clear castling rights for the king.
 *
 * This function updates the castling rights for the king based on the
 * current player's color.
 *
 * @param board Pointer to the Board instance to modify.
 * @param move Pointer to the Move instance describing the move.
 */
static void clear_king_castling_rights(Board *board, Move *move) {
  if ((move->piece & PIECE_TYPE_MASK) == KING) {
    if (board->current_player == WHITE) {
      board->castling_rights &= ~(CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN);
    } else {
      board->castling_rights &= ~(CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN);
    }
  }
}

/**
 * @brief Clear castling rights for the rook's original position.
 *
 * This function updates the castling rights for the rook based on its
 * original position.
 *
 * @param board Pointer to the Board instance to modify.
 * @param move Pointer to the Move instance describing the move.
 */
static void clear_rook_origin_castling_rights(Board *board, Move *move) {
  if ((move->piece & PIECE_TYPE_MASK) != ROOK) {
    return;
  }
  int from_row_idx = move->from_row;
  int from_col_idx = move->from_col;
  if (board->current_player == WHITE) {
    if (from_row_idx == (BOARD_SIZE - 1) && from_col_idx == 0) {
      board->castling_rights &= ~CASTLE_WHITE_QUEEN;
    }
    if (from_row_idx == (BOARD_SIZE - 1) && from_col_idx == (BOARD_SIZE - 1)) {
      board->castling_rights &= ~CASTLE_WHITE_KING;
    }
  } else {
    if (from_row_idx == 0 && from_col_idx == 0) {
      board->castling_rights &= ~CASTLE_BLACK_QUEEN;
    }
    if (from_row_idx == 0 && from_col_idx == (BOARD_SIZE - 1)) {
      board->castling_rights &= ~CASTLE_BLACK_KING;
    }
  }
}

/**
 * @brief Clear castling rights for the captured rook.
 *
 * This function updates the castling rights for the rook based on its
 * captured position.
 *
 * @param board Pointer to the Board instance to modify.
 * @param move Pointer to the Move instance describing the move.
 */
static void clear_captured_rook_castling_rights(Board *board, Move *move) {
  if (move->captured_piece == EMPTY ||
      ((move->captured_piece & PIECE_TYPE_MASK) != ROOK)) {
    return;
  }
  int cap_row_idx = move->to_row;
  int cap_col_idx = move->to_col;
  if (cap_row_idx == (BOARD_SIZE - 1) && cap_col_idx == 0) {
    board->castling_rights &= ~CASTLE_WHITE_QUEEN;
  }
  if (cap_row_idx == (BOARD_SIZE - 1) && cap_col_idx == (BOARD_SIZE - 1)) {
    board->castling_rights &= ~CASTLE_WHITE_KING;
  }
  if (cap_row_idx == 0 && cap_col_idx == 0) {
    board->castling_rights &= ~CASTLE_BLACK_QUEEN;
  }
  if (cap_row_idx == 0 && cap_col_idx == (BOARD_SIZE - 1)) {
    board->castling_rights &= ~CASTLE_BLACK_KING;
  }
}

/**
 * @brief Handle castling rights update on a Board instance.
 *
 * This function updates the castling rights for the relevant pieces
 * based on the current move.
 *
 * @param board_ptr Pointer to the Board instance to modify.
 * @param move_ptr Pointer to the Move instance describing the move.
 */
static void handle_castling_rights_update_on(Board *board_ptr, Move *move_ptr) {
  if (!board_ptr || !move_ptr) {
    return;
  }

  clear_king_castling_rights(board_ptr, move_ptr);
  clear_rook_origin_castling_rights(board_ptr, move_ptr);
  clear_captured_rook_castling_rights(board_ptr, move_ptr);
}

/**
 * @brief Apply a move directly on a Board instance.
 *
 * This function mutates the supplied @c board_ptr according to the rules
 * encoded in @c move (including castling, en-passant and promotion).
 *
 * @param board_ptr pointer to Board to modify
 * @param move pointer to Move describing the move to apply
 */
void do_make_move_on(Board *board_ptr, Move *move) {
  if (!board_ptr || !move) {
    return;
  }

  move->prev_castling_rights = board_ptr->castling_rights;
  move->prev_en_passant_sq = board_ptr->en_passant_sq;

  int from_row = move->from_row;
  int from_col = move->from_col;
  int to_row = move->to_row;
  int to_col = move->to_col;

  move->captured_piece = board_ptr->squares[to_row][to_col];
  move->is_en_passant = 0;

  if ((move->piece & PIECE_TYPE_MASK) == PAWN && from_col != to_col &&
      move->captured_piece == EMPTY) {
    /* En-passant capture: capture pawn behind the target square */
    move->captured_piece = board_ptr->squares[from_row][to_col];
    board_ptr->squares[from_row][to_col] = EMPTY;
    move->is_en_passant = 1;
  }

  board_ptr->squares[from_row][from_col] = EMPTY;

  int placed_piece = move->piece;
  if ((move->piece & PIECE_TYPE_MASK) == PAWN && move->promotion != 0 &&
      (to_row == 0 || to_row == BOARD_SIZE - 1)) {
    int color = (move->piece & WHITE) ? WHITE : BLACK;
    placed_piece = (move->promotion & PIECE_TYPE_MASK) | color;
  }

  board_ptr->squares[to_row][to_col] = placed_piece;

  if ((move->piece & PIECE_TYPE_MASK) == KING && abs(to_col - from_col) == 2) {
    handle_castling_move_on(board_ptr, move);
  }

  handle_castling_rights_update_on(board_ptr, move);

  board_ptr->en_passant_sq = EP_NONE;
  if ((move->piece & PIECE_TYPE_MASK) == PAWN && abs(to_row - from_row) == 2) {
    int ep_row = (from_row + to_row) / 2;
    int ep_col = from_col;
    board_ptr->en_passant_sq = ep_row * BOARD_SIZE + ep_col;
  }

  board_ptr->current_player =
      (board_ptr->current_player == WHITE) ? BLACK : WHITE;
}

/**
 * @brief Revert a previously applied move on a Board instance.
 *
 * Restores board state using fields stored inside @c move (for example
 * previous castling rights and en-passant square).
 *
 * @param board_ptr pointer to Board to modify
 * @param move pointer to Move containing undo metadata
 */
void do_unmake_move_on(Board *board_ptr, Move *move) {
  if (!board_ptr || !move) {
    return;
  }

  board_ptr->current_player =
      (board_ptr->current_player == WHITE) ? BLACK : WHITE;

  board_ptr->squares[move->from_row][move->from_col] = move->piece;
  board_ptr->squares[move->to_row][move->to_col] = move->captured_piece;

  /* Restore en-passant captured pawn if this was an en-passant capture */
  if (move->is_en_passant) {
    /* Clear the moved-to square (where the capturing pawn landed) */
    board_ptr->squares[move->to_row][move->to_col] = EMPTY;
    /* Restore the captured pawn to its original square using the stored
     * captured_piece value. If captured_piece is EMPTY here it indicates a
     * bug in do_make_move_on; handle defensively by leaving board unchanged. */
    if (move->captured_piece != EMPTY) {
      board_ptr->squares[move->from_row][move->to_col] = move->captured_piece;
    } else {
      /* Internal inconsistency: we expected a recorded captured pawn for
       * en-passant. Attempt a best-effort recovery rather than aborting.
       * En-passant always captures an opposing pawn, so reconstruct a
       * pawn of the opposite color to the mover and place it back on the
       * board. Also update move->captured_piece so subsequent logic sees
       * a consistent value. */
      log_message("do_unmake_move_on: en-passant undo with empty "
                  "captured_piece; attempting recovery");
      int mover_color = get_piece_color(move->piece);
      int recovered_pawn = (mover_color == WHITE) ? BLACK_PAWN : WHITE_PAWN;
      move->captured_piece = recovered_pawn;
      board_ptr->squares[move->from_row][move->to_col] = recovered_pawn;
    }
  }

  if ((move->piece & PIECE_TYPE_MASK) == KING &&
      abs(move->to_col - move->from_col) == 2) {
    if (move->to_col > move->from_col) {
      int rook_row = move->from_row;
      board_ptr->squares[rook_row][KING_SIDE_ROOK_FROM_COL] =
          board_ptr->squares[rook_row][KING_SIDE_ROOK_TO_COL];
      board_ptr->squares[rook_row][KING_SIDE_ROOK_TO_COL] = EMPTY;
    } else {
      int rook_row = move->from_row;
      board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_FROM_COL] =
          board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_TO_COL];
      board_ptr->squares[rook_row][QUEEN_SIDE_ROOK_TO_COL] = EMPTY;
    }
  }

  board_ptr->castling_rights = move->prev_castling_rights;
  board_ptr->en_passant_sq = move->prev_en_passant_sq;
}
