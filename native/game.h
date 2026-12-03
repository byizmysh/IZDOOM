/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef IZDOOM_GAME_H
#define IZDOOM_GAME_H

#include <stddef.h>
#include <stdint.h>

enum { IZ_GAME_WIDTH = 320, IZ_GAME_WIDE_WIDTH = 428, IZ_GAME_HEIGHT = 200, IZ_GAME_RATE = 35 };

enum {
    IZ_UP = 1u << 0, IZ_DOWN = 1u << 1, IZ_LEFT = 1u << 2, IZ_RIGHT = 1u << 3,
    IZ_STRAFE_LEFT = 1u << 4, IZ_STRAFE_RIGHT = 1u << 5, IZ_RUN = 1u << 6,
    IZ_FIRE = 1u << 7, IZ_USE = 1u << 8, IZ_ACCEPT = 1u << 9,
    IZ_BACK = 1u << 10, IZ_MENU = 1u << 11, IZ_MAP = 1u << 12,
    IZ_NEXT_WEAPON = 1u << 13, IZ_PREVIOUS_WEAPON = 1u << 14
};

typedef enum { GAME_RUNNING, GAME_EXIT, GAME_ERROR } GameStatus;

GameStatus game_start(const char *assets, const char *storage);
GameStatus game_tick(uint32_t held, uint32_t pressed, int turn);
GameStatus game_tick_stick(uint32_t held, uint32_t pressed, int left_x, int left_y, int right_x);
const uint8_t *game_frame(void);
unsigned game_frame_width(void);
void game_mix(int16_t *samples, size_t frames);
void game_close(void);

#endif
