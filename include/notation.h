/**
 * @file notation.h
 * @brief Standard Algebraic Notation (SAN) for the move-history panel.
 */

#ifndef NOTATION_H
#define NOTATION_H

#include "types.h"

/** Maximum characters per SAN string (includes NUL). */
#define SAN_MAX_LEN 12

/** Maximum half-moves stored in game history. */
#define MAX_MOVE_HISTORY 512

/**
 * @brief Convert square index to algebraic name (e.g. 28 -> "e4").
 * @param out Buffer of at least 3 bytes.
 */
void sq_to_algebraic(int square, char out[3]);

/**
 * @brief Format a move as SAN using the board state *before* the move.
 *
 * @param board      Position before @p move is applied.
 * @param move       Move to describe.
 * @param result_after Game result after the move (for '+' / '#' suffix).
 * @param out        Output buffer.
 * @param out_size   Size of @p out.
 */
void notation_format_san(const Board *board, Move move, GameResult result_after,
                         char *out, int out_size);

#endif
