/* movegen.c
 *
 * Compact, board-aware move generators for the engine. Generators produce
 * pseudo-legal moves into a MoveList; callers should use
 * filter_pseudo_legal_moves to remove moves that leave the king in check.
 */

#include "movegen.h"
#include <stdlib.h>

/* Local named constants to satisfy static analysis (avoid magic numbers) */
#define KNIGHT_MOVE_COUNT 8
#define KING_MOVE_COUNT 8
#define DIR_COUNT_4 4
#define INITIAL_MOVE_LIST_CAP 256
#define CASTLE_KING_SIDE_SQ1 5
#define CASTLE_KING_SIDE_SQ2 6
#define CASTLE_QUEEN_SIDE_SQ1 1
#define CASTLE_QUEEN_SIDE_SQ2 2
#define CASTLE_QUEEN_SIDE_SQ3 3
#define PAWN_START_ROW_WHITE 6
#define PAWN_START_ROW_BLACK 1
#define KING_FILE 4

/* ensure_capacity
 * Ensure `mlist` has space for at least one more Move. If the internal
 * storage is NULL it allocates an initial buffer. Resizes by doubling when
 * needed. Returns 1 on success, 0 on allocation failure. No side-effects on
 * the provided MoveList on failure.
 */
static int ensure_capacity(MoveList *mlist) {
  if (mlist->moves == NULL) {
    /* initial capacity */
    mlist->capacity = INITIAL_MOVE_LIST_CAP;
    mlist->moves = malloc(sizeof(Move) * mlist->capacity);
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
  Move *new_moves = realloc(mlist->moves, sizeof(Move) * newcap);
  if (!new_moves) {
    return 0;
  }
  mlist->moves = new_moves;
  mlist->capacity = newcap;
  return 1;
}

/* push_move
 * Append `move` to `mlist`, expanding storage if necessary. Returns 1 on
 * success, 0 on allocation failure. `mlist` must have been initialized with
 * move_list_init.
 */
static int push_move(MoveList *mlist, Move move) {
  if (!ensure_capacity(mlist)) {
    return 0;
  }
  mlist->moves[mlist->count++] = move;
  return 1;
}

/* move_list_init
 * Prepare `mlist` for use. Sets fields to empty/default values. Safe to call
 * multiple times; passing NULL is a no-op.
 */
void move_list_init(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
}

/* move_list_free
 * Free any memory owned by `mlist` and reset it to the empty state. Passing
 * NULL is a no-op.
 */
void move_list_free(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  free(mlist->moves);
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
}

/* BOARD_AT
 * Small inline accessor for board->squares[row][col]. Keeps call sites
 * compact and centralizes any future bounds handling.
 */
static inline int BOARD_AT(const Board *board, int row, int col) {
  return board->squares[row][col];
}

/* CURRENT_PLAYER_OF
 * Return the current player field from the Board. Inline for performance in
 * hot generation loops.
 */
static inline int CURRENT_PLAYER_OF(const Board *board) {
  return board->current_player;
}

/* Forward declarations for internal helpers. Most of these operate on a
 * provided `Board` instance and append pseudo-legal moves into a MoveList.
 */
/* ...existing forward declarations... */
static int filter_pseudo_legal_moves(const Board *board, MoveList *pseudo,
                                     MoveList *move_list);
static int generate_pawn_forward_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int start_row,
    int ep_sq); /* NOLINT(bugprone-easily-swappable-parameters) */
static int generate_pawn_capture_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int ep_sq); /* NOLINT(bugprone-easily-swappable-parameters) */
static int generate_pawn_enpassant_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int ep_sq); /* NOLINT(bugprone-easily-swappable-parameters) */
int generate_castling_moves_board(const Board *board, int row, int col,
                                  MoveList *move_list);
static int generate_slider_moves_board(const Board *board, int row, int col,
                                       const int directions[][2], int dir_count,
                                       MoveList *move_list);
static int generate_castling_moves_white(
    const Board *board, int row, int col,
    MoveList *move_list); /* NOLINT(bugprone-easily-swappable-parameters) */
static int generate_castling_moves_black(
    const Board *board, int row, int col,
    MoveList *move_list); /* NOLINT(bugprone-easily-swappable-parameters) */

/* push_promotion_moves_from_move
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

/* filter_pseudo_legal_moves
 * Simulate each move in `pseudo` on a Board copy and append only those moves
 * that do not leave the mover's king in check into `move_list`.
 * Returns 1 on success, 0 on allocation failure while pushing a filtered
 * move. This function does not modify `board` and expects `move_list` to be
 * initialized.
 */
static int filter_pseudo_legal_moves(const Board *board, MoveList *pseudo,
                                     MoveList *move_list) {
  move_list->count = 0;
  for (int i = 0; i < pseudo->count; i++) {
    Move move = pseudo->moves[i];

    Board tmp;
    board_copy(&tmp, board);

    int moving_side = CURRENT_PLAYER_OF(board);

    board_make_move(&tmp, &move);

    int king_r = -1;
    int king_c = -1;
    int attacked = 0;

    int found = find_king_position_board(&tmp, moving_side, &king_r, &king_c);
    if (found) {
      attacked =
          is_square_attacked_board(&tmp, king_r, king_c, tmp.current_player);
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

/* generate_moves (legacy)
 * Legacy global-wrapper kept briefly for compatibility: copy globals into a
 * local Board and call `generate_moves_board`. Returns 1 on success. This
 * function may be removed once call sites are migrated.
 */
int generate_moves(MoveList *move_list) {
  Board tmp;
  board_from_globals(&tmp);
  return generate_moves_board(&tmp, move_list);
}

/* generate_moves_board
 * Top-level move generation for a given `board` instance. Produces a list of
 * legal moves in `move_list`. Strategy:
 *  1) Build a pseudo-legal move list for every piece owned by the current
 *     player (calls per-piece generators)
 *  2) Filter the pseudo-legal list by simulating moves and removing those
 *     that leave the king in check.
 * Returns 1 on success. If memory allocation fails while constructing the
 * pseudo-legal list or while filtering, this function returns 0.
 */
int generate_moves_board(
    const Board *board,
    MoveList *move_list) { /* NOLINT(readability-identifier-length) */
  MoveList pseudo;
  move_list_init(&pseudo);

  /* Generate pseudo-legal moves for each piece owned by current player */
  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      int piece = BOARD_AT(board, row, col);
      if (piece == EMPTY) {
        continue;
      }
      if (get_piece_color(piece) != CURRENT_PLAYER_OF(board)) {
        continue;
      }

      int ok = 1;
      int type = get_piece_type(piece);
      switch (type) {
      case PAWN:
        ok = pawn_moves(board, row, col, &pseudo);
        break;
      case KNIGHT:
        ok = knight_moves(board, row, col, &pseudo);
        break;
      case BISHOP:
        ok = bishop_moves(board, row, col, &pseudo);
        break;
      case ROOK:
        ok = rook_moves(board, row, col, &pseudo);
        break;
      case QUEEN:
        ok = queen_moves(board, row, col, &pseudo);
        break;
      case KING:
        ok = king_moves(board, row, col, &pseudo);
        break;
      default:
        break;
      }
      if (!ok) {
        move_list_free(&pseudo);
        return 0;
      }
    }
  }

  /* Filter pseudo-legal moves into the provided move_list */
  int res = filter_pseudo_legal_moves(board, &pseudo, move_list);
  move_list_free(&pseudo);
  return res;
}

/* pawn_moves
 * Produce pseudo-legal pawn moves for the pawn at (row,col) in `board` and
 * append them to `move_list`. Handles quiet pushes, double pushes from the
 * start rank, captures, en-passant targets and promotion spawns. Returns 1
 * on success, 0 on allocation failure.
 */
int pawn_moves(const Board *board, int row, int col, MoveList *move_list) {
  int direction = (CURRENT_PLAYER_OF(board) == WHITE) ? -1 : 1;
  int start_row = (CURRENT_PLAYER_OF(board) == WHITE) ? PAWN_START_ROW_WHITE
                                                      : PAWN_START_ROW_BLACK;

  int ep_sq = board->en_passant_sq;

  if (!generate_pawn_forward_moves_board(board, row, col, move_list, direction,
                                         start_row, ep_sq)) {
    return 0;
  }

  if (!generate_pawn_capture_moves_board(board, row, col, move_list, direction,
                                         ep_sq)) {
    return 0;
  }

  if (!generate_pawn_enpassant_moves_board(board, row, col, move_list,
                                           direction, ep_sq)) {
    return 0;
  }

  return 1;
}

/* generate_pawn_forward_moves_board
 * Internal helper for pawn forward moves (one and two-square advances and
 * promotion on reaching the last rank). `direction` should be -1 for white
 * (moving up the board) and +1 for black. `start_row` is the pawn's initial
 * rank for double-push checks. `ep_sq` is the en-passant target square index
 * (or -1). Returns 1 on success, 0 on allocation failure.
 */
static int generate_pawn_forward_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int start_row, int ep_sq) { /* NOLINT(bugprone-easily-swappable-parameters,
                                   readability-identifier-length) */
  /* Move forward one square */
  if (is_valid_position(row + direction, col) &&
      BOARD_AT(board, row + direction, col) == EMPTY) {
    int to_row = row + direction;
    /* Promotion on reaching last rank */
    if ((CURRENT_PLAYER_OF(board) == WHITE && to_row == 0) ||
        (CURRENT_PLAYER_OF(board) == BLACK && to_row == BOARD_SIZE - 1)) {
      Move base = {row,
                   col,
                   to_row,
                   col,
                   BOARD_AT(board, row, col),
                   EMPTY,
                   0,
                   board->castling_rights,
                   ep_sq};
      if (!push_promotion_moves_from_move(move_list, base)) {
        return 0;
      }
    } else {
      Move move = {row,
                   col,
                   to_row,
                   col,
                   BOARD_AT(board, row, col),
                   EMPTY,
                   0,
                   board->castling_rights,
                   ep_sq};
      if (!push_move(move_list, move)) {
        return 0;
      }
    }

    /* Move forward two squares from starting position */
    if (row == start_row && is_valid_position(row + (2 * direction), col) &&
        BOARD_AT(board, row + (2 * direction), col) == EMPTY) {
      Move move2 = {
          row,   col, row + (2 * direction),  col,  BOARD_AT(board, row, col),
          EMPTY, 0,   board->castling_rights, ep_sq};
      if (!push_move(move_list, move2)) {
        return 0;
      }
    }
  }
  return 1;
}

/* generate_pawn_capture_moves_board
 * Internal helper to generate pawn capture moves (including promotions when
 * the capture reaches the last rank). Appends moves into `move_list`.
 */
static int generate_pawn_capture_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int ep_sq) { /* NOLINT(bugprone-easily-swappable-parameters) */
  int capture_dirs[2] = {-1, 1};
  for (int i = 0; i < 2; i++) {
    int new_row = row + direction;
    int new_col = col + capture_dirs[i];

    if (is_valid_position(new_row, new_col) &&
        BOARD_AT(board, new_row, new_col) != EMPTY &&
        ((CURRENT_PLAYER_OF(board) == WHITE &&
          is_black_piece(BOARD_AT(board, new_row, new_col))) ||
         (CURRENT_PLAYER_OF(board) == BLACK &&
          is_white_piece(BOARD_AT(board, new_row, new_col))))) {
      if ((CURRENT_PLAYER_OF(board) == WHITE && new_row == 0) ||
          (CURRENT_PLAYER_OF(board) == BLACK && new_row == BOARD_SIZE - 1)) {
        Move base = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     BOARD_AT(board, new_row, new_col),
                     0,
                     board->castling_rights,
                     ep_sq};
        if (!push_promotion_moves_from_move(move_list, base)) {
          return 0;
        }
      } else {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     BOARD_AT(board, new_row, new_col),
                     0,
                     board->castling_rights,
                     ep_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }
  return 1;
}

/* generate_pawn_enpassant_moves_board
 * Append a legal en-passant capture move if the board's en_passant_sq
 * indicates a valid target adjacent to the pawn. Returns 1 on success, 0 on
 * allocation failure.
 */
static int generate_pawn_enpassant_moves_board(
    const Board *board, int row, int col, MoveList *move_list, int direction,
    int ep_sq) { /* NOLINT(bugprone-easily-swappable-parameters) */
  if (ep_sq == -1) {
    return 1;
  }
  int ep_row = ep_sq / BOARD_SIZE;
  int ep_col = ep_sq % BOARD_SIZE;
  if (ep_row == row + direction && abs(ep_col - col) == 1) {
    int cap_row = row;
    int cap_col = ep_col;
    int captured_pawn = BOARD_AT(board, cap_row, cap_col);
    if (get_piece_type(captured_pawn) == PAWN &&
        get_piece_color(captured_pawn) != CURRENT_PLAYER_OF(board)) {
      Move epmove = {row,
                     col,
                     ep_row,
                     ep_col,
                     BOARD_AT(board, row, col),
                     captured_pawn,
                     0,
                     board->castling_rights,
                     ep_sq};
      if (!push_move(move_list, epmove)) {
        return 0;
      }
    }
  }
  return 1;
}

/* knight_moves
 * Append pseudo-legal knight moves from (row,col) to `move_list`. Does not
 * perform king-safety filtering.
 */
int knight_moves(const Board *board, int row, int col, MoveList *move_list) {
  int knight_moves[KNIGHT_MOVE_COUNT][2] = {
      {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};

  for (int i = 0; i < KNIGHT_MOVE_COUNT; i++) {
    int new_row = row + knight_moves[i][0];
    int new_col = col + knight_moves[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(board, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(board) == WHITE &&
                     is_black_piece(BOARD_AT(board, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(board) == BLACK &&
                     is_white_piece(BOARD_AT(board, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     empty ? EMPTY : BOARD_AT(board, new_row, new_col),
                     0,
                     board->castling_rights,
                     board->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }
  return 1;
}

/* push_board_move_if_valid
 * Helper used by sliding-piece generators. Attempts to append a move from
 * (from_row,from_col) to (to_row,to_col). If the destination is empty, a
 * quiet move is appended. If it holds an opponent piece, a capture is
 * appended. If it holds a friendly piece, nothing is appended. On success
 * returns 0 (empty) or 1 (capture). Returns -1 on allocation failure.
 * If `out_kind` is non-NULL it receives the kind (0=empty,1=capture,2=blocked).
 */
/* Helper to push a move for a sliding piece step. Returns:
 *  -1 on memory failure, 0 if moved to empty square, 1 if captured opponent,
 *  2 if blocked by friendly piece.
 */
static int push_board_move_if_valid(const Board *board, int from_row,
                                    int from_col, int to_row, int to_col,
                                    MoveList *move_list, int *out_kind) {
  int target = BOARD_AT(board, to_row, to_col);
  if (target == EMPTY) {
    Move move = {from_row,
                 from_col,
                 to_row,
                 to_col,
                 BOARD_AT(board, from_row, from_col),
                 EMPTY,
                 0,
                 board->castling_rights,
                 board->en_passant_sq};
    if (!push_move(move_list, move)) {
      return -1;
    }
    if (out_kind) {
      *out_kind = 0;
    }
    return 0;
  }

  if ((CURRENT_PLAYER_OF(board) == WHITE && is_black_piece(target)) ||
      (CURRENT_PLAYER_OF(board) == BLACK && is_white_piece(target))) {
    Move move = {from_row,
                 from_col,
                 to_row,
                 to_col,
                 BOARD_AT(board, from_row, from_col),
                 target,
                 0,
                 board->castling_rights,
                 board->en_passant_sq};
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

/* generate_slider_moves_board
 * Generic sliding-piece mover: follows `directions` from (row,col) and uses
 * push_board_move_if_valid to append moves until blocked. Returns 1 on
 * success, 0 on allocation failure.
 */
static int generate_slider_moves_board(const Board *board, int row, int col,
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
      int res = push_board_move_if_valid(board, row, col, new_row, new_col,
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

/* bishop_moves
 * Generate diagonal sliding moves for a bishop at (row,col).
 */
int bishop_moves(const Board *board, int row, int col, MoveList *move_list) {
  int directions[DIR_COUNT_4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
  return generate_slider_moves_board(board, row, col, directions, DIR_COUNT_4,
                                     move_list);
}

/* rook_moves
 * Generate orthogonal sliding moves for a rook at (row,col).
 */
int rook_moves(const Board *board, int row, int col, MoveList *move_list) {
  int directions_rook[DIR_COUNT_4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  return generate_slider_moves_board(board, row, col, directions_rook,
                                     DIR_COUNT_4, move_list);
}

/* queen_moves
 * Generate combined diagonal+orthogonal sliding moves for a queen at
 * (row,col).
 */
int queen_moves(const Board *board, int row, int col, MoveList *move_list) {
  int directions_queen[DIR_COUNT_4 * 2][2] = {
      {-1, -1}, {-1, 1}, {1, -1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  return generate_slider_moves_board(board, row, col, directions_queen,
                                     DIR_COUNT_4 * 2, move_list);
}

/* king_moves
 * Generate single-square king moves and castling pseudo-legal moves for a
 * king at (row,col). Caller must filter moves that would leave the king in
 * check.
 */
int king_moves(const Board *board, int row, int col, MoveList *move_list) {
  int king_moves[KING_MOVE_COUNT][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
                                        {0, 1},   {1, -1}, {1, 0},  {1, 1}};

  for (int i = 0; i < KING_MOVE_COUNT; i++) {
    int new_row = row + king_moves[i][0];
    int new_col = col + king_moves[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(board, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(board) == WHITE &&
                     is_black_piece(BOARD_AT(board, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(board) == BLACK &&
                     is_white_piece(BOARD_AT(board, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     empty ? EMPTY : BOARD_AT(board, new_row, new_col),
                     0,
                     board->castling_rights,
                     board->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      }
    }
  }

  if (get_piece_type(BOARD_AT(board, row, col)) == KING) {
    if (!generate_castling_moves_board(board, row, col, move_list)) {
      return 0;
    }
  }

  return 1;
}

/* generate_castling_moves_white / generate_castling_moves_black
 * Per-color castling validators that append castling moves when the path is
 * clear, the relevant castling right exists, and no intermediate square is
 * attacked. Returns 1 on success, 0 on allocation failure.
 */
static int generate_castling_moves_white(
    const Board *board, int row, int col,
    MoveList *move_list) { /* NOLINT(bugprone-easily-swappable-parameters) */
  int white_back = BOARD_SIZE - 1;
  if ((board->castling_rights & CASTLE_WHITE_KING) &&
      BOARD_AT(board, white_back, CASTLE_KING_SIDE_SQ1) == EMPTY &&
      BOARD_AT(board, white_back, CASTLE_KING_SIDE_SQ2) == EMPTY) {
    if (!is_square_attacked_board(board, white_back, KING_FILE, BLACK) &&
        !is_square_attacked_board(board, white_back, CASTLE_KING_SIDE_SQ1,
                                  BLACK) &&
        !is_square_attacked_board(board, white_back, CASTLE_KING_SIDE_SQ2,
                                  BLACK)) {
      Move kside = {white_back,
                    KING_FILE,
                    white_back,
                    CASTLE_KING_SIDE_SQ2,
                    BOARD_AT(board, white_back, KING_FILE),
                    EMPTY,
                    0,
                    board->castling_rights,
                    board->en_passant_sq};
      if (!push_move(move_list, kside)) {
        return 0;
      }
    }
  }
  if ((board->castling_rights & CASTLE_WHITE_QUEEN) &&
      BOARD_AT(board, white_back, CASTLE_QUEEN_SIDE_SQ1) == EMPTY &&
      BOARD_AT(board, white_back, CASTLE_QUEEN_SIDE_SQ2) == EMPTY &&
      BOARD_AT(board, white_back, CASTLE_QUEEN_SIDE_SQ3) == EMPTY) {
    if (!is_square_attacked_board(board, white_back, KING_FILE, BLACK) &&
        !is_square_attacked_board(board, white_back, CASTLE_QUEEN_SIDE_SQ3,
                                  BLACK) &&
        !is_square_attacked_board(board, white_back, CASTLE_QUEEN_SIDE_SQ2,
                                  BLACK)) {
      Move qside = {white_back,
                    KING_FILE,
                    white_back,
                    CASTLE_QUEEN_SIDE_SQ2,
                    BOARD_AT(board, white_back, KING_FILE),
                    EMPTY,
                    0,
                    board->castling_rights,
                    board->en_passant_sq};
      if (!push_move(move_list, qside)) {
        return 0;
      }
    }
  }
  return 1;
}

static int generate_castling_moves_black(
    const Board *board, int row, int col,
    MoveList *move_list) { /* NOLINT(bugprone-easily-swappable-parameters) */
  int black_back = 0;
  if ((board->castling_rights & CASTLE_BLACK_KING) &&
      BOARD_AT(board, black_back, CASTLE_KING_SIDE_SQ1) == EMPTY &&
      BOARD_AT(board, black_back, CASTLE_KING_SIDE_SQ2) == EMPTY) {
    if (!is_square_attacked_board(board, black_back, KING_FILE, WHITE) &&
        !is_square_attacked_board(board, black_back, CASTLE_KING_SIDE_SQ1,
                                  WHITE) &&
        !is_square_attacked_board(board, black_back, CASTLE_KING_SIDE_SQ2,
                                  WHITE)) {
      Move kside = {black_back,
                    KING_FILE,
                    black_back,
                    CASTLE_KING_SIDE_SQ2,
                    BOARD_AT(board, black_back, KING_FILE),
                    EMPTY,
                    0,
                    board->castling_rights,
                    board->en_passant_sq};
      if (!push_move(move_list, kside)) {
        return 0;
      }
    }
  }
  if ((board->castling_rights & CASTLE_BLACK_QUEEN) &&
      BOARD_AT(board, black_back, CASTLE_QUEEN_SIDE_SQ1) == EMPTY &&
      BOARD_AT(board, black_back, CASTLE_QUEEN_SIDE_SQ2) == EMPTY &&
      BOARD_AT(board, black_back, CASTLE_QUEEN_SIDE_SQ3) == EMPTY) {
    if (!is_square_attacked_board(board, black_back, KING_FILE, WHITE) &&
        !is_square_attacked_board(board, black_back, CASTLE_QUEEN_SIDE_SQ3,
                                  WHITE) &&
        !is_square_attacked_board(board, black_back, CASTLE_QUEEN_SIDE_SQ2,
                                  WHITE)) {
      Move qside = {black_back,
                    KING_FILE,
                    black_back,
                    CASTLE_QUEEN_SIDE_SQ2,
                    BOARD_AT(board, black_back, KING_FILE),
                    EMPTY,
                    0,
                    board->castling_rights,
                    board->en_passant_sq};
      if (!push_move(move_list, qside)) {
        return 0;
      }
    }
  }
  return 1;
}

/* generate_castling_moves_board
 * Dispatch to color-specific castling checks.
 */
int generate_castling_moves_board(const Board *board, int row, int col,
                                  MoveList *move_list) {
  if (CURRENT_PLAYER_OF(board) == WHITE) {
    return generate_castling_moves_white(board, row, col, move_list);
  }
  return generate_castling_moves_black(board, row, col, move_list);
}
