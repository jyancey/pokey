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

/* Safe append to MoveList with simple bounds checking.
 * Returns 1 on success, 0 if the list is full (overflow). */
/* Ensure capacity and append. Returns 1 on success, 0 on allocation failure */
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

static int push_move(MoveList *mlist, Move move) {
  if (!ensure_capacity(mlist)) {
    return 0;
  }
  mlist->moves[mlist->count++] = move;
  return 1;
}

void move_list_init(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
}

void move_list_free(MoveList *mlist) {
  if (!mlist) {
    return;
  }
  free(mlist->moves);
  mlist->moves = NULL;
  mlist->count = 0;
  mlist->capacity = 0;
}

/* Helper to access piece at row/col on a Board */
static inline int BOARD_AT(const Board *board, int row, int col) {
  return board->squares[row][col];
}

/* Board-aware helpers for common predicates */
static inline int CURRENT_PLAYER_OF(const Board *board) {
  return board->current_player;
}

/* Forward declaration for helper used below */
static int filter_pseudo_legal_moves(const Board *board, MoveList *pseudo,
                                     MoveList *move_list);
static int generate_pawn_forward_moves_board(const Board *board, int row,
                                             int col, MoveList *move_list,
                                             int direction, int start_row,
                                             int ep_sq);
static int generate_castling_moves_board(const Board *board, int row, int col,
                                         MoveList *move_list);

/* Board-aware full move generation: generate all legal moves for side to move
 * represented by the Board 'b'. This first creates pseudo-legal moves using
 * the board-aware piece generators and then filters by simulating each move on
 * a Board copy and checking king safety.
 */
int generate_moves_board(const Board *board, MoveList *move_list) {
  /* First generate all pseudo-legal moves into a temporary list. */
  MoveList pseudo;
  move_list_init(&pseudo);

  for (int row = 0; row < BOARD_SIZE; row++) {
    for (int col = 0; col < BOARD_SIZE; col++) {
      int piece = BOARD_AT(board, row, col);
      if (piece != EMPTY &&
          ((CURRENT_PLAYER_OF(board) == WHITE && is_white_piece(piece)) ||
           (CURRENT_PLAYER_OF(board) == BLACK && is_black_piece(piece)))) {
        switch (get_piece_type(piece)) {
        case PAWN:
          if (!generate_pawn_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case KNIGHT:
          if (!generate_knight_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case BISHOP:
          if (!generate_bishop_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case ROOK:
          if (!generate_rook_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case QUEEN:
          if (!generate_queen_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        case KING:
          if (!generate_king_moves_board(board, row, col, &pseudo)) {
            move_list_free(&pseudo);
            return 0;
          }
          break;
        default:
          break;
        }
      }
    }
  }

  /* Now filter pseudo-legal moves into legal moves. */
  if (!filter_pseudo_legal_moves(board, &pseudo, move_list)) {
    move_list_free(&pseudo);
    return 0;
  }
  move_list_free(&pseudo);
  return 1;
}

/* Filter pseudo-legal moves by simulating them and checking king safety. */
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

/* Backwards-compatible wrapper: operate on the active/global board using the
 * original API. These wrapper implementations forward to the Board-aware
 * versions by creating a temporary Board from globals. */
int generate_moves(MoveList *move_list) {
  Board tmp;
  board_from_globals(&tmp);
  return generate_moves_board(&tmp, move_list);
}

/* Board-aware pawn moves */
int generate_pawn_moves_board(const Board *board, int row, int col,
                              MoveList *move_list) {
  int direction = (CURRENT_PLAYER_OF(board) == WHITE) ? -1 : 1;
  int start_row = (CURRENT_PLAYER_OF(board) == WHITE) ? PAWN_START_ROW_WHITE
                                                      : PAWN_START_ROW_BLACK;

  /* local helpers */
#define IS_EMPTY_AT(r, c) (BOARD_AT(board, (r), (c)) == EMPTY)
  int ep_sq = board->en_passant_sq;

  if (!generate_pawn_forward_moves_board(board, row, col, move_list, direction,
                                         start_row, ep_sq)) {
    return 0;
  }

  /* Capture diagonally */
  int capture_dirs[2] = {-1, 1};
  for (int i = 0; i < 2; i++) {
    int new_row = row + direction;
    int new_col = col + capture_dirs[i];

    if (is_valid_position(new_row, new_col) && !IS_EMPTY_AT(new_row, new_col) &&
        ((CURRENT_PLAYER_OF(board) == WHITE &&
          is_black_piece(BOARD_AT(board, new_row, new_col))) ||
         (CURRENT_PLAYER_OF(board) == BLACK &&
          is_white_piece(BOARD_AT(board, new_row, new_col))))) {
      /* If capture leads to last rank, generate promotion captures */
      if ((CURRENT_PLAYER_OF(board) == WHITE && new_row == 0) ||
          (CURRENT_PLAYER_OF(board) == BLACK && new_row == BOARD_SIZE - 1)) {
        Move promo_q = {row,
                        col,
                        new_row,
                        new_col,
                        BOARD_AT(board, row, col),
                        BOARD_AT(board, new_row, new_col),
                        QUEEN,
                        board->castling_rights,
                        ep_sq};
        Move promo_r = {row,
                        col,
                        new_row,
                        new_col,
                        BOARD_AT(board, row, col),
                        BOARD_AT(board, new_row, new_col),
                        ROOK,
                        board->castling_rights,
                        ep_sq};
        Move promo_b = {row,
                        col,
                        new_row,
                        new_col,
                        BOARD_AT(board, row, col),
                        BOARD_AT(board, new_row, new_col),
                        BISHOP,
                        board->castling_rights,
                        ep_sq};
        Move promo_n = {row,
                        col,
                        new_row,
                        new_col,
                        BOARD_AT(board, row, col),
                        BOARD_AT(board, new_row, new_col),
                        KNIGHT,
                        board->castling_rights,
                        ep_sq};
        if (!push_move(move_list, promo_q)) {
          return 0;
        }
        if (!push_move(move_list, promo_r)) {
          return 0;
        }
        if (!push_move(move_list, promo_b)) {
          return 0;
        }
        if (!push_move(move_list, promo_n)) {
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

  /* En-passant capture: if en_passant_sq is set and the pawn can capture there
   */
  if (ep_sq != -1) {
    int ep_row = ep_sq / BOARD_SIZE;
    int ep_col = ep_sq % BOARD_SIZE;
    if (ep_row == row + direction && abs(ep_col - col) == 1) {
      /* The captured pawn is on the same row as the moving pawn, at the target
       * column */
      int cap_row = row;
      int cap_col = ep_col;
      int captured_pawn = BOARD_AT(board, cap_row, cap_col);

      /* Check if there is an opponent's pawn to capture en-passant. */
      if (get_piece_type(captured_pawn) == PAWN &&
          get_piece_color(captured_pawn) != CURRENT_PLAYER_OF(board)) {
        /* This is a pseudo-legal en-passant capture. The captured piece is
         * stored in the move. */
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
  }
#undef IS_EMPTY_AT
  return 1;
}

static int generate_pawn_forward_moves_board(const Board *board, int row,
                                             int col, MoveList *move_list,
                                             int direction, int start_row,
                                             int ep_sq) {
  /* Move forward one square */
  if (is_valid_position(row + direction, col) &&
      BOARD_AT(board, row + direction, col) == EMPTY) {
    int to_row = row + direction;
    /* Promotion on reaching last rank */
    if ((CURRENT_PLAYER_OF(board) == WHITE && to_row == 0) ||
        (CURRENT_PLAYER_OF(board) == BLACK && to_row == BOARD_SIZE - 1)) {
      /* generate promotion moves: Q, R, B, N */
      Move promo_q = {row,
                      col,
                      to_row,
                      col,
                      BOARD_AT(board, row, col),
                      EMPTY,
                      QUEEN,
                      board->castling_rights,
                      ep_sq};
      Move promo_r = {row,
                      col,
                      to_row,
                      col,
                      BOARD_AT(board, row, col),
                      EMPTY,
                      ROOK,
                      board->castling_rights,
                      ep_sq};
      Move promo_b = {row,
                      col,
                      to_row,
                      col,
                      BOARD_AT(board, row, col),
                      EMPTY,
                      BISHOP,
                      board->castling_rights,
                      ep_sq};
      Move promo_n = {row,
                      col,
                      to_row,
                      col,
                      BOARD_AT(board, row, col),
                      EMPTY,
                      KNIGHT,
                      board->castling_rights,
                      ep_sq};
      if (!push_move(move_list, promo_q)) {
        return 0;
      }
      if (!push_move(move_list, promo_r)) {
        return 0;
      }
      if (!push_move(move_list, promo_b)) {
        return 0;
      }
      if (!push_move(move_list, promo_n)) {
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

int generate_knight_moves_board(const Board *board, int row, int col,
                                MoveList *move_list) {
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

int generate_bishop_moves_board(const Board *board, int row, int col,
                                MoveList *move_list) {
  int directions[DIR_COUNT_4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

  for (int dir = 0; dir < DIR_COUNT_4; dir++) {
    for (int i = 1; i < BOARD_SIZE; i++) {
      int new_row = row + (directions[dir][0] * i);
      int new_col = col + (directions[dir][1] * i);

      if (!is_valid_position(new_row, new_col)) {
        break;
      }

      if (BOARD_AT(board, new_row, new_col) == EMPTY) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     EMPTY,
                     0,
                     board->castling_rights,
                     board->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      } else {
        if ((CURRENT_PLAYER_OF(board) == WHITE &&
             is_black_piece(BOARD_AT(board, new_row, new_col))) ||
            (CURRENT_PLAYER_OF(board) == BLACK &&
             is_white_piece(BOARD_AT(board, new_row, new_col)))) {
          Move move = {row,
                       col,
                       new_row,
                       new_col,
                       BOARD_AT(board, row, col),
                       BOARD_AT(board, new_row, new_col),
                       0,
                       board->castling_rights,
                       board->en_passant_sq};
          if (!push_move(move_list, move)) {
            return 0;
          }
        }
        break;
      }
    }
  }
  return 1;
}

int generate_rook_moves_board(const Board *board, int row, int col,
                              MoveList *move_list) {
  int directions_rook[DIR_COUNT_4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

  for (int dir = 0; dir < DIR_COUNT_4; dir++) {
    for (int i = 1; i < BOARD_SIZE; i++) {
      int new_row = row + (directions_rook[dir][0] * i);
      int new_col = col + (directions_rook[dir][1] * i);

      if (!is_valid_position(new_row, new_col)) {
        break;
      }

      if (BOARD_AT(board, new_row, new_col) == EMPTY) {
        Move move = {row,
                     col,
                     new_row,
                     new_col,
                     BOARD_AT(board, row, col),
                     EMPTY,
                     0,
                     board->castling_rights,
                     board->en_passant_sq};
        if (!push_move(move_list, move)) {
          return 0;
        }
      } else {
        if ((CURRENT_PLAYER_OF(board) == WHITE &&
             is_black_piece(BOARD_AT(board, new_row, new_col))) ||
            (CURRENT_PLAYER_OF(board) == BLACK &&
             is_white_piece(BOARD_AT(board, new_row, new_col)))) {
          Move move = {row,
                       col,
                       new_row,
                       new_col,
                       BOARD_AT(board, row, col),
                       BOARD_AT(board, new_row, new_col),
                       0,
                       board->castling_rights,
                       board->en_passant_sq};
          if (!push_move(move_list, move)) {
            return 0;
          }
        }
        break;
      }
    }
  }
  return 1;
}

int generate_queen_moves_board(const Board *board, int row, int col,
                               MoveList *move_list) {
  if (!generate_rook_moves_board(board, row, col, move_list)) {
    return 0;
  }
  if (!generate_bishop_moves_board(board, row, col, move_list)) {
    return 0;
  }
  return 1;
}

int generate_king_moves_board(const Board *board, int row, int col,
                              MoveList *move_list) {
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

  /* Castling: check that king/rook rights exist, path squares are empty and not
   * attacked */
  if (get_piece_type(BOARD_AT(board, row, col)) == KING) {
    if (!generate_castling_moves_board(board, row, col, move_list)) {
      return 0;
    }
  }

  /* Finished generating king moves (including castling) */
  return 1;
}

static int generate_castling_moves_board(const Board *board, int row, int col,
                                         MoveList *move_list) {
  int white_back = BOARD_SIZE - 1;
  int black_back = 0;
  if (CURRENT_PLAYER_OF(board) == WHITE) {
    /* White king at back rank */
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
  } else {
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
  }
  return 1;
}
