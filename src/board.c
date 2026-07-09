/**
 * @file board.c
 * @brief Board state and square indexing helpers.
 */
#include "board.h"
#include "moves.h"
#include <stdio.h>
#include <string.h>

void board_reset_starting(Board *board) {
    for (int i = 0; i < 64; i++) {
        board->squares[i] = piece_make(PIECE_NONE, COLOR_WHITE);
    }

    // White back rank on rank 1 (squares 0-7), pawns on rank 2.
    const PieceKind white_back[8] = {
        ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK
    };
    for (int file = 0; file < 8; file++) {
        board_set_piece(board, file, piece_make(white_back[file], COLOR_WHITE));
        board_set_piece(board, 8 + file, piece_make(PAWN, COLOR_WHITE));
        board_set_piece(board, 48 + file, piece_make(PAWN, COLOR_BLACK));
        board_set_piece(board, 56 + file, piece_make(white_back[file], COLOR_BLACK));
    }

    board->side_to_move = COLOR_WHITE;
    board->white_can_castle_k = true;
    board->white_can_castle_q = true;
    board->black_can_castle_k = true;
    board->black_can_castle_q = true;
    board->en_passant_square = -1;
    board->halfmove_clock = 0;
    board->fullmove_number = 1;
}

void board_copy(Board *dst, const Board *src) {
    *dst = *src;
}

int sq_file(int square) {
    return square % 8;
}

int sq_rank(int square) {
    return square / 8;
}

bool sq_on_board(int file, int rank) {
    return file >= 0 && file < 8 && rank >= 0 && rank < 8;
}

bool sq_is_light(int square) {
    return (sq_file(square) + sq_rank(square)) % 2 == 1;
}

Piece board_piece_at(const Board *board, int square) {
    return board->squares[square];
}

void board_set_piece(Board *board, int square, Piece piece) {
    board->squares[square] = piece;
}

int board_find_king(const Board *board, ChessColor color) {
    for (int sq = 0; sq < 64; sq++) {
        Piece p = board->squares[sq];
        if (p.kind == KING && p.color == color) {
            return sq;
        }
    }
    return -1;
}

uint64_t board_hash(const Board *board) {
    uint64_t h = 1469598103934665603ULL;
    for (int sq = 0; sq < 64; sq++) {
        Piece p = board->squares[sq];
        h ^= (uint64_t)(sq + 1) * 0x9e3779b97f4a7c15ULL;
        h ^= (uint64_t)p.kind * 0xbf58476d1ce4e5b9ULL;
        h ^= (uint64_t)p.color * 0x94d049bb133111ebULL;
        h *= 0xff51afd7ed558ccdULL;
    }
    h ^= (uint64_t)board->side_to_move << 1;
    h ^= (uint64_t)(board->en_passant_square + 2) << 3;
    h ^= board->white_can_castle_k ? 0x1000ULL : 0ULL;
    h ^= board->white_can_castle_q ? 0x2000ULL : 0ULL;
    h ^= board->black_can_castle_k ? 0x4000ULL : 0ULL;
    h ^= board->black_can_castle_q ? 0x8000ULL : 0ULL;
    return h;
}

static char piece_fen_char(Piece piece) {
    if (piece_is_empty(piece)) {
        return '\0';
    }
    const char *symbols = "pnbrqkPNBRQK";
    int idx = piece.kind - 1;
    if (piece.color == COLOR_BLACK) {
        return symbols[idx];
    }
    return symbols[idx + 6];
}

bool board_to_fen(const Board *board, char *out, size_t out_size) {
    if (!out || out_size < 32) {
        return false;
    }

    char *p = out;
    size_t remaining = out_size;

    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            Piece piece = board_piece_at(board, rank * 8 + file);
            if (piece_is_empty(piece)) {
                empty++;
            } else {
                if (empty > 0) {
                    int n = snprintf(p, remaining, "%d", empty);
                    if (n < 0 || (size_t)n >= remaining) return false;
                    p += n;
                    remaining -= (size_t)n;
                    empty = 0;
                }
                if (remaining < 2) return false;
                *p++ = piece_fen_char(piece);
                remaining--;
            }
        }
        if (empty > 0) {
            int n = snprintf(p, remaining, "%d", empty);
            if (n < 0 || (size_t)n >= remaining) return false;
            p += n;
            remaining -= (size_t)n;
        }
        if (rank > 0) {
            if (remaining < 2) return false;
            *p++ = '/';
            remaining--;
        }
    }

    int n = snprintf(p, remaining, " %c ", board->side_to_move == COLOR_WHITE ? 'w' : 'b');
    if (n < 0 || (size_t)n >= remaining) return false;
    p += n;
    remaining -= (size_t)n;

    bool any_castle = false;
    if (board->white_can_castle_k) { if (remaining < 2) return false; *p++ = 'K'; remaining--; any_castle = true; }
    if (board->white_can_castle_q) { if (remaining < 2) return false; *p++ = 'Q'; remaining--; any_castle = true; }
    if (board->black_can_castle_k) { if (remaining < 2) return false; *p++ = 'k'; remaining--; any_castle = true; }
    if (board->black_can_castle_q) { if (remaining < 2) return false; *p++ = 'q'; remaining--; any_castle = true; }
    if (!any_castle) {
        if (remaining < 2) return false;
        *p++ = '-';
        remaining--;
    }

    if (board->en_passant_square >= 0) {
        int file = sq_file(board->en_passant_square);
        int rank = sq_rank(board->en_passant_square);
        n = snprintf(p, remaining, " %c%c", 'a' + file, '1' + rank);
    } else {
        n = snprintf(p, remaining, " -");
    }
    if (n < 0 || (size_t)n >= remaining) return false;
    p += n;
    remaining -= (size_t)n;

    n = snprintf(p, remaining, " %d %d", board->halfmove_clock, board->fullmove_number);
    if (n < 0 || (size_t)n >= remaining) return false;
    return true;
}

static int square_from_uci_coords(char file_c, char rank_c) {
    int file = file_c - 'a';
    int rank = rank_c - '1';
    if (!sq_on_board(file, rank)) {
        return -1;
    }
    return rank * 8 + file;
}

bool board_move_from_uci(const Board *board, const char *uci, Move *out) {
    if (!uci || strlen(uci) < 4) {
        return false;
    }

    int from = square_from_uci_coords(uci[0], uci[1]);
    int to = square_from_uci_coords(uci[2], uci[3]);
    if (from < 0 || to < 0) {
        return false;
    }

    PieceKind promo = PIECE_NONE;
    if (uci[4] != '\0') {
        switch (uci[4]) {
        case 'q': promo = QUEEN; break;
        case 'r': promo = ROOK; break;
        case 'b': promo = BISHOP; break;
        case 'n': promo = KNIGHT; break;
        default: return false;
        }
    }

    MoveList legal;
    board_generate_legal_moves(board, &legal);
    for (int i = 0; i < legal.count; i++) {
        Move m = legal.items[i];
        if (m.from != from || m.to != to) {
            continue;
        }
        if (promo != PIECE_NONE && m.promotion != promo) {
            continue;
        }
        if (promo == PIECE_NONE && m.promotion != PIECE_NONE) {
            continue;
        }
        *out = m;
        return true;
    }
    return false;
}
