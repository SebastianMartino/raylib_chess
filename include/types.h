/**
 * @file types.h
 * @brief Core chess types shared across all modules.
 *
 * Square indexing uses a1 = 0 through h8 = 63 (file = square % 8, rank = square / 8).
 * Screen rendering maps rank 0 (white's back rank) to the bottom of the window.
 */

#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdint.h>

/** Side to move or piece color. Named ChessColor to avoid clashing with raylib's Color. */
typedef enum {
    COLOR_WHITE,
    COLOR_BLACK
} ChessColor;

/** Piece kind; PIECE_NONE marks an empty square. */
typedef enum {
    PIECE_NONE,
    PAWN,
    KNIGHT,
    BISHOP,
    ROOK,
    QUEEN,
    KING
} PieceKind;

/** A piece on the board (kind + color). */
typedef struct {
    PieceKind kind;
    ChessColor color;
} Piece;

/**
 * @brief Full board state including castling rights and en passant target.
 */
typedef struct {
    Piece squares[64];
    ChessColor side_to_move;

    bool white_can_castle_k;
    bool white_can_castle_q;
    bool black_can_castle_k;
    bool black_can_castle_q;

    /** Square index of en passant capture target, or -1 if none. */
    int en_passant_square;
    int halfmove_clock;
    int fullmove_number;
} Board;

/**
 * @brief A single chess move.
 *
 * For promotions, @c promotion holds the new piece kind.
 * Castling and en passant are flagged explicitly for SAN and application logic.
 */
typedef struct {
    int from;
    int to;
    PieceKind promotion;
    bool is_castle;
    bool is_en_passant;
} Move;

/** High-level outcome / phase of the current position for the side to move. */
typedef enum {
    GAME_PLAYING,
    GAME_CHECK,
    GAME_CHECKMATE,
    GAME_STALEMATE,
    GAME_DRAW
} GameResult;

/** Maximum pseudo-legal moves in any position (generous upper bound). */
#define MAX_MOVES 256

/** Fixed-size list of moves returned by the move generator. */
typedef struct {
    Move items[MAX_MOVES];
    int count;
} MoveList;

/** UI phase for promotion picker overlay. */
typedef enum {
    INPUT_IDLE,
    INPUT_AWAITING_PROMOTION
} InputPhase;

/** @brief Construct a piece value. */
static inline Piece piece_make(PieceKind kind, ChessColor color) {
    Piece p = {kind, color};
    return p;
}

/** @brief True when the square has no piece. */
static inline bool piece_is_empty(Piece p) {
    return p.kind == PIECE_NONE;
}

/** @brief Opposite side (white <-> black). */
static inline ChessColor color_opposite(ChessColor c) {
    return c == COLOR_WHITE ? COLOR_BLACK : COLOR_WHITE;
}

#endif
