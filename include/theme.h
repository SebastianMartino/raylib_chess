/**
 * @file theme.h
 * @brief Visual themes for board, pieces, and side panel.
 */

#ifndef THEME_H
#define THEME_H

#include <raylib.h>

/** Full palette used by the renderer. */
typedef struct {
    const char *name;
    Color window_bg;
    Color board_light;
    Color board_dark;
    Color panel_bg;
    Color panel_header;
    Color panel_accent;
    Color panel_border;
    Color panel_text;
    Color panel_text_dim;
    Color button;
    Color button_hover;
    Color button_active;
    Color select;
    Color last_move;
    Color check;
    Color legal_empty;
    Color legal_capture;
    Color hint_from;
    Color hint_to;
    Color white_fill;
    Color white_shade;
    Color black_fill;
    Color black_shade;
    Color outline;
    Color cursor_fill;
    Color cursor_outline;
} Theme;

/** @brief Reset to the default theme (Classic Wood). */
void theme_init(void);

/** @brief Cycle to the next theme. */
void theme_cycle(void);

/** @brief Current active theme (never NULL). */
const Theme *theme_current(void);

/** @brief Short name of the current theme. */
const char *theme_name(void);

#endif
