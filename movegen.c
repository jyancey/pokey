/* movegen.c
 *
 * Move generation for the chess engine.
 * Generates all legal moves for the current position.
 *
 * This implementation first generates all pseudo-legal moves (ignoring checks)
 * and then filters out those that leave the moving side's king in check.
 * This ensures a full legality filter for all move types (including captures,
 * promotions, en-passant, and castling).
 */
#include "movegen.h"
#include <stdlib.h>

/* Safe append to MoveList with simple bounds checking.
 * Returns 1 on success, 0 if the list is full (overflow). */
/* Ensure capacity and append. Returns 1 on success, 0 on allocation failure */
static int ensure_capacity(MoveList *ml) {
  if (ml->moves == NULL) {
    /* initial capacity */
    ml->capacity = 256;
    ml->moves = malloc(sizeof(Move) * ml->capacity);
    if (!ml->moves)
      return 0;
    return 1;
  }
  if (ml->count < ml->capacity)
    return 1;
  /* grow */
  int newcap = ml->capacity * 2;
  Move *nm = realloc(ml->moves, sizeof(Move) * newcap);
  if (!nm)
    return 0;
  ml->moves = nm;
  ml->capacity = newcap;
  return 1;
}

static int push_move(MoveList *ml, Move m) {
  if (!ensure_capacity(ml))
    return 0;
  ml->moves[ml->count++] = m;
  return 1;
}

void move_list_init(MoveList *ml) {
  if (!ml)
    return;
  ml->moves = NULL;
  ml->count = 0;
  ml->capacity = 0;
}

void move_list_free(MoveList *ml) {
  if (!ml)
    return;
  free(ml->moves);
  ml->moves = NULL;
  ml->count = 0;
  ml->capacity = 0;
}

/* Helper to access piece at row/col on a Board */
static inline int BOARD_AT(const Board *b, int r, int c) {
  return b->squares[r][c];
}

/* Board-aware helpers for common predicates */
static inline int CURRENT_PLAYER_OF(const Board *b) {
  return b->current_player;
}

/* Board-aware full move generation: generate all legal moves for side to move
 * represented by the Board 'b'. This first creates pseudo-legal moves using
 * the board-aware piece generators and then filters by simulating each move on
 * a Board copy and checking king safety.
 */
int generate_moves_board(const Board *b, MoveList *move_list) {
  /* First generate all pseudo-legal moves into a temporary list. */
  MoveList pseudo;
  move_list_init(&pseudo);

  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      int piece = BOARD_AT(b, r, c);
      if (piece != EMPTY &&
          ((CURRENT_PLAYER_OF(b) == WHITE && is_white_piece(piece)) ||
           (CURRENT_PLAYER_OF(b) == BLACK && is_black_piece(piece)))) {
        switch (get_piece_type(piece)) {
        case PAWN:
          if (!generate_pawn_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case KNIGHT:
          if (!generate_knight_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case BISHOP:
          if (!generate_bishop_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case ROOK:
          if (!generate_rook_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case QUEEN:
          if (!generate_queen_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case KING:
          if (!generate_king_moves_board(b, r, c, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        }
      }
    }
  }

  /* Now filter by simulating each move on a temporary Board. */
  move_list->count = 0;
  for (int i = 0; i < pseudo.count; i++) {
    Move m = pseudo.moves[i];

    Board tmp;
    board_copy(&tmp, b);

    int moving_side = CURRENT_PLAYER_OF(b);

    board_make_move(&tmp, &m);

    int king_r = -1, king_c = -1;
    int attacked = 0;

    int found = find_king_position_board(&tmp, moving_side, &king_r, &king_c);
    if (found) {
      attacked =
          is_square_attacked_board(&tmp, king_r, king_c, tmp.current_player);
    } else {
      attacked = 1;
    }

    if (!attacked) {
      if (!push_move(move_list, m)) {
        move_list_free(&pseudo);
        return 0; /* indicate failure due to memory alloc */
      }
    }
  }
  move_list_free(&pseudo);
  return 1;
}

/* Backwards-compatible wrapper: operate on the active/global board using the
 * original API. These wrapper implementations forward to the Board-aware
 * versions by creating a temporary Board from globals. */
int generate_moves(MoveList *move_list) {
  Board tmp;
  board_from_globals(&tmp);
  return generate_moves_board(&tmp, move_list);
}

/* Board-aware pawn moves */
int generate_pawn_moves_board(const Board *b, int row, int col,
                              MoveList *move_list) {
  int direction = (CURRENT_PLAYER_OF(b) == WHITE) ? -1 : 1;
  int start_row = (CURRENT_PLAYER_OF(b) == WHITE) ? 6 : 1;

/* local helpers */
#define IS_EMPTY_AT(r, c) (BOARD_AT(b, (r), (c)) == EMPTY)
  int ep_sq = b->en_passant_sq;

  /* Move forward one square */
  if (is_valid_position(row + direction, col) &&
      IS_EMPTY_AT(row + direction, col)) {
    int to_row = row + direction;
    /* Promotion on reaching last rank */
    if ((CURRENT_PLAYER_OF(b) == WHITE && to_row == 0) ||
        (CURRENT_PLAYER_OF(b) == BLACK && to_row == 7)) {
      /* generate promotion moves: Q, R, B, N */
      Move mq = {row,
                 col,
                 to_row,
                 col,
                 BOARD_AT(b, row, col),
                 EMPTY,
                 QUEEN,
                 b->castling_rights,
                 ep_sq};
      Move mr = {row,
                 col,
                 to_row,
                 col,
                 BOARD_AT(b, row, col),
                 EMPTY,
                 ROOK,
                 b->castling_rights,
                 ep_sq};
      Move mb = {row,
                 col,
                 to_row,
                 col,
                 BOARD_AT(b, row, col),
                 EMPTY,
                 BISHOP,
                 b->castling_rights,
                 ep_sq};
      Move mn = {row,
                 col,
                 to_row,
                 col,
                 BOARD_AT(b, row, col),
                 EMPTY,
                 KNIGHT,
                 b->castling_rights,
                 ep_sq};
      if (!push_move(move_list, mq))
        return 0;
      if (!push_move(move_list, mr))
        return 0;
      if (!push_move(move_list, mb))
        return 0;
      if (!push_move(move_list, mn))
        return 0;
    } else {
      Move move = {row,
                   col,
                   to_row,
                   col,
                   BOARD_AT(b, row, col),
                   EMPTY,
                   0,
                   b->castling_rights,
                   ep_sq};
      if (!push_move(move_list, move))
        return 0;
    }

    /* Move forward two squares from starting position */
    if (row == start_row && is_valid_position(row + 2 * direction, col) &&
        BOARD_AT(b, row + 2 * direction, col) == EMPTY) {
      Move move2 = {
          row,   col, row + 2 * direction, col,  BOARD_AT(b, row, col),
          EMPTY, 0,   b->castling_rights,  ep_sq};
      if (!push_move(move_list, move2))
        return 0;
    }
  }

  /* Capture diagonally */
  int capture_dirs[2] = {-1, 1};
  for (int i = 0; i < 2; i++) {
    int new_row = row + direction;
    int new_col = col + capture_dirs[i];

    if (is_valid_position(new_row, new_col) && !IS_EMPTY_AT(new_row, new_col) &&
        ((CURRENT_PLAYER_OF(b) == WHITE &&
          is_black_piece(BOARD_AT(b, new_row, new_col))) ||
         (CURRENT_PLAYER_OF(b) == BLACK &&
          is_white_piece(BOARD_AT(b, new_row, new_col))))) {
      /* If capture leads to last rank, generate promotion captures */
      if ((CURRENT_PLAYER_OF(b) == WHITE && new_row == 0) ||
          (CURRENT_PLAYER_OF(b) == BLACK && new_row == 7)) {
        Move mq = {row,
                   col,
                   new_row,
                   new_col,
                   BOARD_AT(b, row, col),
                   BOARD_AT(b, new_row, new_col),
                   QUEEN,
                   b->castling_rights,
                   ep_sq};
        Move mr = {row,
                   col,
                   new_row,
                   new_col,
                   BOARD_AT(b, row, col),
                   BOARD_AT(b, new_row, new_col),
                   ROOK,
                   b->castling_rights,
                   ep_sq};
        Move mb = {row,
                   col,
                   new_row,
                   new_col,
                   BOARD_AT(b, row, col),
                   BOARD_AT(b, new_row, new_col),
                   BISHOP,
                   b->castling_rights,
                   ep_sq};
        Move mn = {row,
                   col,
                   new_row,
                   new_col,
                   BOARD_AT(b, row, col),
                   BOARD_AT(b, new_row, new_col),
                   KNIGHT,
                   b->castling_rights,
                   ep_sq};
        if (!push_move(move_list, mq))
          return 0;
        if (!push_move(move_list, mr))
          return 0;
        if (!push_move(move_list, mb))
          return 0;
        if (!push_move(move_list, mn))
          return 0;
      } else {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(b, row, col),
                     BOARD_AT(b, new_row, new_col),
                     0,
                     b->castling_rights,
                     ep_sq};
        if (!push_move(move_list, move))
          return 0;
      }
    }
  }

  /* En-passant capture: if en_passant_sq is set and the pawn can capture there
   */
  if (ep_sq != -1) {
    int ep_row = ep_sq / 8;
    int ep_col = ep_sq % 8;
    if (ep_row == row + direction && abs(ep_col - col) == 1) {
      /* The captured pawn is on the same row as the moving pawn, at the target
       * column */
      int cap_row = row;
      int cap_col = ep_col;
      int captured_pawn = BOARD_AT(b, cap_row, cap_col);

      /* Check if there is an opponent's pawn to capture en-passant. */
      if (get_piece_type(captured_pawn) == PAWN &&
          get_piece_color(captured_pawn) != CURRENT_PLAYER_OF(b)) {
        /* This is a pseudo-legal en-passant capture. The captured piece is
         * stored in the move. */
        Move epmove = {row,
                       col,
                       ep_row,
                       ep_col,
                       BOARD_AT(b, row, col),
                       captured_pawn,
                       0,
                       b->castling_rights,
                       ep_sq};
        if (!push_move(move_list, epmove))
          return 0;
      }
    }
  }
#undef IS_EMPTY_AT
  return 1;
}

int generate_knight_moves_board(const Board *b, int row, int col,
                                MoveList *move_list) {
  int knight_moves[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
                            {1, -2},  {1, 2},  {2, -1},  {2, 1}};

  for (int i = 0; i < 8; i++) {
    int new_row = row + knight_moves[i][0];
    int new_col = col + knight_moves[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(b, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(b) == WHITE &&
                     is_black_piece(BOARD_AT(b, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(b) == BLACK &&
                     is_white_piece(BOARD_AT(b, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(b, row, col),
                     empty ? EMPTY : BOARD_AT(b, new_row, new_col),
                     0,
                     b->castling_rights,
                     b->en_passant_sq};
        if (!push_move(move_list, move))
          return 0;
      }
    }
  }
  return 1;
}

int generate_bishop_moves_board(const Board *b, int row, int col,
                                MoveList *move_list) {
  int directions[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

  for (int d = 0; d < 4; d++) {
    for (int i = 1; i < BOARD_SIZE; i++) {
      int new_row = row + directions[d][0] * i;
      int new_col = col + directions[d][1] * i;

      if (!is_valid_position(new_row, new_col))
        break;

      if (BOARD_AT(b, new_row, new_col) == EMPTY) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(b, row, col),
                     EMPTY,
                     0,
                     b->castling_rights,
                     b->en_passant_sq};
        if (!push_move(move_list, move))
          return 0;
      } else {
        if ((CURRENT_PLAYER_OF(b) == WHITE &&
             is_black_piece(BOARD_AT(b, new_row, new_col))) ||
            (CURRENT_PLAYER_OF(b) == BLACK &&
             is_white_piece(BOARD_AT(b, new_row, new_col)))) {
          Move move = {row,
                       col,
                       new_row,
                       new_col,
                       BOARD_AT(b, row, col),
                       BOARD_AT(b, new_row, new_col),
                       0,
                       b->castling_rights,
                       b->en_passant_sq};
          if (!push_move(move_list, move))
            return 0;
        }
        break;
      }
    }
  }
  return 1;
}

int generate_rook_moves_board(const Board *b, int row, int col,
                              MoveList *move_list) {
  int directions[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

  for (int d = 0; d < 4; d++) {
    for (int i = 1; i < BOARD_SIZE; i++) {
      int new_row = row + directions[d][0] * i;
      int new_col = col + directions[d][1] * i;

      if (!is_valid_position(new_row, new_col))
        break;

      if (BOARD_AT(b, new_row, new_col) == EMPTY) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(b, row, col),
                     EMPTY,
                     0,
                     b->castling_rights,
                     b->en_passant_sq};
        if (!push_move(move_list, move))
          return 0;
      } else {
        if ((CURRENT_PLAYER_OF(b) == WHITE &&
             is_black_piece(BOARD_AT(b, new_row, new_col))) ||
            (CURRENT_PLAYER_OF(b) == BLACK &&
             is_white_piece(BOARD_AT(b, new_row, new_col)))) {
          Move move = {row,
                       col,
                       new_row,
                       new_col,
                       BOARD_AT(b, row, col),
                       BOARD_AT(b, new_row, new_col),
                       0,
                       b->castling_rights,
                       b->en_passant_sq};
          if (!push_move(move_list, move))
            return 0;
        }
        break;
      }
    }
  }
  return 1;
}

int generate_queen_moves_board(const Board *b, int row, int col,
                               MoveList *move_list) {
  if (!generate_rook_moves_board(b, row, col, move_list))
    return 0;
  if (!generate_bishop_moves_board(b, row, col, move_list))
    return 0;
  return 1;
}

int generate_king_moves_board(const Board *b, int row, int col,
                              MoveList *move_list) {
  int king_moves[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
                          {0, 1},   {1, -1}, {1, 0},  {1, 1}};

  for (int i = 0; i < 8; i++) {
    int new_row = row + king_moves[i][0];
    int new_col = col + king_moves[i][1];

    if (is_valid_position(new_row, new_col)) {
      int empty = (BOARD_AT(b, new_row, new_col) == EMPTY);
      if (empty || ((CURRENT_PLAYER_OF(b) == WHITE &&
                     is_black_piece(BOARD_AT(b, new_row, new_col))) ||
                    (CURRENT_PLAYER_OF(b) == BLACK &&
                     is_white_piece(BOARD_AT(b, new_row, new_col))))) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(b, row, col),
                     empty ? EMPTY : BOARD_AT(b, new_row, new_col),
                     0,
                     b->castling_rights,
                     b->en_passant_sq};
        if (!push_move(move_list, move))
          return 0;
      }
    }
  }

  /* Castling: check that king/rook rights exist, path squares are empty and not
   * attacked */
  if (get_piece_type(BOARD_AT(b, row, col)) == KING) {
    if (CURRENT_PLAYER_OF(b) == WHITE) {
      /* White king at row 7 */
      if ((b->castling_rights & CASTLE_WHITE_KING) &&
          BOARD_AT(b, 7, 5) == EMPTY && BOARD_AT(b, 7, 6) == EMPTY) {
        if (!is_square_attacked_board(b, 7, 4, BLACK) &&
            !is_square_attacked_board(b, 7, 5, BLACK) &&
            !is_square_attacked_board(b, 7, 6, BLACK)) {
          Move kside = {7,
                        4,
                        7,
                        6,
                        BOARD_AT(b, 7, 4),
                        EMPTY,
                        0,
                        b->castling_rights,
                        b->en_passant_sq};
          if (!push_move(move_list, kside))
            return 0;
        }
      }
      if ((b->castling_rights & CASTLE_WHITE_QUEEN) &&
          BOARD_AT(b, 7, 1) == EMPTY && BOARD_AT(b, 7, 2) == EMPTY &&
          BOARD_AT(b, 7, 3) == EMPTY) {
        if (!is_square_attacked_board(b, 7, 4, BLACK) &&
            !is_square_attacked_board(b, 7, 3, BLACK) &&
            !is_square_attacked_board(b, 7, 2, BLACK)) {
          Move qside = {7,
                        4,
                        7,
                        2,
                        BOARD_AT(b, 7, 4),
                        EMPTY,
                        0,
                        b->castling_rights,
                        b->en_passant_sq};
          if (!push_move(move_list, qside))
            return 0;
        }
      }
    } else {
      if ((b->castling_rights & CASTLE_BLACK_KING) &&
          BOARD_AT(b, 0, 5) == EMPTY && BOARD_AT(b, 0, 6) == EMPTY) {
        if (!is_square_attacked_board(b, 0, 4, WHITE) &&
            !is_square_attacked_board(b, 0, 5, WHITE) &&
            !is_square_attacked_board(b, 0, 6, WHITE)) {
          Move kside = {0,
                        4,
                        0,
                        6,
                        BOARD_AT(b, 0, 4),
                        EMPTY,
                        0,
                        b->castling_rights,
                        b->en_passant_sq};
          if (!push_move(move_list, kside))
            return 0;
        }
      }
      if ((b->castling_rights & CASTLE_BLACK_QUEEN) &&
          BOARD_AT(b, 0, 1) == EMPTY && BOARD_AT(b, 0, 2) == EMPTY &&
          BOARD_AT(b, 0, 3) == EMPTY) {
        if (!is_square_attacked_board(b, 0, 4, WHITE) &&
            !is_square_attacked_board(b, 0, 3, WHITE) &&
            !is_square_attacked_board(b, 0, 2, WHITE)) {
          Move qside = {0,
                        4,
                        0,
                        2,
                        BOARD_AT(b, 0, 4),
                        EMPTY,
                        0,
                        b->castling_rights,
                        b->en_passant_sq};
          if (!push_move(move_list, qside))
            return 0;
        }
      }
    }
  }

  /* Finished generating king moves (including castling) */
  return 1;
}
