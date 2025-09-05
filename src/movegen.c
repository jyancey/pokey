/* @(#)movegen.c - Board-aware move generators
 *
 * Movegen implements compact, board-aware pseudo-legal move generators
 * for each piece type. Generators append candidate moves into a MoveList
 * which callers may filter to remove moves that leave the king in check.
 * The module exposes per-piece generators (pawn_moves, knight_moves, ...)
 * and a top-level `moves` function that returns all legal moves for a
 * given Board instance.
 *
 * Copyright (C) 2025 John Yancey
 */

#include "movegen.h"
#include <stdlib.h>
#include <string.h>

/** Local constants */
#define KNIGHT_MOVE_COUNT 8
#define KING_MOVE_COUNT 8
#define DIR_COUNT_4 4
#define INITIAL_MOVE_LIST_CAP 256
#define CASTLE_KING_SIDE_SQ1 (KING_SIDE_ROOK_TO_COL)
#define CASTLE_KING_SIDE_SQ2 (KING_SIDE_KING_TO_COL)
#define CASTLE_QUEEN_SIDE_SQ1 (QUEEN_SIDE_ROOK_TO_COL)
#define CASTLE_QUEEN_SIDE_SQ2 (QUEEN_SIDE_KING_TO_COL)
#define CASTLE_QUEEN_SIDE_SQ3 (QUEEN_SIDE_ROOK_TO_COL - 1)
#define PAWN_START_ROW_WHITE (BOARD_SIZE - 2)
#define PAWN_START_ROW_BLACK 1
#define KING_FILE (BOARD_SIZE / 2)

/* Forward declarations for internal helpers. */
static int pawn_moves(const Board *brd, int row, int col, MoveList *move_list);
static int knight_moves(const Board *brd, int row, int col,
                        MoveList *move_list);
static int bishop_moves(const Board *brd, int row, int col,
                        MoveList *move_list);
static int rook_moves(const Board *brd, int row, int col, MoveList *move_list);
static int queen_moves(const Board *brd, int row, int col, MoveList *move_list);
static int king_moves(const Board *brd, int row, int col, MoveList *move_list);
static int castling_moves(const Board *brd, int row, int col,
                          MoveList *move_list);
static int filter_pseudo_legal_moves(const Board *brd, MoveList *pseudo,
                                     MoveList *move_list);
static int pawn_forward_moves(const Board *brd, int row, int col,
                              MoveList *move_list, int direction, int start_row,
                              int ep_sq);
static int pawn_capture_moves(const Board *brd, int row, int col,
                              MoveList *move_list, int direction, int ep_sq);
static int pawn_enpassant_moves(const Board *brd, int row, int col,
                                MoveList *move_list, int direction, int ep_sq);
static int slider_moves(const Board *brd, int row, int col,
                        const int directions[][2], int dir_count,
                        MoveList *move_list);
static int castling_moves_white(const Board *brd, int row, int col,
                                MoveList *move_list);
static int castling_moves_black(const Board *brd, int row, int col,
                                MoveList *move_list);

/**
 * @brief Ensure that `mlist` has capacity for at least one more Move.
 *
 * If `mlist->moves` is NULL, allocate initial storage. If full, grow the
 * allocation.
 *
 * @param mlist pointer to MoveList to ensure capacity
 * @return 1 on success, 0 on allocation failure
 */
static int ensure_capacity(MoveList *mlist) {
  if (mlist->moves == NULL) {
    /* initial capacity */
    mlist->capacity = INITIAL_MOVE_LIST_CAP;
    if (mlist->allocator && mlist->allocator->alloc) {
      mlist->moves = mlist->allocator->alloc(sizeof(Move) * mlist->capacity);
    } else {
      mlist->moves = malloc(sizeof(Move) * mlist->capacity);
    }
    if (!mlist->moves) {
      return 0;
    }
    return 1;
  }
  if (mlist->count < mlist->capacity) {
    return 1;
  }
  /* grow */
  int newcap = mlist->capacity * 2;
  Move *new_moves = NULL;
  if (mlist->allocator) {
    if (mlist->allocator->realloc) {
      new_moves =
          mlist->allocator->realloc(mlist->moves, sizeof(Move) * newcap);
    } else if (mlist->allocator->alloc) {
      /* Alloc-only allocator (e.g., arena). Allocate a new block and copy. Do
         not free old block unless a dealloc hook is provided. */
      new_moves = mlist->allocator->alloc(sizeof(Move) * newcap);
      if (new_moves && mlist->moves) {
        memmove(new_moves, mlist->moves, sizeof(Move) * mlist->capacity);
        if (mlist->allocator->dealloc) {
          mlist->allocator->dealloc(mlist->moves);
        }
      }
    } else {
      /* Fallback to system realloc when allocator provides no hooks */
      Move *tmp = (Move *)realloc(mlist->moves, sizeof(Move) * newcap);
      new_moves = tmp;
    }
  } else {
    Move *tmp = (Move *)realloc(mlist->moves, sizeof(Move) * newcap);
    new_moves = tmp;
  }
  if (!new_moves) {
    return 0;
  }
  mlist->moves = new_moves;
  mlist->capacity = newcap;
  return 1;
}

/**
 * @brief Append a Move to the MoveList.
 *
 * @param mlist Pointer to the MoveList to append to.
 * @param move The Move to append.
 * @return 1 on success, 0 on allocation failure.
 */
static int push_move(MoveList *mlist, Move move) {
  if (!ensure_capacity(mlist)) {
    return 0;
  }
  mlist->moves[mlist->count++] = move;
  return 1;
}

/**
 * @brief Initialize a MoveList.
 *
 * @param mlist Pointer to the MoveList to initialize.
 */
void move_list_init(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
  mlist->allocator = NULL;
}

void move_list_init_with_allocator(MoveList *mlist,
                                   MoveListAllocator *allocator) {
  if (!mlist) {
    return;
  }
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
  mlist->allocator = allocator;
}

/**
 * @brief Free the resources held by a MoveList.
 *
 * @param mlist Pointer to the MoveList to free.
 */
void move_list_free(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  if (mlist->moves) {
    if (mlist->allocator) {
      /* If allocator provided a dealloc hook, use it. If allocator exists but
         has no dealloc, assume backing storage is arena-managed and do not call
         free. */
      if (mlist->allocator->dealloc) {
        mlist->allocator->dealloc(mlist->moves);
      }
    } else {
      free(mlist->moves);
    }
    mlist->moves = NULL;
  }
  mlist->count = 0;
  mlist->capacity = 0;
}

void move_list_reset(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  /* Do not free storage; just reset count so list can be reused. */
  mlist->count = 0;
}

int move_list_grow_for_test(MoveList *mlist) { return ensure_capacity(mlist); }

/**
 * @brief Access the piece at (row,col) on the board.
 * @param brd Pointer to the Board.
 * @param row The row index (0-based).
 * @param col The column index (0-based).
 * @return The piece at the specified square, or EMPTY if none.
 */
static inline int BOARD_AT(const Board *brd, int row, int col) {
  return brd->squares[row][col];
}

/**
 * @brief Get the current player from the Board.
 * @param brd Pointer to the Board.
 * @return The current player.
 */
static inline int CURRENT_PLAYER_OF(const Board *brd) {
  return brd->current_player;
}

/** push_promotion_moves_from_move
 * Given a prepared `base_move` whose to-square is on the last rank for the
 * mover, append four promotion moves (Q,R,B,N) to `move_list`. Returns 1 on
 * success, 0 if push_move fails due to allocation.
 */
static int push_promotion_moves_from_move(MoveList *move_list, Move base_move) {
  base_move.promotion = QUEEN;
  if (!push_move(move_list, base_move)) {
    return 0;
  }
  base_move.promotion = ROOK;
  if (!push_move(move_list, base_move)) {
    return 0;
  }
  base_move.promotion = BISHOP;
  if (!push_move(move_list, base_move)) {
    return 0;
  }
  base_move.promotion = KNIGHT;
  if (!push_move(move_list, base_move)) {
    return 0;
  }
  return 1;
}

/** filter_pseudo_legal_moves
 * Simulate each move in `pseudo` on a Board copy and append only those moves
 * that do not leave the mover's king in check into `move_list`.
 * Returns 1 on success, 0 on allocation failure while pushing a filtered
 * move. This function does not modify `board` and expects `move_list` to be
 * initialized.
 */
static int filter_pseudo_legal_moves(const Board *brd, MoveList *pseudo,
                                     MoveList *move_list) {
  move_list->count = 0;
  for (int i = 0; i < pseudo->count; i++) {
    Move move = pseudo->moves[i];

    Board sim_board;
    board_copy(&sim_board, brd);

    int moving_side = CURRENT_PLAYER_OF(brd);

    board_make_move(&sim_board, &move);

    int king_r = -1;
    int king_c = -1;
    int attacked = 0;

    int found =
        find_king_position_board(&sim_board, moving_side, &king_r, &king_c);
    if (found) {
      attacked = is_square_attacked_board(&sim_board, king_r, king_c,
                                          sim_board.current_player);
    } else {
      attacked = 1;
    }

    if (!attacked) {
      if (!push_move(move_list, move)) {
        return 0; /* indicate failure due to memory alloc */
      }
    }
  }
  return 1;
}

/** moves
 * Top-level move generation for a given `brd` instance. Produces a list of
 * legal moves in `move_list`. Strategy:
 *  1) Build a pseudo-legal move list for every piece owned by the current
 *     player (calls per-piece generators)
 *  2) Filter the pseudo-legal list by simulating moves and removing those
 *     that leave the king in check.
 *
 * Returns 1 on success. If memory allocation fails while constructing the
 * pseudo-legal list or while filtering, this function returns 0.
 */
int moves(const Board *brd, MoveList *move_list) {
  MoveList pseudo;
  move_list_init(&pseudo);

  /** Generate pseudo-legal moves for each piece owned by current player */
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      int piece = BOARD_AT(brd, row, col);
      if (piece == EMPTY) {
        continue;
      }
      if (get_piece_color(piece) != CURRENT_PLAYER_OF(brd)) {
        continue;
      }

      int gen_ok = 1;
      int type = get_piece_type(piece);
      switch (type) {
      case PAWN:
        gen_ok = pawn_moves(brd, row, col, &pseudo);
        break;
      case KNIGHT:
        gen_ok = knight_moves(brd, row, col, &pseudo);
        break;
      case BISHOP:
        gen_ok = bishop_moves(brd, row, col, &pseudo);
        break;
      case ROOK:
        gen_ok = rook_moves(brd, row, col, &pseudo);
        break;
      case QUEEN:
        gen_ok = queen_moves(brd, row, col, &pseudo);
        break;
      case KING:
        gen_ok = king_moves(brd, row, col, &pseudo);
        break;
      default:
        break;
      }
      if (!gen_ok) {
        move_list_free(&pseudo);
        return 0;
      }
    }
  }

  /* Filter pseudo-legal moves into the provided move_list */
  int res = filter_pseudo_legal_moves(brd, &pseudo, move_list);
  move_list_free(&pseudo);
  return res;
}

/** pawn_moves
 * Produce pseudo-legal pawn moves for the pawn at (row,col) in `board` and
 * append them to `move_list`. Handles quiet pushes, double pushes from the
 * start rank, captures, en-passant targets and promotion spawns. Returns 1
 * on success, 0 on allocation failure.
 */
static int pawn_moves(const Board *brd, int row, int col, MoveList *move_list) {
  int direction = (CURRENT_PLAYER_OF(brd) == WHITE) ? -1 : 1;
  int start_row = (CURRENT_PLAYER_OF(brd) == WHITE) ? PAWN_START_ROW_WHITE
                                                    : PAWN_START_ROW_BLACK;

  int ep_sq = brd->en_passant_sq;

  if (!pawn_forward_moves(brd, row, col, move_list, direction, start_row,
                          ep_sq)) {
    return 0;
  }
  if (!pawn_capture_moves(brd, row, col, move_list, direction, ep_sq)) {
    return 0;
  }
  if (!pawn_enpassant_moves(brd, row, col, move_list, direction, ep_sq)) {
    return 0;
  }

  return 1;
}

/** pawn_forward_moves
 * Internal helper for pawn forward moves (one and two-square advances and
 * promotion on reaching the last rank). `direction` should be -1 for white
 * (moving up the board) and +1 for black. `start_row` is the pawn's initial
 * rank for double-push checks. `ep_sq` is the en-passant target square index
 * (or -1). Returns 1 on success, 0 on allocation failure.
 */
static int pawn_forward_moves(const Board *brd, int row, int col,
                              MoveList *move_list, int direction, int start_row,
                              int ep_sq) {
  /** Move forward one square */
  if (is_valid_position(row + direction, col) &&
      BOARD_AT(brd, row + direction, col) == EMPTY) {
    int to_row = row + direction;
    /** Promotion on reaching last rank */
    if ((CURRENT_PLAYER_OF(brd) == WHITE && to_row == 0) ||
        (CURRENT_PLAYER_OF(brd) == BLACK && to_row == BOARD_SIZE - 1)) {
      Move base = {row,
                   col,
                   to_row,
                   col,
                   BOARD_AT(brd, row, col),
                   EMPTY,
                   0,
                   0,
                   brd->castling_rights,
                   ep_sq};
      if (!push_promotion_moves_from_move(move_list, base)) {
        return 0;
      }
    } else {
      Move move = {row,
                   col,
                   to_row,
                   col,
                   BOARD_AT(brd, row, col),
                   EMPTY,
                   0,
                   0,
                   brd->castling_rights,
                   ep_sq};
      if (!push_move(move_list, move)) {
        return 0;
      }
    }

    /** Move forward two squares from starting position */
    if (row == start_row && is_valid_position(row + (2 * direction), col) &&
        BOARD_AT(brd, row + (2 * direction), col) == EMPTY) {
      Move move2 = {
          row, col, row + (2 * direction), col,  BOARD_AT(brd, row, col), EMPTY,
          0,   0,   brd->castling_rights,  ep_sq};
      if (!push_move(move_list, move2)) {
        return 0;
      }
    }
  }
  return 1;
}

/** pawn_capture_moves
 * Internal helper to generate pawn capture moves (including promotions when
 * the capture reaches the last rank). Appends moves into `move_list`.
 */
static int pawn_capture_moves(const Board *brd, int row, int col,
                              MoveList *move_list, int direction, int ep_sq) {
  int capture_dirs[2] = {-1, 1};
  for (int i = 0; i < 2; i++) {
    int new_row = row + direction;
    int new_col = col + capture_dirs[i];

    if (is_valid_position(new_row, new_col) &&
        BOARD_AT(brd, new_row, new_col) != EMPTY &&
        ((CURRENT_PLAYER_OF(brd) == WHITE &&
          is_black_piece(BOARD_AT(brd, new_row, new_col))) ||
         (CURRENT_PLAYER_OF(brd) == BLACK &&
          is_white_piece(BOARD_AT(brd, new_row, new_col))))) {
      if ((CURRENT_PLAYER_OF(brd) == WHITE && new_row == 0) ||
          (CURRENT_PLAYER_OF(brd) == BLACK && new_row == BOARD_SIZE - 1)) {
        Move base = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(brd, row, col),
                     BOARD_AT(brd, new_row, new_col),
                     0,
                     0,
                     brd->castling_rights,
                     ep_sq};
        if (!push_promotion_moves_from_move(move_list, base)) {
          return 0;
        }
      } else {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(brd, row, col),
                     BOARD_AT(brd, new_row, new_col),
                     0,
                     0,
                     brd->castling_rights,
                     ep_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }
  return 1;
}

/** pawn_enpassant_moves
 * Append a legal en-passant capture move if the board's en_passant_sq
 * indicates a valid target adjacent to the pawn. Returns 1 on success, 0 on
 * allocation failure.
 */
static int pawn_enpassant_moves(const Board *brd, int row, int col,
                                MoveList *move_list, int direction, int ep_sq) {
  if (ep_sq == EP_NONE) {
    return 1;
  }
  int ep_row = ep_sq / BOARD_SIZE;
  int ep_col = ep_sq % BOARD_SIZE;
  if (ep_row == row + direction && abs(ep_col - col) == 1) {
    int cap_row = row;
    int cap_col = ep_col;
    int captured_pawn = BOARD_AT(brd, cap_row, cap_col);
    if (get_piece_type(captured_pawn) == PAWN &&
        get_piece_color(captured_pawn) != CURRENT_PLAYER_OF(brd)) {
      Move epmove = {row,
                     col,
                     ep_row,
                     ep_col,
                     BOARD_AT(brd, row, col),
                     captured_pawn,
                     0,
                     1,
                     brd->castling_rights,
                     ep_sq};
      if (!push_move(move_list, epmove)) {
        return 0;
      }
    }
  }
  return 1;
}

/** knight_moves
 * Append pseudo-legal knight moves from (row,col) to `move_list`. Does not
 * perform king-safety filtering.
 */
static int knight_moves(const Board *brd, int row, int col,
                        MoveList *move_list) {
  int knight_offsets[KNIGHT_MOVE_COUNT][2] = {
      {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};

  for (int i = 0; i < KNIGHT_MOVE_COUNT; i++) {
    int new_row = row + knight_offsets[i][0];
    int new_col = col + knight_offsets[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(brd, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(brd) == WHITE &&
                     is_black_piece(BOARD_AT(brd, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(brd) == BLACK &&
                     is_white_piece(BOARD_AT(brd, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(brd, row, col),
                     empty ? EMPTY : BOARD_AT(brd, new_row, new_col),
                     0,
                     0,
                     brd->castling_rights,
                     brd->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }
  return 1;
}

/**
 * @brief Attempt to push a move from (from_row,from_col) to (to_row,to_col)
 * onto move_list if valid.
 * @param brd Pointer to the Board.
 * @param from_row The starting row of the piece.
 * @param from_col The starting column of the piece.
 * @param to_row The target row of the piece.
 * @param to_col The target column of the piece.
 * @param move_list Pointer to the MoveList to append moves to.
 * @param out_kind Optional pointer to an int to receive the kind of move:
 *                 0 = quiet move, 1 = capture, 2 = blocked by friendly piece.
 * @return 1 if a quiet move was pushed, -1 on allocation failure, 0 if a
 */
static int push_board_move_if_valid(const Board *brd, int from_row,
                                    int from_col, int to_row, int to_col,
                                    MoveList *move_list, int *out_kind) {
  int target = BOARD_AT(brd, to_row, to_col);
  if (target == EMPTY) {
    Move move = {from_row,
                 from_col,
                 to_row,
                 to_col,
                 BOARD_AT(brd, from_row, from_col),
                 EMPTY,
                 0,
                 0,
                 brd->castling_rights,
                 brd->en_passant_sq};
    if (!push_move(move_list, move)) {
      return -1;
    }
    if (out_kind) {
      *out_kind = 0;
    }
    return 0;
  }

  if ((CURRENT_PLAYER_OF(brd) == WHITE && is_black_piece(target)) ||
      (CURRENT_PLAYER_OF(brd) == BLACK && is_white_piece(target))) {
    Move move = {from_row,
                 from_col,
                 to_row,
                 to_col,
                 BOARD_AT(brd, from_row, from_col),
                 target,
                 0,
                 0,
                 brd->castling_rights,
                 brd->en_passant_sq};
    if (!push_move(move_list, move)) {
      return -1;
    }
    if (out_kind) {
      *out_kind = 1;
    }
    return 1;
  }

  if (out_kind) {
    *out_kind = 2;
  }
  return 2;
}

/** slider_moves
 * Generic sliding-piece mover: follows `directions` from (row,col) and uses
 * push_board_move_if_valid to append moves until blocked. Returns 1 on
 * success, 0 on allocation failure.
 */
static int slider_moves(const Board *brd, int row, int col,
                        const int directions[][2], int dir_count,
                        MoveList *move_list) {

  for (int dir = 0; dir < dir_count; dir++) {
    for (int i = 1; i < BOARD_SIZE; i++) {
      int new_row = row + (directions[dir][0] * i);
      int new_col = col + (directions[dir][1] * i);

      if (!is_valid_position(new_row, new_col)) {
        break;
      }

      int kind = 0;
      int res = push_board_move_if_valid(brd, row, col, new_row, new_col,
                                         move_list, &kind);
      if (res == -1) {
        return 0;
      }
      if (kind != 0) { /* capture or blocked by friend: stop sliding */
        break;
      }
    }
  }
  return 1;
}

/** bishop_moves
 * Generate diagonal sliding moves for a bishop at (row,col).
 */
static int bishop_moves(const Board *brd, int row, int col,
                        MoveList *move_list) {
  int directions[DIR_COUNT_4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
  return slider_moves(brd, row, col, directions, DIR_COUNT_4, move_list);
}

/** rook_moves
 * Generate orthogonal sliding moves for a rook at (row,col).
 */
static int rook_moves(const Board *brd, int row, int col, MoveList *move_list) {
  int directions_rook[DIR_COUNT_4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  return slider_moves(brd, row, col, directions_rook, DIR_COUNT_4, move_list);
}

/**
 * @brief Generate combined diagonal+orthogonal sliding moves for a queen at
 * (row,col).
 * @param brd Pointer to the Board.
 * @param row The row of the queen.
 * @param col The column of the queen.
 * @param move_list Pointer to the MoveList to append moves to.
 * @return 1 on success, 0 on allocation failure.
 */
static int queen_moves(const Board *brd, int row, int col,
                       MoveList *move_list) {
  int directions_queen[DIR_COUNT_4 * 2][2] = {
      {-1, -1}, {-1, 1}, {1, -1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  return slider_moves(brd, row, col, directions_queen, DIR_COUNT_4 * 2,
                      move_list);
}

/**
 * @brief Generate all legal moves for a king at (row,col).
 * @param brd Pointer to the Board.
 * @param row The row of the king.
 * @param col The column of the king.
 * @param move_list Pointer to the MoveList to append moves to.
 * @return 1 on success, 0 on allocation failure.
 */
static int king_moves(const Board *brd, int row, int col, MoveList *move_list) {
  int king_offsets[KING_MOVE_COUNT][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
                                          {0, 1},   {1, -1}, {1, 0},  {1, 1}};

  for (int i = 0; i < KING_MOVE_COUNT; i++) {
    int new_row = row + king_offsets[i][0];
    int new_col = col + king_offsets[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(brd, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(brd) == WHITE &&
                     is_black_piece(BOARD_AT(brd, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(brd) == BLACK &&
                     is_white_piece(BOARD_AT(brd, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(brd, row, col),
                     empty ? EMPTY : BOARD_AT(brd, new_row, new_col),
                     0,
                     0,
                     brd->castling_rights,
                     brd->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }

  if (get_piece_type(BOARD_AT(brd, row, col)) == KING) {
    if (!castling_moves(brd, row, col, move_list)) {
      return 0;
    }
  }

  return 1;
}

/**
 * @brief Generate castling moves for the white king.
 * @param brd Pointer to the Board.
 * @param row The row of the king.
 * @param col The column of the king.
 * @param move_list Pointer to the MoveList to append moves to.
 * @return 1 on success, 0 on allocation failure.
 */
static int castling_moves_white(const Board *brd, int row, int col,
                                MoveList *move_list) {
  (void)row;
  (void)col;
  int white_back = BOARD_SIZE - 1;
  if ((brd->castling_rights & CASTLE_WHITE_KING) &&
      BOARD_AT(brd, white_back, CASTLE_KING_SIDE_SQ1) == EMPTY &&
      BOARD_AT(brd, white_back, CASTLE_KING_SIDE_SQ2) == EMPTY) {
    if (!is_square_attacked_board(brd, white_back, KING_FILE, BLACK) &&
        !is_square_attacked_board(brd, white_back, CASTLE_KING_SIDE_SQ1,
                                  BLACK) &&
        !is_square_attacked_board(brd, white_back, CASTLE_KING_SIDE_SQ2,
                                  BLACK)) {
      Move kside = {white_back,
                    KING_FILE,
                    white_back,
                    CASTLE_KING_SIDE_SQ2,
                    BOARD_AT(brd, white_back, KING_FILE),
                    EMPTY,
                    0,
                    0,
                    brd->castling_rights,
                    brd->en_passant_sq};
      if (!push_move(move_list, kside)) {
        return 0;
      }
    }
  }
  if ((brd->castling_rights & CASTLE_WHITE_QUEEN) &&
      BOARD_AT(brd, white_back, CASTLE_QUEEN_SIDE_SQ1) == EMPTY &&
      BOARD_AT(brd, white_back, CASTLE_QUEEN_SIDE_SQ2) == EMPTY &&
      BOARD_AT(brd, white_back, CASTLE_QUEEN_SIDE_SQ3) == EMPTY) {
    if (!is_square_attacked_board(brd, white_back, KING_FILE, BLACK) &&
        !is_square_attacked_board(brd, white_back, CASTLE_QUEEN_SIDE_SQ3,
                                  BLACK) &&
        !is_square_attacked_board(brd, white_back, CASTLE_QUEEN_SIDE_SQ2,
                                  BLACK)) {
      Move qside = {white_back,
                    KING_FILE,
                    white_back,
                    CASTLE_QUEEN_SIDE_SQ2,
                    BOARD_AT(brd, white_back, KING_FILE),
                    EMPTY,
                    0,
                    0,
                    brd->castling_rights,
                    brd->en_passant_sq};
      if (!push_move(move_list, qside)) {
        return 0;
      }
    }
  }
  return 1;
}

/**
 * @brief Generate castling moves for the black king.
 * @param brd Pointer to the Board.
 * @param row The row of the king.
 * @param col The column of the king.
 * @param move_list Pointer to the MoveList to append moves to.
 * @return 1 on success, 0 on allocation failure.
 */
static int castling_moves_black(const Board *brd, int row, int col,
                                MoveList *move_list) {
  (void)row;
  (void)col;
  int black_back = 0;
  if ((brd->castling_rights & CASTLE_BLACK_KING) &&
      BOARD_AT(brd, black_back, CASTLE_KING_SIDE_SQ1) == EMPTY &&
      BOARD_AT(brd, black_back, CASTLE_KING_SIDE_SQ2) == EMPTY) {
    if (!is_square_attacked_board(brd, black_back, KING_FILE, WHITE) &&
        !is_square_attacked_board(brd, black_back, CASTLE_KING_SIDE_SQ1,
                                  WHITE) &&
        !is_square_attacked_board(brd, black_back, CASTLE_KING_SIDE_SQ2,
                                  WHITE)) {
      Move kside = {black_back,
                    KING_FILE,
                    black_back,
                    CASTLE_KING_SIDE_SQ2,
                    BOARD_AT(brd, black_back, KING_FILE),
                    EMPTY,
                    0,
                    0,
                    brd->castling_rights,
                    brd->en_passant_sq};
      if (!push_move(move_list, kside)) {
        return 0;
      }
    }
  }
  if ((brd->castling_rights & CASTLE_BLACK_QUEEN) &&
      BOARD_AT(brd, black_back, CASTLE_QUEEN_SIDE_SQ1) == EMPTY &&
      BOARD_AT(brd, black_back, CASTLE_QUEEN_SIDE_SQ2) == EMPTY &&
      BOARD_AT(brd, black_back, CASTLE_QUEEN_SIDE_SQ3) == EMPTY) {
    if (!is_square_attacked_board(brd, black_back, KING_FILE, WHITE) &&
        !is_square_attacked_board(brd, black_back, CASTLE_QUEEN_SIDE_SQ3,
                                  WHITE) &&
        !is_square_attacked_board(brd, black_back, CASTLE_QUEEN_SIDE_SQ2,
                                  WHITE)) {
      Move qside = {black_back,
                    KING_FILE,
                    black_back,
                    CASTLE_QUEEN_SIDE_SQ2,
                    BOARD_AT(brd, black_back, KING_FILE),
                    EMPTY,
                    0,
                    0,
                    brd->castling_rights,
                    brd->en_passant_sq};
      if (!push_move(move_list, qside)) {
        return 0;
      }
    }
  }
  return 1;
}

/**
 * @brief Dispatch castling move generation based on the current player.
 * @param brd Pointer to the Board.
 * @param row The row of the king.
 * @param col The column of the king.
 * @param move_list Pointer to the MoveList to append moves to.
 * @return 1 on success, 0 on allocation failure.
 */
static int castling_moves(const Board *brd, int row, int col,
                          MoveList *move_list) {
  if (CURRENT_PLAYER_OF(brd) == WHITE) {
    return castling_moves_white(brd, row, col, move_list);
  }
  return castling_moves_black(brd, row, col, move_list);
}
