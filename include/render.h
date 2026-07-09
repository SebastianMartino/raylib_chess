/**
 * @file render.h
 * @brief Raylib rendering: board, pieces, UI panel, custom cursor.
 */

#ifndef RENDER_H
#define RENDER_H

#include <raylib.h>
#include "types.h"
#include "game.h"
#include "input.h"
#include "ai.h"

/** Piece drawing mode: pixel-art sprites or optional PNG textures. */
typedef enum {
    RENDER_SHAPES,
    RENDER_TEXTURES
} PieceRenderMode;

/** Loaded piece textures (optional) and active render mode. */
typedef struct {
    PieceRenderMode mode;
    Texture2D textures[12];
    bool textures_loaded;
} PieceAssets;

/** Side-panel clickable controls. */
typedef enum {
    PANEL_BTN_HINT,
    PANEL_BTN_THEME,
    PANEL_BTN_MODE,
    PANEL_BTN_MUTE,
    PANEL_BTN_DIFF_LESS,
    PANEL_BTN_DIFF_MORE,
    PANEL_BTN_COUNT
} PanelButtonId;

/** @brief Initialize default layout scale (Huge). */
void render_layout_init(void);

/** @brief Handle +/- keys to resize the window. */
void render_layout_handle_input(void);

/** @brief Hide the OS cursor; we draw a custom pixel-art pointer. */
void render_cursor_init(void);

int render_board_size(void);
int render_window_width(void);
int render_window_height(void);
int render_panel_x(void);

void piece_assets_init(PieceAssets *assets);
void piece_assets_unload(PieceAssets *assets);

/**
 * @brief Try to load all twelve PNGs from @p dir.
 * @return True only if every file exists; otherwise stays in shape mode.
 */
bool piece_assets_try_load_textures(PieceAssets *assets, const char *dir);

/** @brief Draw one complete frame (board, pieces, panel, cursor). */
void render_frame(const Game *game, const PieceAssets *assets, const InputState *input,
                  const AiState *ai);

/**
 * @brief Map mouse position to board square.
 * @return Square index, or -1 if outside the 8x8 board area.
 */
int render_screen_to_square(Vector2 mouse_pos);

/** @brief Current cell size in pixels (depends on layout scale). */
int render_cell_size(void);

/** @brief Screen rectangle for a side-panel button. */
Rectangle render_panel_button_rect(PanelButtonId id);

/** @brief Scrollable move-history region in the side panel. */
Rectangle render_panel_history_rect(void);

/** @brief Reset move-history scroll to the latest moves. */
void render_panel_scroll_reset(void);

/** @brief Handle mouse-wheel scrolling over the history area. */
void render_panel_handle_scroll(const Game *game);

/** @brief True when @p point lies inside the side panel. */
bool render_point_in_panel(Vector2 point);

/** @brief Screen rectangle for a square (white's rank 1 at bottom). */
Rectangle render_square_rect(int square);

/** @brief Screen rectangle for a promotion-choice button in the side panel. */
Rectangle render_promotion_button_rect(int choice_index);

#endif
