/**
 * @file notation.c
 * @brief Standard Algebraic Notation formatting for the move-history panel.
 */
#include "notation.h"
#include "board.h"
#include "moves.h"
#include <stdio.h>
#include <string.h>

void sq_to_algebraic(int square, char out[3]) {
    out[0] = (char)('a' + sq_file(square));
    out[1] = (char)('1' + sq_rank(square));
    out[2] = '\0';
}

static char piece_letter(PieceKind kind) {
    switch (kind) {
    case KNIGHT: return 'N';
    case BISHOP: return 'B';
    case ROOK:   return 'R';
    case QUEEN:  return 'Q';
    case KING:   return 'K';
    default:     return '?';
    }
}

static char promotion_letter(PieceKind kind) {
    return piece_letter(kind);
}

static bool move_is_capture(const Board *board, Move move) {
    if (move.is_en_passant) {
        return true;
    }
    return !piece_is_empty(board_piece_at(board, move.to));
}

// When two pieces of the same kind can reach the same square, SAN adds
// a file, rank, or both from the departure square to disambiguate.
static void append_disambiguation(char *buf, int *len, const Board *board, Move move) {
    Piece mover = board_piece_at(board, move.from);
    MoveList legal;
    board_generate_legal_moves(board, &legal);

    int candidates[8];
    int count = 0;
    for (int i = 0; i < legal.count; i++) {
        Move candidate = legal.items[i];
        if (candidate.to != move.to) {
            continue;
        }
        Piece p = board_piece_at(board, candidate.from);
        if (p.kind != mover.kind) {
            continue;
        }
        candidates[count++] = candidate.from;
    }

    if (count <= 1) {
        return;
    }

    int move_file = sq_file(move.from);
    int move_rank = sq_rank(move.from);
    bool file_unique = true;
    bool rank_unique = true;

    for (int i = 0; i < count; i++) {
        if (candidates[i] == move.from) {
            continue;
        }
        if (sq_file(candidates[i]) == move_file) {
            file_unique = false;
        }
        if (sq_rank(candidates[i]) == move_rank) {
            rank_unique = false;
        }
    }

    if (file_unique) {
        buf[(*len)++] = (char)('a' + move_file);
    } else if (rank_unique) {
        buf[(*len)++] = (char)('1' + move_rank);
    } else {
        buf[(*len)++] = (char)('a' + move_file);
        buf[(*len)++] = (char)('1' + move_rank);
    }
    buf[*len] = '\0';
}

static void append_suffix(char *buf, int *len, GameResult result_after) {
    if (result_after == GAME_CHECKMATE) {
        buf[(*len)++] = '#';
    } else if (result_after == GAME_CHECK) {
        buf[(*len)++] = '+';
    }
    buf[*len] = '\0';
}

void notation_format_san(const Board *board, Move move, GameResult result_after,
                         char *out, int out_size) {
    char buf[SAN_MAX_LEN] = {0};
    int len = 0;
    char dest[3];
    sq_to_algebraic(move.to, dest);

    if (move.is_castle) {
        const char *castle = move.to > move.from ? "O-O" : "O-O-O";
        snprintf(buf, sizeof(buf), "%s", castle);
        len = (int)strlen(buf);
        append_suffix(buf, &len, result_after);
        snprintf(out, out_size, "%s", buf);
        return;
    }

    Piece mover = board_piece_at(board, move.from);
    bool capture = move_is_capture(board, move);

    if (mover.kind == PAWN) {
        if (capture) {
            buf[len++] = (char)('a' + sq_file(move.from));
            buf[len++] = 'x';
        }
        strcpy(buf + len, dest);
        len = (int)strlen(buf);
    } else {
        buf[len++] = piece_letter(mover.kind);
        append_disambiguation(buf, &len, board, move);
        if (capture) {
            buf[len++] = 'x';
        }
        strcpy(buf + len, dest);
        len = (int)strlen(buf);
    }

    if (move.promotion != PIECE_NONE) {
        buf[len++] = '=';
        buf[len++] = promotion_letter(move.promotion);
    }

    append_suffix(buf, &len, result_after);
    snprintf(out, out_size, "%s", buf);
}
