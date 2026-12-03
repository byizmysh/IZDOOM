/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef IZDOOM_MUSIC_H
#define IZDOOM_MUSIC_H

#include <stdbool.h>
#include <stdint.h>

enum { IZ_AUDIO_RATE = 48000, IZ_MUSIC_BLOCK_FRAMES = 16 };

typedef struct {
    uint8_t *bank;
    unsigned count;
    unsigned track;
    const uint8_t *data;
    uint32_t frames;
    uint32_t position;
    uint32_t cached_block;
    int16_t samples[IZ_MUSIC_BLOCK_FRAMES];
    int previous;
    bool interpolate;
} Music;

bool music_open(Music *music, const char *path);
void music_close(Music *music);
void music_select(Music *music, unsigned track);
int music_sample(Music *music, bool loop);

#endif
