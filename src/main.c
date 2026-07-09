/**
 * @file main.c
 * @brief Application entry point and main loop.
 */
#include <raylib.h>
#include "game.h"
#include "render.h"
#include "input.h"
#include "sound.h"
#include "ai.h"
#include "engine.h"
#include "theme.h"

int main(void) {
    render_layout_init();
    theme_init();

    InitWindow(render_window_width(), render_window_height(), "Chess");
    SetTargetFPS(60);
    render_cursor_init();
    sound_init();
    engine_init();

    Game game;
    InputState input;
    PieceAssets assets;
    AiState ai;

    ai_init(&ai);
    game_reset(&game);
    input_reset(&input);
    piece_assets_init(&assets);
    piece_assets_try_load_textures(&assets, "assets/pieces");

    while (!WindowShouldClose()) {
        render_layout_handle_input();
        if (ai_should_move(&ai, &game)) {
            ai_update(&ai, &game, &input);
        } else {
            input_handle_frame(&input, &game, &ai);
        }
        render_frame(&game, &assets, &input, &ai);
    }

    piece_assets_unload(&assets);
    engine_shutdown();
    sound_shutdown();
    CloseWindow();
    return 0;
}
