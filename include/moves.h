/**
 * @file moves.h
 * @brief Move generation, attack detection, and legality filtering.
 */

#ifndef MOVES_H
#define MOVES_H

#include "types.h"

/**
 * @brief True if @p square is attacked by any piece of @p by_color.
 */
bool board_square_attacked(const Board *board, int square, ChessColor by_color);

/** @brief True if @p color's king is in check. */
bool board_in_check(const Board *board, ChessColor color);

/**
 * @brief Generate all pseudo-legal moves (may leave king in check).
 * @param out Move list; @c out->count is reset to zero on entry.
 */
void board_generate_pseudo_legal_moves(const Board *board, MoveList *out);

/**
 * @brief Generate fully legal moves for the side to move.
 * @param out Move list; @c out->count is reset to zero on entry.
 */
void board_generate_legal_moves(const Board *board, MoveList *out);

/**
 * @brief Test whether @p move is legal in the current position.
 *
 * Applies make/unmake via a temporary board to reject moves that leave
 * the mover's king in check.
 */
bool board_move_is_legal(const Board *board, Move move);

#endif
