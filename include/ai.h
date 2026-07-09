/**
 * @file ai.h
 * @brief Computer opponent: built-in minimax + optional Stockfish UCI.
 */

#ifndef AI_H
#define AI_H

#include "types.h"
#include "game.h"
#include "input.h"

/** How the human and AI sides are assigned. */
typedef enum {
    AI_MODE_OFF,
    AI_MODE_HUMAN_WHITE,
    AI_MODE_HUMAN_BLACK,
    AI_MODE_VS_AI
} AiMode;

#define AI_MIN_LEVEL 1
#define AI_MAX_LEVEL 10
#define AI_DEFAULT_LEVEL 4

/** @brief AI configuration and per-turn timing state. */
typedef struct AiState {
    AiMode mode;
    int level;
    float think_delay;
    float think_elapsed;
} AiState;

/** @brief Initialize AI defaults (2-player, level 4). */
void ai_init(AiState *ai);

/** @brief Cycle game mode (2P -> you white -> you black -> AI vs AI). */
void ai_cycle_mode(AiState *ai);

/** @brief Adjust strength level (clamped to 1..10). */
void ai_adjust_level(AiState *ai, int delta);

/** @brief Human-readable label for a strength level. */
const char *ai_level_name(int level);

/** @brief True when the AI should move in the current position. */
bool ai_should_move(const AiState *ai, const Game *game);

/** @brief True when the human may interact with the board. */
bool ai_is_human_turn(const AiState *ai, const Game *game);

/** @brief True while the AI is waiting to play its move. */
bool ai_is_thinking(const AiState *ai, const Game *game);

/** @brief Short label for the mode button in the side panel. */
const char *ai_mode_label(const AiState *ai);

/**
 * @brief Suggest the best move for the side to move (hint).
 * @return False if no legal moves exist.
 */
bool ai_get_hint(const AiState *ai, const Game *game, Move *out);

/**
 * @brief Play the AI move when it is the AI's turn (after a short think delay).
 */
void ai_update(AiState *ai, Game *game, InputState *input);

#endif
