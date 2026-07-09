/**
 * @file engine.h
 * @brief Optional UCI chess engine backend (Stockfish).
 */

#ifndef ENGINE_H
#define ENGINE_H

#include <stdbool.h>
#include "types.h"
#include "board.h"

/** @brief Try to start Stockfish (or compatible UCI engine). */
bool engine_init(void);

/** @brief Shut down the engine subprocess. */
void engine_shutdown(void);

/** @brief True when a UCI engine is running. */
bool engine_available(void);

/** @brief Engine name shown in the UI ("Stockfish" or "Built-in"). */
const char *engine_name(void);

/**
 * @brief Ask the engine for the best move in the current position.
 * @param depth UCI search depth (typically 6–20).
 * @return False on timeout, error, or no legal move.
 */
bool engine_best_move(const Board *board, int depth, Move *out);

#endif
