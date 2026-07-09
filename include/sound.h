/**
 * @file sound.h
 * @brief Procedural sound effects (no external audio files required).
 */

#ifndef SOUND_H
#define SOUND_H

#include "types.h"

/** Sound effect identifiers. */
typedef enum {
    SFX_SELECT,
    SFX_MOVE,
    SFX_CAPTURE,
    SFX_CASTLE,
    SFX_CHECK,
    SFX_CHECKMATE,
    SFX_STALEMATE,
    SFX_PROMOTE,
    SFX_INVALID,
    SFX_GAME_START,
    SFX_HINT,
    SFX_COUNT
} SfxId;

/** Initialize audio device and generate all sound effects. */
void sound_init(void);

/** Release sounds and close the audio device. */
void sound_shutdown(void);

/** Play a one-shot sound effect. */
void sound_play(SfxId id);

/**
 * @brief Play move feedback after a successful apply.
 * @param captured True if the move captured a piece (including en passant).
 * @param castled  True if the move was castling.
 * @param promoted True if the move included pawn promotion.
 */
void sound_on_move(bool captured, bool castled, bool promoted);

/** @brief Play result feedback (check / mate / stalemate). */
void sound_on_game_result(GameResult result);

/** @brief True when sound effects are muted. */
bool sound_is_muted(void);

/** @brief Toggle mute on/off. */
void sound_toggle_muted(void);

#endif
