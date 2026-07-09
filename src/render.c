/**
 * @file render.c
 * @brief Raylib drawing: layout, board, pixel-art pieces, panel, custom cursor.
 */
#include "render.h"
#include "board.h"
#include "sound.h"
#include "ai.h"
#include "theme.h"
#include "engine.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef struct {
    int cell_size;
    int board_size;
    int panel_width;
    int window_width;
    int window_height;
    int font_title;
    int font_status;
    int font_notation;
    int font_notation_header;
    int font_small;
    int line_height_notation;
    int padding;
    int header_h;
    int controls_h;
    int material_icon;
    int material_row_h;
} RenderLayout;

typedef struct {
    Rectangle header;
    Rectangle history;
    Rectangle buttons[PANEL_BTN_COUNT];
} PanelLayout;

static const int SCALE_CELL_SIZES[] = {64, 80, 96, 112, 128, 144, 168, 192, 224, 256};
static const char *SCALE_NAMES[] = {
    "Small", "Medium", "Large", "X-Large", "XX-Large",
    "Huge", "Massive", "Ultra", "Giant", "4K"
};
#define SCALE_COUNT 10
#define DEFAULT_SCALE_INDEX 5

static RenderLayout layout;
static int scale_index = DEFAULT_SCALE_INDEX;
static float history_scroll_y = 0.0f;
static bool history_follow_tail = true;
static int last_history_count = 0;
static InputPhase s_panel_phase = INPUT_IDLE;

/* --- Layout scale (window and font sizing) --- */

static void render_layout_rebuild(void) {
    int cell = SCALE_CELL_SIZES[scale_index];
    layout.cell_size = cell;
    layout.board_size = cell * 8;
    layout.panel_width = (int)(cell * 3.75f);
    layout.window_width = layout.board_size + layout.panel_width;
    layout.window_height = layout.board_size;
    layout.font_notation = (int)(cell * 0.30f);
    layout.font_notation_header = layout.font_notation + 2;
    layout.font_title = (int)(cell * 0.26f);
    layout.font_status = (int)(cell * 0.22f);
    layout.font_small = (int)(cell * 0.16f);
    layout.line_height_notation = layout.font_notation + 8;
    layout.padding = (int)(cell * 0.15f);
    layout.material_icon = (int)(cell * 0.22f);
    layout.material_row_h = layout.material_icon + 4;
    layout.header_h = layout.padding * 2
                      + layout.font_title + 4
                      + layout.font_status + 6
                      + layout.material_row_h * 2
                      + 2
                      + layout.font_status + 4;
    layout.controls_h = layout.font_small * 2 + layout.padding * 3 + (layout.font_small + layout.padding) * 3 + 24;
}

void render_layout_init(void) {
    scale_index = DEFAULT_SCALE_INDEX;
    render_layout_rebuild();
}

void render_layout_handle_input(void) {
    bool changed = false;

    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
        if (scale_index < SCALE_COUNT - 1) {
            scale_index++;
            changed = true;
        }
    }
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) {
        if (scale_index > 0) {
            scale_index--;
            changed = true;
        }
    }

    if (changed) {
        render_layout_rebuild();
        SetWindowSize(layout.window_width, layout.window_height);
    }
}

int render_board_size(void) {
    return layout.board_size;
}

int render_window_width(void) {
    return layout.window_width;
}

int render_window_height(void) {
    return layout.window_height;
}

static const char *TEXTURE_NAMES[12] = {
    "w_pawn.png", "w_knight.png", "w_bishop.png", "w_rook.png", "w_queen.png", "w_king.png",
    "b_pawn.png", "b_knight.png", "b_bishop.png", "b_rook.png", "b_queen.png", "b_king.png"
};

static int piece_texture_index(Piece piece) {
    int color_offset = piece.color == COLOR_WHITE ? 0 : 6;
    return color_offset + (piece.kind - 1);
}

int render_panel_x(void) {
    return layout.board_size;
}

static Color piece_fill_color(ChessColor color) {
    const Theme *t = theme_current();
    return color == COLOR_WHITE ? t->white_fill : t->black_fill;
}

static Color piece_shade_color(ChessColor color) {
    const Theme *t = theme_current();
    return color == COLOR_WHITE ? t->white_shade : t->black_shade;
}

static void draw_centered_text(const char *text, int x, int y, int font_size, Color color) {
    int width = MeasureText(text, font_size);
    DrawText(text, x - width / 2, y - font_size / 2, font_size, color);
}

// Pixel sprite maps: side-view silhouettes, not top-down.
// '.' empty, 'f' fill, 's' shade, 'o' outline.
typedef struct {
    int width;
    int height;
    const char **rows;
} PieceSprite;

/* --- Pixel-art piece sprites (side view) --- */

static void draw_pixel_rect(float x, float y, float pixel, Color color) {
    DrawRectangle((int)x, (int)y, (int)pixel, (int)pixel, color);
}

#define PIECE_TILE_PAD 0.05f

/** Pixel size so the full sprite fits inside a cell with padding. */
static float sprite_pixel_size(const PieceSprite *sprite, float cell_size, float scale) {
    float inner = cell_size * scale;
    float pad = inner * PIECE_TILE_PAD;
    float pw = (inner - pad * 2.0f) / (float)sprite->width;
    float ph = (inner - pad * 2.0f) / (float)sprite->height;
    float pixel = floorf(fminf(pw, ph));
    if (pixel < 2.0f) {
        pixel = 2.0f;
    }
    return pixel;
}

static void draw_sprite(const PieceSprite *sprite, Rectangle cell,
                        Color fill, Color shade, Color outline) {
    float pixel = sprite_pixel_size(sprite, cell.width, 1.0f);
    float sprite_w = sprite->width * pixel;
    float sprite_h = sprite->height * pixel;
    float pad = cell.width * PIECE_TILE_PAD;
    float origin_x = cell.x + (cell.width - sprite_w) * 0.5f;
    float origin_y = cell.y + cell.height - pad - sprite_h;

    for (int y = 0; y < sprite->height; y++) {
        const char *row = sprite->rows[y];
        for (int x = 0; x < sprite->width; x++) {
            char ch = row[x];
            if (ch == '.' || ch == ' ') {
                continue;
            }

            Color color = fill;
            if (ch == 'o') color = outline;
            else if (ch == 's') color = shade;

            draw_pixel_rect(origin_x + x * pixel, origin_y + y * pixel, pixel, color);
        }
    }
}

// Side-view pawn: round head, collar, flared base.
static const char *PAWN_ROWS[] = {
    "...o...",
    "..ofo..",
    ".offfo.",
    ".offfo.",
    "..ofo..",
    "...o...",
    "..fff..",
    ".fffff.",
    ".fffff.",
    "sffffff",
    "sffffff",
    ".fffff.",
    "..fff..",
};

// Side-view knight: horse head profile facing right.
static const char *KNIGHT_ROWS[] = {
    ".....o....",
    "....ofo...",
    "...offfo..",
    "..ooffffo.",
    ".offfffffo",
    ".offffffo.",
    ".offfffo..",
    "..oofffo..",
    "...offfo..",
    "...offfo..",
    "..ffffff..",
    ".sffffffs.",
    ".sffffffs.",
    "..ffffff..",
};

// Side-view bishop: mitre cut, tapered body, wide base.
static const char *BISHOP_ROWS[] = {
    "...o...",
    "..ooo..",
    ".offfo.",
    ".offfo.",
    ".o..o..",
    "..ofo..",
    "...o...",
    "..fff..",
    ".fffff.",
    ".fffff.",
    "sffffff",
    "sffffff",
    ".fffff.",
};

// Side-view rook: tower with crenellations.
static const char *ROOK_ROWS[] = {
    ".o.o.o.",
    "ooooooo",
    ".fffff.",
    ".fffff.",
    ".fffff.",
    ".fffff.",
    ".fffff.",
    ".fffff.",
    "sffffff",
    "sffffff",
    ".fffff.",
};

// Side-view queen: crown points, neck, layered base.
static const char *QUEEN_ROWS[] = {
    "o.o.o.o",
    "ooooooo",
    "..ofo..",
    ".offfo.",
    "..ofo..",
    "..fff..",
    ".fffff.",
    ".fffff.",
    ".fffff.",
    "sffffff",
    "sffffff",
    ".fffff.",
};

// Side-view king: cross finial, crown band, body, base.
static const char *KING_ROWS[] = {
    "...o...",
    "..ofo..",
    "...o...",
    "..ooo..",
    ".ooooo.",
    "..ofo..",
    ".offfo.",
    "..ofo..",
    "..fff..",
    ".fffff.",
    ".fffff.",
    "sffffff",
    "sffffff",
    ".fffff.",
};
static const PieceSprite SPRITE_PAWN = {7, 13, PAWN_ROWS};
static const PieceSprite SPRITE_KNIGHT = {10, 14, KNIGHT_ROWS};
static const PieceSprite SPRITE_BISHOP = {7, 13, BISHOP_ROWS};
static const PieceSprite SPRITE_ROOK = {7, 11, ROOK_ROWS};
static const PieceSprite SPRITE_QUEEN = {7, 12, QUEEN_ROWS};
static const PieceSprite SPRITE_KING = {7, 14, KING_ROWS};

static const PieceSprite *sprite_for_kind(PieceKind kind) {
    switch (kind) {
    case PAWN:   return &SPRITE_PAWN;
    case KNIGHT: return &SPRITE_KNIGHT;
    case BISHOP: return &SPRITE_BISHOP;
    case ROOK:   return &SPRITE_ROOK;
    case QUEEN:  return &SPRITE_QUEEN;
    case KING:   return &SPRITE_KING;
    default:     return NULL;
    }
}

static void draw_sprite_transformed(const PieceSprite *sprite, Vector2 pivot, float scale,
                                    float angle_deg, Color fill, Color shade, Color outline) {
    float pixel = sprite_pixel_size(sprite, (float)layout.cell_size, scale);
    float sprite_w = sprite->width * pixel;
    float sprite_h = sprite->height * pixel;
    float rad = angle_deg * DEG2RAD;
    float cos_a = cosf(rad);
    float sin_a = sinf(rad);

    for (int y = 0; y < sprite->height; y++) {
        const char *row = sprite->rows[y];
        for (int x = 0; x < sprite->width; x++) {
            char ch = row[x];
            if (ch == '.' || ch == ' ') {
                continue;
            }

            Color color = fill;
            if (ch == 'o') color = outline;
            else if (ch == 's') color = shade;

            /* Pivot is sprite center; cursor sits at the middle of the piece. */
            float lx = (x + 0.5f) * pixel - sprite_w * 0.5f;
            float ly = (y + 0.5f) * pixel - sprite_h * 0.5f;

            float rx = lx * cos_a - ly * sin_a;
            float ry = lx * sin_a + ly * cos_a;

            draw_pixel_rect(pivot.x + rx - pixel * 0.5f, pivot.y + ry - pixel * 0.5f,
                            pixel, color);
        }
    }
}

static float piece_sprite_height(PieceKind kind, float scale) {
    const PieceSprite *sprite = sprite_for_kind(kind);
    if (!sprite) {
        return layout.cell_size * scale;
    }
    float pixel = sprite_pixel_size(sprite, (float)layout.cell_size, scale);
    return sprite->height * pixel;
}

static Vector2 piece_bottom_from_pivot(Vector2 pivot, float height, float angle_deg) {
    float half_h = height * 0.5f;
    float rad = angle_deg * DEG2RAD;
    return (Vector2){
        pivot.x + sinf(rad) * half_h,
        pivot.y + cosf(rad) * half_h + half_h * 0.5f
    };
}

static void draw_piece_shape(Piece piece, Rectangle cell) {
    const Theme *t = theme_current();
    Color fill = piece_fill_color(piece.color);
    Color shade = piece_shade_color(piece.color);
    Color outline = t->outline;

    switch (piece.kind) {
    case PAWN:   draw_sprite(&SPRITE_PAWN, cell, fill, shade, outline); break;
    case KNIGHT: draw_sprite(&SPRITE_KNIGHT, cell, fill, shade, outline); break;
    case BISHOP: draw_sprite(&SPRITE_BISHOP, cell, fill, shade, outline); break;
    case ROOK:   draw_sprite(&SPRITE_ROOK, cell, fill, shade, outline); break;
    case QUEEN:  draw_sprite(&SPRITE_QUEEN, cell, fill, shade, outline); break;
    case KING:   draw_sprite(&SPRITE_KING, cell, fill, shade, outline); break;
    default: break;
    }
}

void piece_assets_init(PieceAssets *assets) {
    assets->mode = RENDER_SHAPES;
    assets->textures_loaded = false;
    memset(assets->textures, 0, sizeof(assets->textures));
}

void piece_assets_unload(PieceAssets *assets) {
    if (!assets->textures_loaded) {
        return;
    }
    for (int i = 0; i < 12; i++) {
        if (assets->textures[i].id != 0) {
            UnloadTexture(assets->textures[i]);
        }
    }
    assets->textures_loaded = false;
    assets->mode = RENDER_SHAPES;
}

bool piece_assets_try_load_textures(PieceAssets *assets, const char *dir) {
    char path[256];
    Texture2D loaded[12];

    for (int i = 0; i < 12; i++) {
        snprintf(path, sizeof(path), "%s/%s", dir, TEXTURE_NAMES[i]);
        if (!FileExists(path)) {
            for (int j = 0; j < i; j++) {
                UnloadTexture(loaded[j]);
            }
            return false;
        }
        loaded[i] = LoadTexture(path);
    }

    piece_assets_unload(assets);
    for (int i = 0; i < 12; i++) {
        assets->textures[i] = loaded[i];
    }
    assets->textures_loaded = true;
    assets->mode = RENDER_TEXTURES;
    return true;
}

static void draw_piece_texture(const PieceAssets *assets, Piece piece, Rectangle cell) {
    int index = piece_texture_index(piece);
    Texture2D tex = assets->textures[index];
    float pad = cell.width * PIECE_TILE_PAD;
    Rectangle dest = {
        cell.x + pad,
        cell.y + pad,
        cell.width - pad * 2.0f,
        cell.height - pad * 2.0f
    };
    DrawTexturePro(tex,
                   (Rectangle){0, 0, (float)tex.width, (float)tex.height},
                   dest,
                   (Vector2){0, 0},
                   0.0f,
                   WHITE);
}

static void draw_piece_texture_transformed(const PieceAssets *assets, Piece piece, Vector2 pivot,
                                           float scale, float angle_deg) {
    int index = piece_texture_index(piece);
    Texture2D tex = assets->textures[index];
    float inner = layout.cell_size * scale;
    float pad = inner * PIECE_TILE_PAD;
    float draw_w = inner - pad * 2.0f;
    float draw_h = inner - pad * 2.0f;
    Rectangle dest = {
        pivot.x - draw_w * 0.5f,
        pivot.y - draw_h * 0.5f,
        draw_w,
        draw_h
    };
    Vector2 origin = {draw_w * 0.5f, draw_h * 0.5f};
    DrawTexturePro(tex,
                   (Rectangle){0, 0, (float)tex.width, (float)tex.height},
                   dest,
                   origin,
                   angle_deg,
                   WHITE);
}

static void draw_piece_at(const PieceAssets *assets, Piece piece, Vector2 anchor,
                          float scale, float angle_deg) {
    if (piece_is_empty(piece)) {
        return;
    }
    if (assets->mode == RENDER_TEXTURES && assets->textures_loaded) {
        draw_piece_texture_transformed(assets, piece, anchor, scale, angle_deg);
    } else {
        const PieceSprite *sprite = sprite_for_kind(piece.kind);
        if (sprite) {
            Color fill = piece_fill_color(piece.color);
            Color shade = piece_shade_color(piece.color);
            draw_sprite_transformed(sprite, anchor, scale, angle_deg, fill, shade, theme_current()->outline);
        }
    }
}

static void draw_piece(const PieceAssets *assets, Piece piece, Rectangle cell) {
    if (piece_is_empty(piece)) {
        return;
    }
    if (assets->mode == RENDER_TEXTURES && assets->textures_loaded) {
        draw_piece_texture(assets, piece, cell);
    } else {
        draw_piece_shape(piece, cell);
    }
}

int render_cell_size(void) {
    return layout.cell_size;
}

static int panel_promo_block_height(InputPhase phase) {
    return phase == INPUT_AWAITING_PROMOTION ? (int)(layout.cell_size * 2.4f) : 0;
}

static void panel_compute_layout(PanelLayout *pl, InputPhase phase) {
    int px = layout.board_size;
    int pw = layout.panel_width;
    int h = layout.window_height;
    int pad = layout.padding;
    int btn_h = layout.font_small + pad;
    int gap = 6;
    int promo_h = panel_promo_block_height(phase);

    int bottom = h - pad;
    int controls_top = bottom - layout.controls_h - promo_h;

    int half_w = (pw - pad * 2 - gap) / 2;
    int y = controls_top;

    pl->buttons[PANEL_BTN_MODE] = (Rectangle){
        (float)(px + pad), (float)y, (float)half_w, (float)btn_h
    };
    pl->buttons[PANEL_BTN_MUTE] = (Rectangle){
        (float)(px + pad + half_w + gap), (float)y, (float)half_w, (float)btn_h
    };
    y += btn_h + gap;

    pl->buttons[PANEL_BTN_HINT] = (Rectangle){
        (float)(px + pad), (float)y, (float)half_w, (float)btn_h
    };
    pl->buttons[PANEL_BTN_THEME] = (Rectangle){
        (float)(px + pad + half_w + gap), (float)y, (float)half_w, (float)btn_h
    };
    y += btn_h + gap;

    int diff_w = (pw - pad * 2 - gap * 2) / 3;
    pl->buttons[PANEL_BTN_DIFF_LESS] = (Rectangle){
        (float)(px + pad), (float)y, (float)diff_w, (float)btn_h
    };
    pl->buttons[PANEL_BTN_DIFF_MORE] = (Rectangle){
        (float)(px + pw - pad - diff_w), (float)y, (float)diff_w, (float)btn_h
    };

    pl->header = (Rectangle){(float)px, 0.0f, (float)pw, (float)layout.header_h};
    pl->history = (Rectangle){
        (float)px,
        (float)layout.header_h,
        (float)pw,
        (float)(controls_top - layout.header_h - 4)
    };
}

Rectangle render_panel_button_rect(PanelButtonId id) {
    PanelLayout pl;
    panel_compute_layout(&pl, s_panel_phase);
    if (id >= 0 && id < PANEL_BTN_COUNT) {
        return pl.buttons[id];
    }
    return (Rectangle){0, 0, 0, 0};
}

Rectangle render_panel_history_rect(void) {
    PanelLayout pl;
    panel_compute_layout(&pl, s_panel_phase);
    return pl.history;
}

void render_panel_scroll_reset(void) {
    history_scroll_y = 0.0f;
    history_follow_tail = true;
}

void render_panel_handle_scroll(const Game *game) {
    if (game->history_count != last_history_count) {
        last_history_count = game->history_count;
        if (history_follow_tail) {
            history_scroll_y = 0.0f;
        }
    }

    Rectangle hist = render_panel_history_rect();
    Vector2 mouse = GetMousePosition();
    if (!CheckCollisionPointRec(mouse, hist)) {
        return;
    }

    float wheel = GetMouseWheelMove();
    if (wheel == 0.0f) {
        return;
    }

    int line_count = (game->history_count + 1) / 2;
    float content_h = (float)(layout.font_notation_header + 8 +
                              line_count * layout.line_height_notation);
    float max_scroll = content_h - hist.height;
    if (max_scroll < 0.0f) {
        max_scroll = 0.0f;
    }

    history_scroll_y -= wheel * (float)layout.line_height_notation * 2.0f;
    if (history_scroll_y < 0.0f) {
        history_scroll_y = 0.0f;
    }
    if (history_scroll_y > max_scroll) {
        history_scroll_y = max_scroll;
    }

    history_follow_tail = history_scroll_y <= 2.0f;
}

bool render_point_in_panel(Vector2 point) {
    return point.x >= (float)layout.board_size &&
           point.x < (float)layout.window_width;
}

Rectangle render_square_rect(int square) {
    int file = sq_file(square);
    int rank = sq_rank(square);
    // Rank 0 at bottom of screen (white's back rank).
    int screen_rank = 7 - rank;
    return (Rectangle){
        (float)(file * layout.cell_size),
        (float)(screen_rank * layout.cell_size),
        (float)layout.cell_size,
        (float)layout.cell_size
    };
}

int render_screen_to_square(Vector2 mouse_pos) {
    if (mouse_pos.x < 0 || mouse_pos.x >= layout.board_size ||
        mouse_pos.y < 0 || mouse_pos.y >= layout.board_size) {
        return -1;
    }

    int file = (int)(mouse_pos.x / layout.cell_size);
    int screen_rank = (int)(mouse_pos.y / layout.cell_size);
    int rank = 7 - screen_rank;
    return rank * 8 + file;
}

/* --- Board squares, highlights, piece draw order --- */

static bool is_legal_target(const SelectionState *selection, int square, const Board *board, bool *is_capture) {
    for (int i = 0; i < selection->legal_moves.count; i++) {
        Move m = selection->legal_moves.items[i];
        if (m.to == square) {
            if (is_capture) {
                Piece target = board_piece_at(board, square);
                *is_capture = !piece_is_empty(target) || m.is_en_passant;
            }
            return true;
        }
    }
    return false;
}

static void draw_board_squares(void) {
    const Theme *t = theme_current();
    for (int sq = 0; sq < 64; sq++) {
        Rectangle cell = render_square_rect(sq);
        DrawRectangleRec(cell, sq_is_light(sq) ? t->board_light : t->board_dark);
    }
}

static void draw_highlights(const Game *game, const InputState *input) {
    const Board *board = &game->board;
    const SelectionState *selection = &input->selection;
    const Theme *t = theme_current();

    if (input->hint_active && input->hint_from >= 0 && input->hint_to >= 0) {
        DrawRectangleRec(render_square_rect(input->hint_from), t->hint_from);
        DrawRectangleRec(render_square_rect(input->hint_to), t->hint_to);
    }

    if (game->last_from >= 0) {
        DrawRectangleRec(render_square_rect(game->last_from), t->last_move);
        DrawRectangleRec(render_square_rect(game->last_to), t->last_move);
    }

    if (selection->has_selection && selection->selected_square >= 0) {
        DrawRectangleRec(render_square_rect(selection->selected_square), t->select);
    }

    if (game->result == GAME_CHECK || game->result == GAME_CHECKMATE) {
        int king_sq = board_find_king(board, board->side_to_move);
        if (king_sq >= 0) {
            DrawRectangleRec(render_square_rect(king_sq), t->check);
        }
    }

    if (selection->has_selection) {
        int hover_sq = render_screen_to_square(GetMousePosition());
        for (int i = 0; i < selection->legal_moves.count; i++) {
            int to = selection->legal_moves.items[i].to;
            Rectangle cell = render_square_rect(to);
            Vector2 center = {cell.x + cell.width / 2, cell.y + cell.height / 2};
            bool capture = false;
            is_legal_target(selection, to, board, &capture);
            float radius = capture ? cell.width * 0.38f : cell.width * 0.14f;
            Color dot = capture ? t->legal_capture : t->legal_empty;

            if (to == hover_sq) {
                DrawRectangleRec(cell, (Color){100, 200, 100, 90});
                radius *= 1.15f;
            }

            if (capture) {
                DrawCircleLinesV(center, radius, dot);
            } else {
                DrawCircleV(center, radius, dot);
            }
        }
    }
}

static void draw_pieces(const Game *game, const PieceAssets *assets, const InputState *input) {
    int skip_sq = input->drag.active ? input->drag.from_square : -1;

    /* Draw far ranks first so nearer pieces (bottom of screen) overlap correctly. */
    for (int rank = 7; rank >= 0; rank--) {
        for (int file = 0; file < 8; file++) {
            int sq = rank * 8 + file;
            if (sq == skip_sq) {
                continue;
            }
            Piece p = board_piece_at(&game->board, sq);
            if (!piece_is_empty(p)) {
                draw_piece(assets, p, render_square_rect(sq));
            }
        }
    }
}

static void draw_dragged_piece(const PieceAssets *assets, const DragState *drag) {
    if (!drag->active) {
        return;
    }

    float height = piece_sprite_height(drag->piece.kind, drag->hold_scale);
    Vector2 bottom = piece_bottom_from_pivot(drag->anchor, height, drag->sway_angle);

    float shadow_w = layout.cell_size * 0.34f * drag->hold_scale;
    float shadow_h = layout.cell_size * 0.09f;
    DrawEllipse(bottom.x, bottom.y + shadow_h * 0.4f, shadow_w, shadow_h, (Color){0, 0, 0, 70});

    draw_piece_at(assets, drag->piece, drag->anchor, drag->hold_scale, drag->sway_angle);
}

/* --- Side panel: status, scrollable SAN history, controls --- */

static void draw_styled_button(Rectangle btn, const char *label, bool hover, bool accent) {
    const Theme *t = theme_current();
    Color bg = accent ? t->button_active : t->button;
    if (hover) {
        bg = t->button_hover;
    }
    DrawRectangleRec(btn, bg);
    DrawRectangleLinesEx(btn, 2, hover ? t->panel_accent : t->panel_border);
    draw_centered_text(label, (int)(btn.x + btn.width / 2),
                       (int)(btn.y + btn.height / 2),
                       layout.font_small, t->panel_text);
}

static void draw_move_history_scrolled(const Game *game, Rectangle area) {
    const Theme *t = theme_current();
    int line_count = (game->history_count + 1) / 2;
    float content_h = (float)(layout.font_notation_header + 8 +
                              line_count * layout.line_height_notation);
    float max_scroll = content_h - area.height;
    if (max_scroll < 0.0f) {
        max_scroll = 0.0f;
    }
    if (history_follow_tail) {
        history_scroll_y = max_scroll;
    }
    if (history_scroll_y < 0.0f) {
        history_scroll_y = 0.0f;
    }
    if (history_scroll_y > max_scroll) {
        history_scroll_y = max_scroll;
    }

    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);

    int x = (int)area.x + layout.padding;
    int y = (int)area.y + layout.padding - (int)history_scroll_y;

    DrawText("Move History", x, y, layout.font_notation_header, t->panel_accent);
    y += layout.font_notation_header + 8;

    for (int pair = 0; pair < line_count; pair++) {
        int white_index = pair * 2;
        char line[56];

        if (white_index + 1 < game->history_count) {
            snprintf(line, sizeof(line), "%d. %s  %s",
                     pair + 1,
                     game->history[white_index],
                     game->history[white_index + 1]);
        } else {
            snprintf(line, sizeof(line), "%d. %s",
                     pair + 1,
                     game->history[white_index]);
        }

        DrawText(line, x, y, layout.font_notation, t->panel_text);
        y += layout.line_height_notation;
    }

    EndScissorMode();

    if (max_scroll > 0.0f) {
        float bar_h = area.height;
        float thumb_h = fmaxf(20.0f, bar_h * (area.height / content_h));
        float thumb_y = area.y + (history_scroll_y / max_scroll) * (bar_h - thumb_h);
        DrawRectangle((int)(area.x + area.width - 6), (int)area.y, 4, (int)bar_h,
                      (Color){t->panel_border.r, t->panel_border.g, t->panel_border.b, 120});
        DrawRectangle((int)(area.x + area.width - 6), (int)thumb_y, 4, (int)thumb_h,
                      t->panel_accent);
    }
}

/* --- Material tracking (points and captured pieces) --- */

static int piece_value(PieceKind kind) {
    switch (kind) {
    case PAWN:   return 1;
    case KNIGHT: return 3;
    case BISHOP: return 3;
    case ROOK:   return 5;
    case QUEEN:  return 9;
    default:     return 0;
    }
}

/** Count pieces of @p color on the board, indexed by PieceKind (0..6). */
static void count_pieces(const Board *board, ChessColor color, int counts[7]) {
    for (int i = 0; i < 7; i++) {
        counts[i] = 0;
    }
    for (int sq = 0; sq < 64; sq++) {
        Piece p = board_piece_at(board, sq);
        if (!piece_is_empty(p) && p.color == color) {
            counts[p.kind]++;
        }
    }
}

/** Total point value of a color's remaining pieces. */
static int material_points(const Board *board, ChessColor color) {
    int sum = 0;
    for (int sq = 0; sq < 64; sq++) {
        Piece p = board_piece_at(board, sq);
        if (!piece_is_empty(p) && p.color == color) {
            sum += piece_value(p.kind);
        }
    }
    return sum;
}

static void draw_mini_piece(const PieceAssets *assets, PieceKind kind, ChessColor color,
                            float x, float y, float size) {
    Rectangle cell = {x, y, size, size};
    draw_piece(assets, piece_make(kind, color), cell);
}

/**
 * Draw one material row: the captured pieces of @p captured_color (i.e. the pieces
 * the *other* side has won), followed by a "+N" badge if that side leads by @p lead.
 */
static int draw_material_row(const Board *board, const PieceAssets *assets, int x, int y,
                             ChessColor captured_color, int lead) {
    const Theme *t = theme_current();
    const int start[7] = {0, 8, 2, 2, 2, 1, 0};
    const PieceKind order[5] = {PAWN, KNIGHT, BISHOP, ROOK, QUEEN};

    int counts[7];
    count_pieces(board, captured_color, counts);

    float size = (float)layout.material_icon;
    float step = size * 0.66f;
    float cx = (float)x;
    int drawn = 0;

    for (int i = 0; i < 5; i++) {
        PieceKind k = order[i];
        int missing = start[k] - counts[k];
        for (int j = 0; j < missing && drawn < 16; j++) {
            draw_mini_piece(assets, k, captured_color, cx, (float)y, size);
            cx += step;
            drawn++;
        }
    }

    if (drawn == 0) {
        DrawText("--", x, y + (int)(size * 0.25f), layout.font_small, t->panel_text_dim);
        cx = (float)(x + MeasureText("--", layout.font_small));
    }

    if (lead > 0) {
        char buf[16];
        snprintf(buf, sizeof(buf), "+%d", lead);
        DrawText(buf, (int)cx + 6, y + (int)(size * 0.12f), layout.font_status, t->panel_accent);
    }

    return y + layout.material_row_h;
}

/** Draw both players' captured material and the net point advantage. */
static int draw_material_section(const Game *game, const PieceAssets *assets, int x, int y) {
    const Board *b = &game->board;
    int adv = material_points(b, COLOR_WHITE) - material_points(b, COLOR_BLACK);

    /* White's row shows the black pieces White has captured. */
    y = draw_material_row(b, assets, x, y, COLOR_BLACK, adv > 0 ? adv : 0);
    /* Black's row shows the white pieces Black has captured. */
    y = draw_material_row(b, assets, x, y, COLOR_WHITE, adv < 0 ? -adv : 0);
    return y;
}

static void draw_panel(const Game *game, const PieceAssets *assets, InputPhase phase, const AiState *ai) {
    const Theme *t = theme_current();
    s_panel_phase = phase;

    PanelLayout pl;
    panel_compute_layout(&pl, phase);

    int px = layout.board_size;
    DrawRectangle(px, 0, layout.panel_width, layout.window_height, t->panel_bg);
    DrawRectangle(px, 0, 4, layout.window_height, t->panel_accent);

    DrawRectangleRec(pl.header, t->panel_header);
    DrawLineEx((Vector2){(float)px, (float)layout.header_h},
               (Vector2){(float)(px + layout.panel_width), (float)layout.header_h},
               2.0f, t->panel_border);

    int content_x = px + layout.padding + 6;
    int y = layout.padding;

    DrawText("CHESS", content_x, y, layout.font_title, t->panel_accent);
    y += layout.font_title + 4;

    const char *side = game->board.side_to_move == COLOR_WHITE ? "White to move" : "Black to move";
    DrawText(side, content_x, y, layout.font_status, t->panel_text);
    y += layout.font_status + 6;

    y = draw_material_section(game, assets, content_x, y);
    y += 2;

    if (ai && ai->mode != AI_MODE_OFF && ai_is_thinking(ai, game)) {
        DrawText("* AI thinking *", content_x, y, layout.font_status, t->panel_accent);
    } else if (game->result == GAME_CHECK) {
        DrawText("Check!", content_x, y, layout.font_status, (Color){255, 120, 120, 255});
    }

    DrawRectangleRec(pl.history, (Color){t->panel_bg.r, t->panel_bg.g, t->panel_bg.b, 255});
    DrawRectangleLinesEx(pl.history, 1, t->panel_border);
    if (game->history_count > 0) {
        draw_move_history_scrolled(game, pl.history);
    } else {
        const char *empty = "No moves yet";
        DrawText(empty, (int)pl.history.x + layout.padding,
                 (int)pl.history.y + layout.padding,
                 layout.font_small, t->panel_text_dim);
    }

    if (phase == INPUT_AWAITING_PROMOTION) {
        int promo_y = (int)(layout.window_height - panel_promo_block_height(phase));
        DrawText("Promote to:", px + layout.padding, promo_y,
                 layout.font_status, t->panel_text);
        const char *labels[4] = {"Queen", "Rook", "Bishop", "Knight"};
        for (int i = 0; i < 4; i++) {
            Rectangle btn = render_promotion_button_rect(i);
            bool hover = CheckCollisionPointRec(GetMousePosition(), btn);
            draw_styled_button(btn, labels[i], hover, false);
        }
    }

    Vector2 mouse = GetMousePosition();
    bool hint_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_HINT]);
    bool theme_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_THEME]);
    bool mode_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_MODE]);
    bool mute_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_MUTE]);
    bool less_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_DIFF_LESS]);
    bool more_hover = CheckCollisionPointRec(mouse, pl.buttons[PANEL_BTN_DIFF_MORE]);

    draw_styled_button(pl.buttons[PANEL_BTN_HINT], "Hint (H)", hint_hover, false);
    draw_styled_button(pl.buttons[PANEL_BTN_THEME], theme_name(), theme_hover, false);

    char mode_label[40];
    snprintf(mode_label, sizeof(mode_label), "%s", ai ? ai_mode_label(ai) : "2 Player");
    draw_styled_button(pl.buttons[PANEL_BTN_MODE], mode_label, mode_hover,
                       ai && ai->mode != AI_MODE_OFF);

    const char *mute_label = sound_is_muted() ? "Sound Off" : "Sound On";
    draw_styled_button(pl.buttons[PANEL_BTN_MUTE], mute_label, mute_hover, sound_is_muted());

    draw_styled_button(pl.buttons[PANEL_BTN_DIFF_LESS], "<", less_hover, false);
    draw_styled_button(pl.buttons[PANEL_BTN_DIFF_MORE], ">", more_hover, false);

    if (ai) {
        char diff_label[64];
        snprintf(diff_label, sizeof(diff_label), "%s %d",
                 ai_level_name(ai->level), ai->level);
        if (ai->level >= 7 && engine_available()) {
            snprintf(diff_label, sizeof(diff_label), "%s %d (%s)",
                     ai_level_name(ai->level), ai->level, engine_name());
        }
        Rectangle diff_mid = pl.buttons[PANEL_BTN_DIFF_LESS];
        diff_mid.x += diff_mid.width + 6;
        diff_mid.width = pl.buttons[PANEL_BTN_DIFF_MORE].x - diff_mid.x - 6;
        draw_centered_text(diff_label, (int)(diff_mid.x + diff_mid.width / 2),
                           (int)(diff_mid.y + diff_mid.height / 2),
                           layout.font_small, t->panel_text_dim);
    }

    char scale_hint[56];
    snprintf(scale_hint, sizeof(scale_hint), "Size: %s  (+/-)", SCALE_NAMES[scale_index]);
    DrawText(scale_hint, px + layout.padding,
             layout.window_height - layout.font_small - layout.padding / 2,
             layout.font_small, t->panel_text_dim);
}

Rectangle render_promotion_button_rect(int choice_index) {
    int panel_x = layout.board_size;
    int promo_block = (int)(layout.cell_size * 2.4f);
    int promo_y = layout.window_height - promo_block;
    int btn_height = (int)(layout.cell_size * 0.42f);
    int btn_gap = (int)(layout.cell_size * 0.08f);
    return (Rectangle){
        (float)(panel_x + layout.padding),
        (float)(promo_y + layout.font_status + 8 + choice_index * (btn_height + btn_gap)),
        (float)(layout.panel_width - layout.padding * 2),
        (float)btn_height
    };
}

void render_cursor_init(void) {
    HideCursor();
}

/* --- Custom pixel-art mouse cursor --- */

static void draw_cursor_pixel(int x, int y, int px, Color fill, Color outline, char ch) {
    if (ch == '.' || ch == ' ') {
        return;
    }
    Color color = ch == 'o' ? outline : fill;
    DrawRectangle(x, y, px, px, color);
}

static void draw_cursor_sprite(const char **rows, int row_count, int px,
                               Vector2 hotspot, Color fill, Color outline) {
    for (int y = 0; y < row_count; y++) {
        const char *row = rows[y];
        for (int x = 0; row[x] != '\0'; x++) {
            draw_cursor_pixel(
                (int)(hotspot.x + x * px),
                (int)(hotspot.y + y * px),
                px, fill, outline, row[x]);
        }
    }
}

// Arrow pointer — hotspot at tip (top-left).
static const char *CURSOR_POINTER[] = {
    "o.......",
    "ofo.....",
    "oofo....",
    ".oofo...",
    "..oofo..",
    "...oofo.",
    "....oo..",
    ".....o..",
};

static void draw_cursor_pointer(Vector2 hotspot) {
    Color fill = {245, 240, 220, 255};
    Color outline = {30, 30, 30, 255};
    draw_cursor_sprite(CURSOR_POINTER, 8, 3, hotspot, fill, outline);
}

// Open hand — hotspot at fingertips (top row center).
static const char *CURSOR_HAND_OPEN[] = {
    "..o.o..",
    ".offo..",
    "offffo.",
    "offffo.",
    ".offo..",
    "..ooo..",
};

static void draw_cursor_hand_open(Vector2 hotspot) {
    Color fill = {245, 240, 220, 255};
    Color outline = {30, 30, 30, 255};
    float px = 3.0f;
    Vector2 origin = {hotspot.x - 3.5f * px, hotspot.y - 2.0f * px};
    draw_cursor_sprite(CURSOR_HAND_OPEN, 6, (int)px, origin, fill, outline);
}

// Closed grab — hotspot at center of fist.
static const char *CURSOR_HAND_CLOSED[] = {
    "..ooo..",
    ".offfo.",
    "offffo.",
    "oooffo.",
    ".offo..",
};

static void draw_cursor_hand_closed(Vector2 hotspot) {
    Color fill = {230, 210, 175, 255};
    Color outline = {30, 30, 30, 255};
    float px = 3.0f;
    Vector2 origin = {hotspot.x - 3.5f * px, hotspot.y - 2.5f * px};
    draw_cursor_sprite(CURSOR_HAND_CLOSED, 5, (int)px, origin, fill, outline);
}

static void draw_custom_cursor(const Game *game, const InputState *input, const AiState *ai) {
    Vector2 mouse = GetMousePosition();
    const Theme *t = theme_current();

    if (input->drag.active) {
        draw_cursor_hand_closed(mouse);
        return;
    }

    bool can_grab = false;
    if (ai_is_human_turn(ai, game) &&
        game->result != GAME_CHECKMATE && game->result != GAME_STALEMATE &&
        game->result != GAME_DRAW &&
        input->phase != INPUT_AWAITING_PROMOTION) {
        int sq = render_screen_to_square(mouse);
        if (sq >= 0) {
            Piece p = board_piece_at(&game->board, sq);
            can_grab = !piece_is_empty(p) && p.color == game->board.side_to_move;
        }
    }

    if (can_grab) {
        draw_cursor_hand_open(mouse);
    } else if (render_point_in_panel(mouse)) {
        Color fill = t->cursor_fill;
        Color outline = t->cursor_outline;
        draw_cursor_sprite(CURSOR_POINTER, 8, 3, mouse, fill, outline);
    } else {
        draw_cursor_pointer(mouse);
    }
}

/* --- Game-over overlay (win / draw screen) --- */

static void draw_game_over_overlay(const Game *game, const PieceAssets *assets) {
    GameResult r = game->result;
    if (r != GAME_CHECKMATE && r != GAME_STALEMATE && r != GAME_DRAW) {
        return;
    }

    const Theme *t = theme_current();
    int bw = layout.board_size;
    int bh = layout.window_height;

    DrawRectangle(0, 0, bw, bh, (Color){10, 12, 18, 175});

    int card_w = (int)(bw * 0.64f);
    int card_h = (int)(bh * 0.5f);
    int card_x = (bw - card_w) / 2;
    int card_y = (bh - card_h) / 2;
    Rectangle card = {(float)card_x, (float)card_y, (float)card_w, (float)card_h};

    DrawRectangle(card_x + 8, card_y + 12, card_w, card_h, (Color){0, 0, 0, 120});
    DrawRectangleRec(card, t->panel_bg);
    DrawRectangleLinesEx(card, 3, t->panel_accent);
    DrawRectangle(card_x, card_y, card_w, 8, t->panel_accent);

    int cx = card_x + card_w / 2;
    int y = card_y + (int)(card_h * 0.10f);

    const char *title;
    char subbuf[48];
    const char *subtitle;
    ChessColor winner = color_opposite(game->board.side_to_move);

    if (r == GAME_CHECKMATE) {
        title = "Checkmate!";
        snprintf(subbuf, sizeof(subbuf), "%s wins", winner == COLOR_WHITE ? "White" : "Black");
        subtitle = subbuf;

        float ks = card_h * 0.24f;
        draw_mini_piece(assets, KING, winner, (float)cx - ks / 2.0f, (float)y, ks);
        y += (int)ks + 4;
    } else if (r == GAME_STALEMATE) {
        title = "Stalemate";
        subtitle = "Draw \u2014 no legal moves";
        y += (int)(card_h * 0.06f);
    } else {
        title = "Draw";
        subtitle = "Repetition / 50-move rule";
        y += (int)(card_h * 0.06f);
    }

    int title_font = (int)(card_h * 0.17f);
    draw_centered_text(title, cx, y + title_font / 2, title_font, t->panel_accent);
    y += title_font + 8;

    int sub_font = (int)(card_h * 0.09f);
    draw_centered_text(subtitle, cx, y + sub_font / 2, sub_font, t->panel_text);
    y += sub_font + 20;

    int btn_w = (int)(card_w * 0.5f);
    int btn_h = (int)(card_h * 0.16f);
    Rectangle btn = {(float)(cx - btn_w / 2), (float)y, (float)btn_w, (float)btn_h};
    bool hover = CheckCollisionPointRec(GetMousePosition(), btn);
    DrawRectangleRec(btn, hover ? t->button_hover : t->button_active);
    DrawRectangleLinesEx(btn, 2, hover ? t->panel_accent : t->panel_border);
    draw_centered_text("Play Again", cx, (int)(btn.y + btn.height / 2),
                       (int)(btn_h * 0.42f), t->panel_text);
    y += btn_h + 12;

    int hint_font = (int)(card_h * 0.062f);
    draw_centered_text("Press R or click the board", cx, y + hint_font / 2,
                       hint_font, t->panel_text_dim);
}

void render_frame(const Game *game, const PieceAssets *assets, const InputState *input,
                  const AiState *ai) {
    const Theme *t = theme_current();

    BeginDrawing();
    ClearBackground(t->window_bg);

    draw_board_squares();
    draw_highlights(game, input);
    draw_pieces(game, assets, input);
    draw_dragged_piece(assets, &input->drag);
    draw_panel(game, assets, input->phase, ai);
    draw_game_over_overlay(game, assets);
    draw_custom_cursor(game, input, ai);

    EndDrawing();
}
