/**
 * @file sound.c
 * @brief Procedurally generated sound effects via raylib audio.
 */
#include "sound.h"
#include <math.h>
#include <raylib.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_RATE 44100
#define MASTER_GAIN 0.42f

static float soft_noise(unsigned int i) {
    return ((float)((i * 1103515245u + 12345u) & 0x7fff) / 16384.0f) - 1.0f;
}

static Sound s_sounds[SFX_COUNT];
static bool s_ready = false;
static bool s_muted = false;

static float envelope(float t, float duration, float attack, float release) {
    if (t < 0.0f) {
        return 0.0f;
    }
    if (t < attack) {
        return t / attack;
    }
    if (t > duration - release) {
        float tail = duration - t;
        return tail > 0.0f ? tail / release : 0.0f;
    }
    return 1.0f;
}

static short *alloc_samples(unsigned int frames) {
    size_t bytes = (size_t)frames * sizeof(short);
    short *samples = (short *)malloc(bytes);
    if (samples) {
        memset(samples, 0, bytes);
    }
    return samples;
}

static Sound make_sound_from_builder(unsigned int frames,
                                     void (*fill)(short *out, unsigned int frames)) {
    short *samples = alloc_samples(frames);
    Sound none = {0};
    if (!samples) {
        return none;
    }

    fill(samples, frames);

    Wave wave = {
        .frameCount = frames,
        .sampleRate = SAMPLE_RATE,
        .sampleSize = 16,
        .channels = 1,
        .data = samples
    };

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static void fill_select(short *out, unsigned int frames) {
    const float duration = 0.06f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.003f, 0.025f);
        float s = sinf(2.0f * PI * 880.0f * t) * 0.55f +
                  sinf(2.0f * PI * 1320.0f * t) * 0.25f;
        out[i] = (short)(s * env * 32767.0f * MASTER_GAIN);
    }
}

static void fill_move(short *out, unsigned int frames) {
    const float duration = 0.09f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.002f, 0.04f);
        float tone = sinf(2.0f * PI * 320.0f * t) * 0.7f;
        float knock = sinf(2.0f * PI * 120.0f * t) * 0.35f;
        float click = soft_noise(i) * 0.08f * env;
        float s = (tone + knock + click) * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static void fill_capture(short *out, unsigned int frames) {
    const float duration = 0.14f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.001f, 0.06f);
        float freq = 280.0f - t * 520.0f;
        if (freq < 60.0f) {
            freq = 60.0f;
        }
        float thud = sinf(2.0f * PI * freq * t);
        float crack = soft_noise(i) * 0.35f;
        float boom = sinf(2.0f * PI * 45.0f * t) * 0.6f;
        float s = (thud * 0.6f + boom + crack) * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN * 1.15f);
    }
}

static void fill_castle(short *out, unsigned int frames) {
    const float duration = 0.16f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.002f, 0.05f);
        float hit = 0.0f;
        if (t < 0.045f) {
            hit = sinf(2.0f * PI * 360.0f * t) + sinf(2.0f * PI * 540.0f * t) * 0.4f;
        } else {
            float t2 = t - 0.055f;
            hit = sinf(2.0f * PI * 260.0f * t2) * (t2 > 0.0f ? 0.85f : 0.0f);
        }
        float s = hit * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static void fill_check(short *out, unsigned int frames) {
    const float duration = 0.22f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.004f, 0.08f);
        float freq = 420.0f + t * 480.0f;
        float s = sinf(2.0f * PI * freq * t) * 0.8f +
                  sinf(2.0f * PI * (freq * 1.5f) * t) * 0.2f;
        s *= env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static void fill_checkmate(short *out, unsigned int frames) {
    const float duration = 0.55f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.008f, 0.15f);
        float a = sinf(2.0f * PI * 392.0f * t);
        float b = sinf(2.0f * PI * 523.25f * t);
        float c = sinf(2.0f * PI * 659.25f * t);
        float d = sinf(2.0f * PI * 783.99f * t) * (t > 0.15f ? 1.0f : 0.0f);
        float s = (a + b + c + d) / 4.0f * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN * 1.25f);
    }
}

static void fill_stalemate(short *out, unsigned int frames) {
    const float duration = 0.3f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.01f, 0.12f);
        float freq = 350.0f - t * 180.0f;
        float s = sinf(2.0f * PI * freq * t) * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN * 0.85f);
    }
}

static void fill_promote(short *out, unsigned int frames) {
    const float duration = 0.28f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.004f, 0.1f);
        float freq = 440.0f + t * 700.0f;
        float s = sinf(2.0f * PI * freq * t) * 0.7f +
                  sinf(2.0f * PI * (freq * 2.0f) * t) * 0.15f;
        s *= env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static void fill_invalid(short *out, unsigned int frames) {
    const float duration = 0.1f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.002f, 0.04f);
        float s = sinf(2.0f * PI * 110.0f * t) * 0.8f + soft_noise(i) * 0.15f;
        s *= env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN * 0.75f);
    }
}

static void fill_game_start(short *out, unsigned int frames) {
    const float duration = 0.28f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.008f, 0.08f);
        float a = sinf(2.0f * PI * 261.63f * t) * (t < 0.14f ? 1.0f : 0.0f);
        float b = sinf(2.0f * PI * 329.63f * t) * (t > 0.08f && t < 0.22f ? 1.0f : 0.0f);
        float c = sinf(2.0f * PI * 392.0f * t) * (t > 0.16f ? 1.0f : 0.0f);
        float s = (a * 0.5f + b * 0.35f + c * 0.4f) * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static void fill_hint(short *out, unsigned int frames) {
    const float duration = 0.18f;
    for (unsigned int i = 0; i < frames; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = envelope(t, duration, 0.004f, 0.06f);
        float a = sinf(2.0f * PI * 660.0f * t);
        float b = sinf(2.0f * PI * 880.0f * t) * (t > 0.05f ? 1.0f : 0.0f);
        float s = (a * 0.5f + b * 0.5f) * env;
        out[i] = (short)(s * 32767.0f * MASTER_GAIN);
    }
}

static unsigned int frames_for_duration(float seconds) {
    return (unsigned int)(seconds * (float)SAMPLE_RATE);
}

void sound_init(void) {
    if (s_ready) {
        return;
    }

    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return;
    }

    s_sounds[SFX_SELECT] = make_sound_from_builder(frames_for_duration(0.05f), fill_select);
    s_sounds[SFX_MOVE] = make_sound_from_builder(frames_for_duration(0.07f), fill_move);
    s_sounds[SFX_CAPTURE] = make_sound_from_builder(frames_for_duration(0.11f), fill_capture);
    s_sounds[SFX_CASTLE] = make_sound_from_builder(frames_for_duration(0.14f), fill_castle);
    s_sounds[SFX_CHECK] = make_sound_from_builder(frames_for_duration(0.18f), fill_check);
    s_sounds[SFX_CHECKMATE] = make_sound_from_builder(frames_for_duration(0.45f), fill_checkmate);
    s_sounds[SFX_STALEMATE] = make_sound_from_builder(frames_for_duration(0.25f), fill_stalemate);
    s_sounds[SFX_PROMOTE] = make_sound_from_builder(frames_for_duration(0.22f), fill_promote);
    s_sounds[SFX_INVALID] = make_sound_from_builder(frames_for_duration(0.08f), fill_invalid);
    s_sounds[SFX_GAME_START] = make_sound_from_builder(frames_for_duration(0.28f), fill_game_start);
    s_sounds[SFX_HINT] = make_sound_from_builder(frames_for_duration(0.18f), fill_hint);

    s_ready = true;
}

void sound_shutdown(void) {
    if (!s_ready) {
        return;
    }

    for (int i = 0; i < SFX_COUNT; i++) {
        if (s_sounds[i].frameCount > 0) {
            UnloadSound(s_sounds[i]);
        }
    }

    CloseAudioDevice();
    s_ready = false;
}

void sound_play(SfxId id) {
    if (s_muted || !s_ready || id < 0 || id >= SFX_COUNT) {
        return;
    }
    if (s_sounds[id].frameCount == 0) {
        return;
    }
    PlaySound(s_sounds[id]);
}

void sound_on_move(bool captured, bool castled, bool promoted) {
    if (promoted) {
        sound_play(SFX_PROMOTE);
    } else if (castled) {
        sound_play(SFX_CASTLE);
    } else if (captured) {
        sound_play(SFX_CAPTURE);
    } else {
        sound_play(SFX_MOVE);
    }
}

void sound_on_game_result(GameResult result) {
    switch (result) {
    case GAME_CHECKMATE:
        sound_play(SFX_CHECKMATE);
        break;
    case GAME_STALEMATE:
        sound_play(SFX_STALEMATE);
        break;
    case GAME_DRAW:
        sound_play(SFX_STALEMATE);
        break;
    case GAME_CHECK:
        sound_play(SFX_CHECK);
        break;
    default:
        break;
    }
}

bool sound_is_muted(void) {
    return s_muted;
}

void sound_toggle_muted(void) {
    s_muted = !s_muted;
}
