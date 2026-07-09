/**
 * @file game.h
 * @brief Game state: apply moves, detect result, record SAN history.
 */

#ifndef GAME_H
#define GAME_H

#include "types.h"
#include "notation.h"

#define MAX_POSITION_HISTORY 512

/**
 * @brief Runtime game state (board + UI metadata + move history).
 */
typedef struct {
    Board board;
    GameResult result;
    int last_from;
    int last_to;
    char history[MAX_MOVE_HISTORY][SAN_MAX_LEN];
    int history_count;
    uint64_t position_hashes[MAX_POSITION_HISTORY];
    int position_count;
} Game;

/** @brief Reset to starting position and clear history. */
void game_reset(Game *game);

/**
 * @brief Apply a move without legality checking (for internal simulation).
 *
 * Used when testing whether a pseudo-legal move leaves the king in check.
 * Does not append to move history.
 */
bool game_apply_move_raw(Game *game, Move move);

/**
 * @brief Apply a legal move, update result, and record SAN in history.
 * @return False if the move is illegal or cannot be applied.
 */
bool game_apply_move(Game *game, Move move);

/** @brief Recompute @c game->result from the current board. */
void game_update_result(Game *game);

/**
 * @brief Test whether castling is permitted (rights, empty squares, not through check).
 * @param kingside True for O-O, false for O-O-O.
 */
bool game_can_castle(const Board *board, ChessColor color, bool kingside);

#endif
