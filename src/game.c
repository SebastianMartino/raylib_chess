/**
 * @file game.c
 * @brief Move application, castling/en passant updates, game result, SAN history.
 */
#include "game.h"
#include "board.h"
#include "moves.h"
#include "notation.h"
#include "sound.h"
#include <stdio.h>

static void game_record_position(Game *game) {
    if (game->position_count < MAX_POSITION_HISTORY) {
        game->position_hashes[game->position_count++] = board_hash(&game->board);
    }
}

static int game_count_position(const Game *game, uint64_t hash) {
    int count = 0;
    for (int i = 0; i < game->position_count; i++) {
        if (game->position_hashes[i] == hash) {
            count++;
        }
    }
    return count;
}

static bool board_insufficient_material(const Board *board) {
    bool white_pawn = false, black_pawn = false;
    bool white_rook = false, black_rook = false;
    bool white_queen = false, black_queen = false;
    int white_minors = 0, black_minors = 0;

    for (int sq = 0; sq < 64; sq++) {
        Piece p = board_piece_at(board, sq);
        if (piece_is_empty(p)) {
            continue;
        }
        if (p.kind == PAWN) {
            if (p.color == COLOR_WHITE) white_pawn = true;
            else black_pawn = true;
        } else if (p.kind == ROOK) {
            if (p.color == COLOR_WHITE) white_rook = true;
            else black_rook = true;
        } else if (p.kind == QUEEN) {
            if (p.color == COLOR_WHITE) white_queen = true;
            else black_queen = true;
        } else if (p.kind == KNIGHT || p.kind == BISHOP) {
            if (p.color == COLOR_WHITE) white_minors++;
            else black_minors++;
        }
    }

    if (white_pawn || black_pawn || white_rook || black_rook || white_queen || black_queen) {
        return false;
    }
    if (white_minors == 0 && black_minors == 0) {
        return true;
    }
    if (white_minors <= 1 && black_minors == 0) {
        return true;
    }
    if (black_minors <= 1 && white_minors == 0) {
        return true;
    }
    return false;
}

static bool game_is_draw(const Game *game) {
    const Board *board = &game->board;

    if (board->halfmove_clock >= 100) {
        return true;
    }
    if (board_insufficient_material(board)) {
        return true;
    }
    if (game_count_position(game, board_hash(board)) >= 3) {
        return true;
    }
    return false;
}

void game_reset(Game *game) {
    board_reset_starting(&game->board);
    game->result = GAME_PLAYING;
    game->last_from = -1;
    game->last_to = -1;
    game->history_count = 0;
    game->position_count = 0;
    game_record_position(game);
    sound_play(SFX_GAME_START);
}

bool game_can_castle(const Board *board, ChessColor color, bool kingside) {
    if (board_in_check(board, color)) {
        return false;
    }

    bool can_k = color == COLOR_WHITE ? board->white_can_castle_k : board->black_can_castle_k;
    bool can_q = color == COLOR_WHITE ? board->white_can_castle_q : board->black_can_castle_q;
    if (kingside && !can_k) {
        return false;
    }
    if (!kingside && !can_q) {
        return false;
    }

    int king_sq = board_find_king(board, color);
    if (king_sq < 0) {
        return false;
    }

    int king_file = sq_file(king_sq);
    int king_rank = sq_rank(king_sq);
    ChessColor enemy = color_opposite(color);

    if (kingside) {
        for (int file = king_file + 1; file <= king_file + 2; file++) {
            int sq = king_rank * 8 + file;
            if (!piece_is_empty(board_piece_at(board, sq))) {
                return false;
            }
            if (file < king_file + 2 && board_square_attacked(board, sq, enemy)) {
                return false;
            }
        }
        int rook_sq = king_rank * 8 + 7;
        Piece rook = board_piece_at(board, rook_sq);
        return rook.kind == ROOK && rook.color == color;
    }

    for (int file = king_file - 1; file >= king_file - 2; file--) {
        int sq = king_rank * 8 + file;
        if (!piece_is_empty(board_piece_at(board, sq))) {
            return false;
        }
        if (file > king_file - 2 && board_square_attacked(board, sq, enemy)) {
            return false;
        }
    }
    int rook_sq = king_rank * 8;
    Piece rook = board_piece_at(board, rook_sq);
    return rook.kind == ROOK && rook.color == color;
}

static void revoke_castling_rights(Board *board, int square, Piece piece) {
    /* Moving or losing the king/rook on original squares revokes rights. */
    if (piece.kind == KING) {
        if (piece.color == COLOR_WHITE) {
            board->white_can_castle_k = false;
            board->white_can_castle_q = false;
        } else {
            board->black_can_castle_k = false;
            board->black_can_castle_q = false;
        }
    }

    if (piece.kind == ROOK) {
        if (square == 0) board->white_can_castle_q = false;
        if (square == 7) board->white_can_castle_k = false;
        if (square == 56) board->black_can_castle_q = false;
        if (square == 63) board->black_can_castle_k = false;
    }
}

bool game_apply_move_raw(Game *game, Move move) {
    Board *board = &game->board;
    Piece mover = board_piece_at(board, move.from);

    if (piece_is_empty(mover)) {
        return false;
    }

    Piece captured = board_piece_at(board, move.to);
    bool is_capture = !piece_is_empty(captured) || move.is_en_passant;

    board->en_passant_square = -1;

    if (move.is_castle) {
        int rank = sq_rank(move.from);
        int rook_from = move.to > move.from ? rank * 8 + 7 : rank * 8;
        int rook_to = move.to > move.from ? rank * 8 + 5 : rank * 8 + 3;

        Piece rook = board_piece_at(board, rook_from);
        board_set_piece(board, rook_from, piece_make(PIECE_NONE, COLOR_WHITE));
        board_set_piece(board, rook_to, rook);
    }

    if (move.is_en_passant) {
        /*
         * En passant: the captured pawn is not on the destination square.
         * It sits on the same file, one rank behind the landing square.
         */
        int capture_rank = sq_rank(move.to) - (mover.color == COLOR_WHITE ? 1 : -1);
        int capture_sq = capture_rank * 8 + sq_file(move.to);
        board_set_piece(board, capture_sq, piece_make(PIECE_NONE, COLOR_WHITE));
    }

    board_set_piece(board, move.to, mover);
    board_set_piece(board, move.from, piece_make(PIECE_NONE, COLOR_WHITE));

    if (move.promotion != PIECE_NONE) {
        board_set_piece(board, move.to, piece_make(move.promotion, mover.color));
    }

    // Pawn double-push creates an en passant target on the passed-over square.
    if (mover.kind == PAWN && (move.to - move.from == 16 || move.from - move.to == 16)) {
        board->en_passant_square = (move.from + move.to) / 2;
    }

    revoke_castling_rights(board, move.from, mover);
    if (!piece_is_empty(captured)) {
        revoke_castling_rights(board, move.to, captured);
    }

    if (mover.kind == PAWN || is_capture) {
        board->halfmove_clock = 0;
    } else {
        board->halfmove_clock++;
    }

    if (board->side_to_move == COLOR_BLACK) {
        board->fullmove_number++;
    }

    board->side_to_move = color_opposite(board->side_to_move);

    game->last_from = move.from;
    game->last_to = move.to;
    return true;
}

bool game_apply_move(Game *game, Move move) {
    Board *board = &game->board;
    Piece mover = board_piece_at(board, move.from);

    if (piece_is_empty(mover) || mover.color != board->side_to_move) {
        return false;
    }

    if (!board_move_is_legal(board, move)) {
        return false;
    }

    Piece captured = board_piece_at(board, move.to);
    bool is_capture = !piece_is_empty(captured) || move.is_en_passant;
    bool is_castle = move.is_castle;
    bool is_promotion = move.promotion != PIECE_NONE;

    Board before = game->board;
    char san[SAN_MAX_LEN];

    if (!game_apply_move_raw(game, move)) {
        return false;
    }

    game_record_position(game);
    game_update_result(game);
    sound_on_move(is_capture, is_castle, is_promotion);
    sound_on_game_result(game->result);
    notation_format_san(&before, move, game->result, san, sizeof(san));

    if (game->history_count < MAX_MOVE_HISTORY) {
        snprintf(game->history[game->history_count], SAN_MAX_LEN, "%s", san);
        game->history_count++;
    }

    return true;
}

void game_update_result(Game *game) {
    if (game_is_draw(game)) {
        game->result = GAME_DRAW;
        return;
    }

    MoveList legal;
    board_generate_legal_moves(&game->board, &legal);

    bool in_check = board_in_check(&game->board, game->board.side_to_move);

    if (legal.count == 0) {
        game->result = in_check ? GAME_CHECKMATE : GAME_STALEMATE;
    } else if (in_check) {
        game->result = GAME_CHECK;
    } else {
        game->result = GAME_PLAYING;
    }
}
