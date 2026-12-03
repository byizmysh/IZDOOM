/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "music.h"

#include <stdio.h>
#include <stdlib.h>

enum { HEADER_BYTES = 4096, TRACK_TABLE = 64, TRACK_BYTES = 16, BLOCK_BYTES = 12 };
static const int steps[] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37,
    41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
    190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500,
    20350, 22385, 24623, 27086, 29794, 32767
};
static const int index_delta[] = {-1, -1, -1, -1, 2, 4, 6, 8};

static uint32_t read_le32(const uint8_t *data)
{
    return data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static int clamp(int value, int lo, int hi)
{
    return value < lo ? lo : value > hi ? hi : value;
}

bool music_open(Music *music, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;

    bool ok = false;
    uint8_t header[HEADER_BYTES];
    if (fread(header, 1, sizeof(header), file) != sizeof(header)) goto done;
    uint32_t size = read_le32(header + 16);
    unsigned count = read_le32(header + 12);
    if (read_le32(header) != 0x444d4231 || read_le32(header + 4) != 1 ||
        read_le32(header + 8) * 2u != IZ_AUDIO_RATE ||
        read_le32(header + 20) != IZ_MUSIC_BLOCK_FRAMES || read_le32(header + 24) != BLOCK_BYTES ||
        size < HEADER_BYTES || size > 32u * 1024 * 1024 ||
        count <= 1 || count > (HEADER_BYTES - TRACK_TABLE) / TRACK_BYTES) goto done;

    for (unsigned track = 1; track < count; ++track) {
        const uint8_t *entry = header + TRACK_TABLE + track * TRACK_BYTES;
        uint32_t offset = read_le32(entry);
        uint32_t frames = read_le32(entry + 4);
        uint64_t blocks = ((uint64_t)frames + IZ_MUSIC_BLOCK_FRAMES - 1) / IZ_MUSIC_BLOCK_FRAMES;
        if ((offset || frames) && (!frames || offset < HEADER_BYTES || offset > size ||
                                  blocks > (size - offset) / BLOCK_BYTES)) goto done;
    }

    music->bank = malloc(size);
    if (!music->bank) goto done;
    if (fseek(file, 0, SEEK_SET) || fread(music->bank, 1, size, file) != size) {
        music_close(music);
        goto done;
    }
    music->count = count;
    ok = true;

done:
    fclose(file);
    return ok;
}

void music_close(Music *music)
{
    free(music->bank);
    *music = (Music){0};
}

void music_select(Music *music, unsigned track)
{
    if (track == music->track) return;
    music->track = track;
    music->position = 0;
    music->cached_block = UINT32_MAX;
    music->interpolate = false;
    music->frames = 0;
    music->data = NULL;
    if (!track || track >= music->count) return;
    const uint8_t *entry = music->bank + TRACK_TABLE + track * TRACK_BYTES;
    music->frames = read_le32(entry + 4);
    music->data = music->bank + read_le32(entry);
}

static int source_sample(Music *music, uint32_t position)
{
    uint32_t block = position / IZ_MUSIC_BLOCK_FRAMES;
    if (block != music->cached_block) {
        const uint8_t *data = music->data + block * BLOCK_BYTES;
        int predictor = (int16_t)(data[0] | data[1] << 8);
        int index = clamp(data[2], 0, 88);
        music->samples[0] = predictor;
        for (unsigned i = 1; i < IZ_MUSIC_BLOCK_FRAMES; ++i) {
            unsigned nibble = (data[4 + (i - 1) / 2] >> (((i - 1) % 2) * 4)) & 15;
            int step = steps[index];
            int delta = (step >> 3) + ((nibble & 4) ? step : 0) +
                        ((nibble & 2) ? step >> 1 : 0) + ((nibble & 1) ? step >> 2 : 0);
            predictor = clamp(predictor + ((nibble & 8) ? -delta : delta), INT16_MIN, INT16_MAX);
            index = clamp(index + index_delta[nibble & 7], 0, 88);
            music->samples[i] = predictor;
        }
        music->cached_block = block;
    }
    return music->samples[position % IZ_MUSIC_BLOCK_FRAMES];
}

int music_sample(Music *music, bool loop)
{
    if (!music->frames) return 0;
    if (music->position == music->frames && loop) music->position = 0;
    int next = music->position < music->frames ? source_sample(music, music->position) : 0;
    if (music->interpolate) {
        music->interpolate = false;
        return (music->previous + next) / 2;
    }
    if (music->position == music->frames) return 0;
    music->interpolate = true;
    music->previous = next;
    ++music->position;
    return next;
}
