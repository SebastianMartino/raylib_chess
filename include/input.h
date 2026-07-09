/**
 * @file input.h
 * @brief Mouse input: drag-and-drop moves, promotion picker, restart.
 */

#ifndef INPUT_H
#define INPUT_H

#include <raylib.h>
#include "types.h"
#include "game.h"

struct AiState;
typedef struct AiState AiState;

/** Legal-move highlight state while a piece is selected or dragged. */
typedef struct {
    int selected_square;
    MoveList legal_moves;
    bool has_selection;
} SelectionState;

/**
 * @brief Physics state for the piece currently held by the cursor.
 *
 * The cursor sits at the sprite center (@c anchor); the piece sways around that point.
 */
typedef struct {
    bool active;
    int from_square;
    Piece piece;
    Vector2 anchor;
    Vector2 last_mouse;
    float sway_angle;
    float sway_velocity;
    float hold_scale;
} DragState;

/** @brief Per-frame input and interaction state. */
typedef struct {
    InputPhase phase;
    SelectionState selection;
    Move pending_promotion_move;
    DragState drag;
    bool hint_active;
    int hint_from;
    int hint_to;
} InputState;

/** @brief Clear selection, drag, promotion, and hint state. */
void input_reset(InputState *input);

/** @brief Clear the hint highlight. */
void input_clear_hint(InputState *input);

/** @brief Show a hint move on the board. */
void input_set_hint(InputState *input, Move move);

/** @brief Poll keyboard/mouse and update game when moves complete. */
void input_handle_frame(InputState *input, Game *game, AiState *ai);

#endif
