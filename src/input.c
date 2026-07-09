/**
 * @file input.c
 * @brief Click-to-move and drag-and-drop with pendulum sway physics.
 */
#include "input.h"
#include "render.h"
#include "board.h"
#include "moves.h"
#include "sound.h"
#include "ai.h"
#include "theme.h"
#include <stddef.h>
#include <raylib.h>

static const PieceKind PROMOTION_CHOICES[4] = {QUEEN, ROOK, BISHOP, KNIGHT};

/** Pixels the mouse must move before a press becomes a drag. */
#define DRAG_THRESHOLD 8.0f

static Vector2 s_press_pos;
static bool s_can_drag;

void input_reset(InputState *input) {
    input->phase = INPUT_IDLE;
    input->selection.has_selection = false;
    input->selection.selected_square = -1;
    input->selection.legal_moves.count = 0;
    input->pending_promotion_move = (Move){0};
    input->drag = (DragState){0};
    input->hint_active = false;
    input->hint_from = -1;
    input->hint_to = -1;
    s_can_drag = false;
}

void input_clear_hint(InputState *input) {
    input->hint_active = false;
    input->hint_from = -1;
    input->hint_to = -1;
}

void input_set_hint(InputState *input, Move move) {
    input->hint_active = true;
    input->hint_from = move.from;
    input->hint_to = move.to;
}

static void selection_clear(InputState *input) {
    input->selection.has_selection = false;
    input->selection.selected_square = -1;
    input->selection.legal_moves.count = 0;
}

static void drag_cancel(InputState *input) {
    input->drag.active = false;
    input->drag.sway_angle = 0.0f;
    input->drag.sway_velocity = 0.0f;
    input->drag.hold_scale = 1.0f;
}

static void select_square(InputState *input, const Game *game, int square) {
    const Board *board = &game->board;
    Piece p = board_piece_at(board, square);

    if (piece_is_empty(p) || p.color != board->side_to_move) {
        selection_clear(input);
        return;
    }

    input->selection.has_selection = true;
    input->selection.selected_square = square;
    board_generate_legal_moves(board, &input->selection.legal_moves);

    int write = 0;
    for (int i = 0; i < input->selection.legal_moves.count; i++) {
        if (input->selection.legal_moves.items[i].from == square) {
            input->selection.legal_moves.items[write++] = input->selection.legal_moves.items[i];
        }
    }
    input->selection.legal_moves.count = write;
    input_clear_hint(input);
    sound_play(SFX_SELECT);
}

static Move *find_move_to(InputState *input, int to_square) {
    for (int i = 0; i < input->selection.legal_moves.count; i++) {
        if (input->selection.legal_moves.items[i].to == to_square) {
            return &input->selection.legal_moves.items[i];
        }
    }
    return NULL;
}

static bool move_requires_promotion_choice(const MoveList *moves, int to_square) {
    int promo_count = 0;
    for (int i = 0; i < moves->count; i++) {
        if (moves->items[i].to == to_square && moves->items[i].promotion != PIECE_NONE) {
            promo_count++;
        }
    }
    return promo_count > 1;
}

static Move make_promotion_move(Move base, PieceKind choice) {
    Move m = base;
    m.promotion = choice;
    return m;
}

static void try_apply_move(InputState *input, Game *game, Move move) {
    if (game->result == GAME_CHECKMATE || game->result == GAME_STALEMATE ||
        game->result == GAME_DRAW) {
        return;
    }

    if (game_apply_move(game, move)) {
        input_reset(input);
        render_panel_scroll_reset();
    }
}

static bool try_move_to_square(InputState *input, Game *game, int dest) {
    Move *chosen = find_move_to(input, dest);
    if (!chosen) {
        return false;
    }

    if (move_requires_promotion_choice(&input->selection.legal_moves, dest)) {
        input->phase = INPUT_AWAITING_PROMOTION;
        input->pending_promotion_move = *chosen;
        input->pending_promotion_move.promotion = PIECE_NONE;
        drag_cancel(input);
        s_can_drag = false;
        return true;
    }

    try_apply_move(input, game, *chosen);
    return true;
}

static void drag_begin_visual(InputState *input, const Game *game) {
    if (!input->selection.has_selection) {
        return;
    }

    int sq = input->selection.selected_square;
    Vector2 mouse = GetMousePosition();

    input->drag.active = true;
    input->drag.from_square = sq;
    input->drag.piece = board_piece_at(&game->board, sq);
    input->drag.anchor = mouse;
    input->drag.last_mouse = mouse;
    input->drag.sway_angle = 0.0f;
    input->drag.sway_velocity = 0.0f;
    input->drag.hold_scale = 1.0f;
}

static void drag_update(InputState *input) {
    if (!input->drag.active) {
        return;
    }

    Vector2 mouse = GetMousePosition();
    float dt = GetFrameTime();
    if (dt > 0.05f) {
        dt = 0.05f;
    }

    Vector2 vel = {mouse.x - input->drag.last_mouse.x, mouse.y - input->drag.last_mouse.y};
    input->drag.last_mouse = mouse;
    input->drag.anchor = mouse;

    float target = -vel.x * 3.8f + vel.y * 0.25f - input->drag.sway_angle * 2.5f;
    if (target > 28.0f) target = 28.0f;
    if (target < -28.0f) target = -28.0f;

    float spring = 220.0f;
    float damping = 11.0f;
    float accel = (target - input->drag.sway_angle) * spring - input->drag.sway_velocity * damping;
    input->drag.sway_velocity += accel * dt;
    input->drag.sway_angle += input->drag.sway_velocity * dt;

    float goal_scale = 1.06f;
    input->drag.hold_scale += (goal_scale - input->drag.hold_scale) * 10.0f * dt;
}

static void drag_finish(InputState *input, Game *game, Vector2 mouse) {
    if (!input->drag.active) {
        return;
    }

    drag_cancel(input);
    s_can_drag = false;

    int dest = render_screen_to_square(mouse);
    if (dest < 0) {
        sound_play(SFX_INVALID);
        return;
    }

    if (!try_move_to_square(input, game, dest)) {
        sound_play(SFX_INVALID);
    }
}

static void handle_board_press(InputState *input, Game *game, Vector2 mouse) {
    int sq = render_screen_to_square(mouse);
    s_press_pos = mouse;
    s_can_drag = false;

    if (sq < 0) {
        return;
    }

    if (input->selection.has_selection) {
        if (sq == input->selection.selected_square) {
            selection_clear(input);
            drag_cancel(input);
            return;
        }

        if (try_move_to_square(input, game, sq)) {
            return;
        }

        Piece p = board_piece_at(&game->board, sq);
        if (!piece_is_empty(p) && p.color == game->board.side_to_move) {
            select_square(input, game, sq);
            s_can_drag = true;
            return;
        }

        sound_play(SFX_INVALID);
        s_can_drag = true;
        return;
    }

    Piece p = board_piece_at(&game->board, sq);
    if (!piece_is_empty(p) && p.color == game->board.side_to_move) {
        select_square(input, game, sq);
        s_can_drag = true;
    }
}

static void handle_promotion_click(InputState *input, Game *game, Vector2 mouse) {
    for (int i = 0; i < 4; i++) {
        Rectangle btn = render_promotion_button_rect(i);
        if (CheckCollisionPointRec(mouse, btn)) {
            Move move = make_promotion_move(input->pending_promotion_move, PROMOTION_CHOICES[i]);
            try_apply_move(input, game, move);
            return;
        }
    }
}

static void request_hint(InputState *input, const Game *game, const AiState *ai) {
    if (!ai || !ai_is_human_turn(ai, game)) {
        return;
    }
    if (game->result == GAME_CHECKMATE || game->result == GAME_STALEMATE ||
        game->result == GAME_DRAW) {
        return;
    }

    Move hint;
    if (ai_get_hint(ai, game, &hint)) {
        input_set_hint(input, hint);
        sound_play(SFX_HINT);
    }
}

static bool panel_button_hit(Vector2 mouse, PanelButtonId id) {
    return CheckCollisionPointRec(mouse, render_panel_button_rect(id));
}

/** @brief Handle side-panel buttons and hotkeys. Returns true if a click was consumed. */
static bool handle_panel_ui(InputState *input, Game *game, AiState *ai) {
    render_panel_handle_scroll(game);

    if (IsKeyPressed(KEY_M)) {
        sound_toggle_muted();
    }
    if (IsKeyPressed(KEY_T)) {
        theme_cycle();
    }
    if (IsKeyPressed(KEY_A) && ai) {
        ai_cycle_mode(ai);
    }
    if (IsKeyPressed(KEY_H)) {
        request_hint(input, game, ai);
    }
    if (ai) {
        if (IsKeyPressed(KEY_LEFT_BRACKET)) {
            ai_adjust_level(ai, -1);
        }
        if (IsKeyPressed(KEY_RIGHT_BRACKET)) {
            ai_adjust_level(ai, 1);
        }
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return false;
    }

    Vector2 mouse = GetMousePosition();
    if (!render_point_in_panel(mouse)) {
        return false;
    }

    if (panel_button_hit(mouse, PANEL_BTN_MUTE)) {
        sound_toggle_muted();
        return true;
    }
    if (panel_button_hit(mouse, PANEL_BTN_THEME)) {
        theme_cycle();
        return true;
    }
    if (ai && panel_button_hit(mouse, PANEL_BTN_MODE)) {
        ai_cycle_mode(ai);
        return true;
    }
    if (panel_button_hit(mouse, PANEL_BTN_HINT)) {
        request_hint(input, game, ai);
        return true;
    }
    if (ai && panel_button_hit(mouse, PANEL_BTN_DIFF_LESS)) {
        ai_adjust_level(ai, -1);
        return true;
    }
    if (ai && panel_button_hit(mouse, PANEL_BTN_DIFF_MORE)) {
        ai_adjust_level(ai, 1);
        return true;
    }

    return false;
}

void input_handle_frame(InputState *input, Game *game, AiState *ai) {
    if (handle_panel_ui(input, game, ai)) {
        return;
    }

    if (IsKeyPressed(KEY_R)) {
        game_reset(game);
        input_reset(input);
        render_panel_scroll_reset();
        return;
    }

    if (game->result == GAME_CHECKMATE || game->result == GAME_STALEMATE ||
        game->result == GAME_DRAW) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 mouse = GetMousePosition();
            if (!render_point_in_panel(mouse)) {
                game_reset(game);
                input_reset(input);
                render_panel_scroll_reset();
            }
        }
        return;
    }

    if (!ai_is_human_turn(ai, game)) {
        return;
    }

    if (input->phase == INPUT_AWAITING_PROMOTION) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            handle_promotion_click(input, game, GetMousePosition());
        }
        return;
    }

    if (input->drag.active) {
        drag_update(input);
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            drag_finish(input, game, GetMousePosition());
        }
        return;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        handle_board_press(input, game, GetMousePosition());
    }

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && s_can_drag && input->selection.has_selection) {
        Vector2 mouse = GetMousePosition();
        float dx = mouse.x - s_press_pos.x;
        float dy = mouse.y - s_press_pos.y;
        if ((dx * dx + dy * dy) > (DRAG_THRESHOLD * DRAG_THRESHOLD)) {
            drag_begin_visual(input, game);
        }
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        s_can_drag = false;
    }
}
