/**
 * @file moves.c
 * @brief Pseudo-legal and legal move generation, attack detection.
 */
#include "moves.h"
#include "board.h"
#include "game.h"

static void move_list_add(MoveList *list, Move move) {
    if (list->count < MAX_MOVES) {
        list->items[list->count++] = move;
    }
}

static Move move_make(int from, int to, PieceKind promotion, bool is_castle, bool is_en_passant) {
    Move m = {from, to, promotion, is_castle, is_en_passant};
    return m;
}


static const int KNIGHT_OFFSETS[8][2] = {
    {1, 2}, {2, 1}, {2, -1}, {1, -2},
    {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
};

static const int BISHOP_DIRS[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
static const int ROOK_DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

static bool ray_attacks_square(const Board *board, int from_file, int from_rank,
                               int df, int dr, int target_file, int target_rank) {
    int file = from_file + df;
    int rank = from_rank + dr;

    while (sq_on_board(file, rank)) {
        if (file == target_file && rank == target_rank) {
            return true;
        }
        if (!piece_is_empty(board_piece_at(board, rank * 8 + file))) {
            return false;
        }
        file += df;
        rank += dr;
    }
    return false;
}

static bool pawn_attacks_square(int from_sq, int target_sq, ChessColor color) {
    int from_file = sq_file(from_sq);
    int from_rank = sq_rank(from_sq);
    int target_file = sq_file(target_sq);
    int target_rank = sq_rank(target_sq);
    int dir = color == COLOR_WHITE ? 1 : -1;

    return target_rank == from_rank + dir &&
           (target_file == from_file - 1 || target_file == from_file + 1);
}

static bool piece_attacks_square(const Board *board, int from_sq, int target_sq) {
    Piece attacker = board_piece_at(board, from_sq);
    if (piece_is_empty(attacker)) {
        return false;
    }

    int from_file = sq_file(from_sq);
    int from_rank = sq_rank(from_sq);
    int target_file = sq_file(target_sq);
    int target_rank = sq_rank(target_sq);
    int df = target_file - from_file;
    int dr = target_rank - from_rank;

    switch (attacker.kind) {
    case PAWN:
        return pawn_attacks_square(from_sq, target_sq, attacker.color);
    case KNIGHT:
        for (int i = 0; i < 8; i++) {
            if (df == KNIGHT_OFFSETS[i][0] && dr == KNIGHT_OFFSETS[i][1]) {
                return true;
            }
        }
        return false;
    case BISHOP:
        if (df == 0 || dr == 0 || (df < 0 ? -df : df) != (dr < 0 ? -dr : dr)) {
            return false;
        }
        return ray_attacks_square(board, from_file, from_rank,
                                  df < 0 ? -1 : 1, dr < 0 ? -1 : 1,
                                  target_file, target_rank);
    case ROOK:
        if (df != 0 && dr != 0) {
            return false;
        }
        return ray_attacks_square(board, from_file, from_rank,
                                  df == 0 ? 0 : (df < 0 ? -1 : 1),
                                  dr == 0 ? 0 : (dr < 0 ? -1 : 1),
                                  target_file, target_rank);
    case QUEEN:
        if (df == 0 || dr == 0 || (df < 0 ? -df : df) == (dr < 0 ? -dr : dr)) {
            return ray_attacks_square(board, from_file, from_rank,
                                      df == 0 ? 0 : (df < 0 ? -1 : 1),
                                      dr == 0 ? 0 : (dr < 0 ? -1 : 1),
                                      target_file, target_rank);
        }
        return false;
    case KING:
        return (df >= -1 && df <= 1) && (dr >= -1 && dr <= 1) && (df != 0 || dr != 0);
    default:
        return false;
    }
}

bool board_square_attacked(const Board *board, int square, ChessColor by_color) {
    for (int sq = 0; sq < 64; sq++) {
        Piece p = board_piece_at(board, sq);
        if (!piece_is_empty(p) && p.color == by_color && piece_attacks_square(board, sq, square)) {
            return true;
        }
    }
    return false;
}

bool board_in_check(const Board *board, ChessColor color) {
    int king_sq = board_find_king(board, color);
    if (king_sq < 0) {
        return false;
    }
    return board_square_attacked(board, king_sq, color_opposite(color));
}

static void add_slider_moves(const Board *board, MoveList *out, int from_sq,
                             const int dirs[][2], int dir_count, ChessColor color) {
    int from_file = sq_file(from_sq);
    int from_rank = sq_rank(from_sq);

    for (int d = 0; d < dir_count; d++) {
        int file = from_file + dirs[d][0];
        int rank = from_rank + dirs[d][1];

        while (sq_on_board(file, rank)) {
            int to_sq = rank * 8 + file;
            Piece target = board_piece_at(board, to_sq);

            if (piece_is_empty(target)) {
                move_list_add(out, move_make(from_sq, to_sq, PIECE_NONE, false, false));
            } else {
                if (target.color != color) {
                    move_list_add(out, move_make(from_sq, to_sq, PIECE_NONE, false, false));
                }
                break;
            }

            file += dirs[d][0];
            rank += dirs[d][1];
        }
    }
}

static void add_promotions(MoveList *out, int from, int to) {
    move_list_add(out, move_make(from, to, QUEEN, false, false));
    move_list_add(out, move_make(from, to, ROOK, false, false));
    move_list_add(out, move_make(from, to, BISHOP, false, false));
    move_list_add(out, move_make(from, to, KNIGHT, false, false));
}

static void add_pawn_moves(const Board *board, MoveList *out, int from_sq, ChessColor color) {
    int file = sq_file(from_sq);
    int rank = sq_rank(from_sq);
    int dir = color == COLOR_WHITE ? 1 : -1;
    int start_rank = color == COLOR_WHITE ? 1 : 6;
    int promo_rank = color == COLOR_WHITE ? 7 : 0;

    int one_step = (rank + dir) * 8 + file;
    if (sq_on_board(file, rank + dir) && piece_is_empty(board_piece_at(board, one_step))) {
        if (rank + dir == promo_rank) {
            add_promotions(out, from_sq, one_step);
        } else {
            move_list_add(out, move_make(from_sq, one_step, PIECE_NONE, false, false));

            if (rank == start_rank) {
                int two_step = (rank + 2 * dir) * 8 + file;
                if (piece_is_empty(board_piece_at(board, two_step))) {
                    move_list_add(out, move_make(from_sq, two_step, PIECE_NONE, false, false));
                }
            }
        }
    }

    for (int df = -1; df <= 1; df += 2) {
        int cap_file = file + df;
        int cap_rank = rank + dir;
        if (!sq_on_board(cap_file, cap_rank)) {
            continue;
        }

        int cap_sq = cap_rank * 8 + cap_file;
        Piece target = board_piece_at(board, cap_sq);
        bool is_en_passant = cap_sq == board->en_passant_square;

        if ((!piece_is_empty(target) && target.color != color) || is_en_passant) {
            if (cap_rank == promo_rank) {
                add_promotions(out, from_sq, cap_sq);
            } else {
                move_list_add(out, move_make(from_sq, cap_sq, PIECE_NONE, false, is_en_passant));
            }
        }
    }
}

static void add_king_moves(const Board *board, MoveList *out, int from_sq, ChessColor color) {
    int file = sq_file(from_sq);
    int rank = sq_rank(from_sq);

    for (int dr = -1; dr <= 1; dr++) {
        for (int df = -1; df <= 1; df++) {
            if (df == 0 && dr == 0) {
                continue;
            }
            int nf = file + df;
            int nr = rank + dr;
            if (!sq_on_board(nf, nr)) {
                continue;
            }
            int to_sq = nr * 8 + nf;
            Piece target = board_piece_at(board, to_sq);
            if (piece_is_empty(target) || target.color != color) {
                move_list_add(out, move_make(from_sq, to_sq, PIECE_NONE, false, false));
            }
        }
    }

    if (game_can_castle(board, color, true)) {
        int to_sq = color == COLOR_WHITE ? 6 : 62;
        move_list_add(out, move_make(from_sq, to_sq, PIECE_NONE, true, false));
    }
    if (game_can_castle(board, color, false)) {
        int to_sq = color == COLOR_WHITE ? 2 : 58;
        move_list_add(out, move_make(from_sq, to_sq, PIECE_NONE, true, false));
    }
}

void board_generate_pseudo_legal_moves(const Board *board, MoveList *out) {
    out->count = 0;
    ChessColor side = board->side_to_move;

    for (int sq = 0; sq < 64; sq++) {
        Piece p = board_piece_at(board, sq);
        if (piece_is_empty(p) || p.color != side) {
            continue;
        }

        switch (p.kind) {
        case PAWN:
            add_pawn_moves(board, out, sq, side);
            break;
        case KNIGHT:
            for (int i = 0; i < 8; i++) {
                int nf = sq_file(sq) + KNIGHT_OFFSETS[i][0];
                int nr = sq_rank(sq) + KNIGHT_OFFSETS[i][1];
                if (!sq_on_board(nf, nr)) {
                    continue;
                }
                int to_sq = nr * 8 + nf;
                Piece target = board_piece_at(board, to_sq);
                if (piece_is_empty(target) || target.color != side) {
                    move_list_add(out, move_make(sq, to_sq, PIECE_NONE, false, false));
                }
            }
            break;
        case BISHOP:
            add_slider_moves(board, out, sq, BISHOP_DIRS, 4, side);
            break;
        case ROOK:
            add_slider_moves(board, out, sq, ROOK_DIRS, 4, side);
            break;
        case QUEEN:
            add_slider_moves(board, out, sq, BISHOP_DIRS, 4, side);
            add_slider_moves(board, out, sq, ROOK_DIRS, 4, side);
            break;
        case KING:
            add_king_moves(board, out, sq, side);
            break;
        default:
            break;
        }
    }
}

static bool move_leaves_king_in_check(const Board *board, Move move) {
    /* Simulate on a copy — game_apply_move_raw skips legality and history. */
    Board copy;
    board_copy(&copy, board);
    Game temp;
    temp.board = copy;
    temp.last_from = -1;
    temp.last_to = -1;
    temp.result = GAME_PLAYING;

    if (!game_apply_move_raw(&temp, move)) {
        return true;
    }
    return board_in_check(&temp.board, board->side_to_move);
}

bool board_move_is_legal(const Board *board, Move move) {
    MoveList pseudo;
    board_generate_pseudo_legal_moves(board, &pseudo);

    for (int i = 0; i < pseudo.count; i++) {
        Move candidate = pseudo.items[i];
        if (candidate.from != move.from || candidate.to != move.to) {
            continue;
        }
        if (candidate.promotion != PIECE_NONE || move.promotion != PIECE_NONE) {
            if (candidate.promotion != move.promotion) {
                continue;
            }
        }
        if (candidate.is_castle != move.is_castle || candidate.is_en_passant != move.is_en_passant) {
            continue;
        }
        return !move_leaves_king_in_check(board, move);
    }
    return false;
}

void board_generate_legal_moves(const Board *board, MoveList *out) {
    MoveList pseudo;
    board_generate_pseudo_legal_moves(board, &pseudo);
    out->count = 0;

    for (int i = 0; i < pseudo.count; i++) {
        Move move = pseudo.items[i];
        if (!move_leaves_king_in_check(board, move)) {
            move_list_add(out, move);
        }
    }
}
