/**
 * @file board.h
 * @brief Board representation, starting position, and square helpers.
 */

#ifndef BOARD_H
#define BOARD_H

#include <stddef.h>
#include "types.h"

/**
 * @brief Set up the standard chess starting position.
 * @param board Board to initialize (must not be NULL).
 */
void board_reset_starting(Board *board);

/** @brief Deep-copy board state. */
void board_copy(Board *dst, const Board *src);

/** @brief File index (0 = a-file) from square index. */
int sq_file(int square);

/** @brief Rank index (0 = first rank) from square index. */
int sq_rank(int square);

/** @brief True when file and rank are within the 8x8 board. */
bool sq_on_board(int file, int rank);

/** @brief True for a "light" square (a1 is dark in our indexing). */
bool sq_is_light(int square);

/** @brief Piece at square (no bounds check). */
Piece board_piece_at(const Board *board, int square);

/** @brief Place a piece on a square. */
void board_set_piece(Board *board, int square, Piece piece);

/**
 * @brief Find the king square for a color.
 * @return Square index, or -1 if no king is present.
 */
int board_find_king(const Board *board, ChessColor color);

/** @brief Hash of piece placement, side, castling, and en passant. */
uint64_t board_hash(const Board *board);

/**
 * @brief Write a FEN string for the current position.
 * @return False if @p out_size is too small.
 */
bool board_to_fen(const Board *board, char *out, size_t out_size);

/**
 * @brief Parse a UCI move (e.g. "e2e4", "e7e8q") into a legal @p Move.
 * @return False if the move is not legal in the current position.
 */
bool board_move_from_uci(const Board *board, const char *uci, Move *out);

#endif
