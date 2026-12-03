/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "game.h"
#include "music.h"

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void apply_analog_movement(int running, int *forward, int *side);
enum {
    IZ_GAME_SIDE_WIDTH = (IZ_GAME_WIDE_WIDTH - IZ_GAME_WIDTH) / 2,
    MENU_SHADE = 16,
};
static int iz_widescreen;
static bool iz_wide_rendered;
static bool iz_wide_frame_valid;
static uint8_t iz_wide_view[IZ_GAME_WIDE_WIDTH * IZ_GAME_HEIGHT];
static uint8_t iz_wide_back[IZ_GAME_WIDE_WIDTH * IZ_GAME_HEIGHT];
static _Alignas(short) uint8_t iz_wide_frame[IZ_GAME_WIDE_WIDTH * IZ_GAME_HEIGHT];
static void iz_compose_wide_frame(bool show_level);

#define DOOM_IMPLEMENTATION
#define DOOM_IMPLEMENT_PRINT
#define DOOM_IMPLEMENT_MALLOC
#define DOOM_IMPLEMENT_FILE_IO
#include <PureDOOM.h>

static Music music;
static char wad_dir[512], save_dir[512];
static jmp_buf exit_point;
static uint32_t game_ticks, previous_keys;
static int stick_side, stick_forward;
static const short *sfx_buffer;
static unsigned sfx_position = SAMPLECOUNT, sfx_phase;

static void engine_time(int *seconds, int *microseconds)
{
    *seconds = 1 + game_ticks / IZ_GAME_RATE;
    *microseconds = ((game_ticks % IZ_GAME_RATE) * 1000000 + IZ_GAME_RATE - 1) / IZ_GAME_RATE;
}

static char *engine_env(const char *name)
{
    if (!strcmp(name, "DOOMWADDIR")) return wad_dir;
    if (!strcmp(name, "HOME")) return save_dir;
    return NULL;
}

static void *engine_open(const char *filename, const char *mode)
{
    if (strncmp(filename, "doomsav", 7) != 0) return fopen(filename, mode);
    char path[544];
    int length = snprintf(path, sizeof(path), "%s/%s", save_dir, filename);
    if (length < 0 || (size_t)length >= sizeof(path)) return NULL;
    return fopen(path, mode);
}

static void engine_exit(int code)
{
    longjmp(exit_point, code == 0 ? GAME_EXIT : GAME_ERROR);
}

GameStatus game_start(const char *assets, const char *storage)
{
    if (strlen(assets) >= sizeof(wad_dir) || strlen(storage) >= sizeof(save_dir)) return GAME_ERROR;
    strcpy(wad_dir, assets);
    strcpy(save_dir, storage);

    char path[sizeof(wad_dir) + 32];
    snprintf(path, sizeof(path), "%s/doom1.wad", assets);
    FILE *wad = fopen(path, "rb");
    if (!wad) return GAME_ERROR;
    fclose(wad);

    snprintf(path, sizeof(path), "%s/music-bank.bin", assets);
    if (!music_open(&music, path)) return GAME_ERROR;

    int status = setjmp(exit_point);
    if (status) return (GameStatus)status;
    doom_set_file_io(engine_open, doom_close_impl, doom_read_impl, doom_write_impl,
                     doom_seek_impl, doom_tell_impl, doom_eof_impl);
    doom_set_gettime(engine_time);
    doom_set_getenv(engine_env);
    doom_set_exit(engine_exit);
    doom_set_default_int("sfx_volume", 15);
    doom_set_default_int("music_volume", 8);
    doom_set_default_int("snd_channels", NUM_CHANNELS);
    doom_set_default_int("mouse_move", 0);
    static char *arguments[] = {"izdoom"};
    doom_init(1, arguments, DOOM_FLAG_MENU_DARKEN_BG);
    singletics = true;
    return GAME_RUNNING;
}

static void key_event(doom_key_t key, bool down)
{
    if (down) doom_key_down(key);
    else doom_key_up(key);
}

static doom_key_t next_weapon_key(int direction)
{
    const player_t *player = &players[consoleplayer];
    // DOOM selects the chainsaw through the fist's number key.
    static const weapontype_t selectable[] = {wp_fist, wp_pistol, wp_shotgun, wp_chaingun, wp_missile};
    const int count = sizeof(selectable) / sizeof(*selectable);
    weapontype_t current = player->pendingweapon == wp_nochange ? player->readyweapon : player->pendingweapon;
    int index = 0;
    for (int i = 0; i < count; ++i)
        if (selectable[i] == current) index = i;
    for (int i = 1; i < count; ++i) {
        int next = (index + i * direction + count) % count;
        if (player->weaponowned[selectable[next]])
            return DOOM_KEY_1 + selectable[next];
    }
    return DOOM_KEY_UNKNOWN;
}

static void tap_key(doom_key_t key)
{
    doom_key_down(key);
    doom_key_up(key);
}

static int movement_from_axis(int axis, int full_speed)
{
    return axis * full_speed * 4 / (INT16_MAX * 5);
}

static void apply_analog_movement(int running, int *forward, int *side)
{
    if (gamekeydown[key_up] || gamekeydown[key_down] ||
        gamekeydown[key_strafeleft] || gamekeydown[key_straferight]) return;

    *forward += movement_from_axis(stick_forward, forwardmove[running]);
    *side += movement_from_axis(stick_side, sidemove[running]);
}

static void normalize_stick(int x, int y)
{
    const float limit = INT16_MAX;
    const float deadzone = 6500;
    float length = sqrtf((float)x * x + (float)y * y);
    stick_side = stick_forward = 0;
    if (length <= deadzone) return;

    float magnitude = fminf(length, limit);
    float scale = (magnitude - deadzone) / (limit - deadzone) * (limit / length);
    stick_side = (int)(x * scale);
    stick_forward = (int)(y * scale);
}

static uint32_t stick_menu_key(int x, int y)
{
    if (abs(x) > abs(y)) {
        if (x > 10500) return IZ_RIGHT;
        if (x < -10500) return IZ_LEFT;
    } else {
        if (y > 10500) return IZ_UP;
        if (y < -10500) return IZ_DOWN;
    }
    return 0;
}

static GameStatus tick(uint32_t held, uint32_t pressed, int turn, int left_x, int left_y)
{
    int status = setjmp(exit_point);
    if (status) return (GameStatus)status;

    bool menu = menuactive || messageToPrint;
    bool title = gamestate == GS_DEMOSCREEN || demoplayback;
    uint32_t keys = (held | pressed) & (IZ_UP | IZ_DOWN | IZ_LEFT | IZ_RIGHT);
    if (!keys && (menu || title)) keys = stick_menu_key(left_x, left_y);
    if (!menu && !title && gamestate == GS_LEVEL)
        normalize_stick(left_x, left_y);
    else
        stick_side = stick_forward = 0;
    if (!menu && !title) {
        keys |= (held | pressed) & (IZ_STRAFE_LEFT | IZ_STRAFE_RIGHT | IZ_FIRE | IZ_USE);
        keys |= held & IZ_RUN;
    }

    static const doom_key_t mappings[] = {
        DOOM_KEY_UP_ARROW, DOOM_KEY_DOWN_ARROW, DOOM_KEY_LEFT_ARROW, DOOM_KEY_RIGHT_ARROW,
        DOOM_KEY_COMMA, DOOM_KEY_PERIOD, DOOM_KEY_SHIFT, DOOM_KEY_CTRL, DOOM_KEY_SPACE
    };
    for (unsigned i = 0; i < sizeof(mappings) / sizeof(*mappings); ++i) {
        uint32_t mask = 1u << i;
        if ((keys ^ previous_keys) & mask) key_event(mappings[i], (keys & mask) != 0);
    }
    previous_keys = keys;

    if (pressed & IZ_MENU) tap_key(DOOM_KEY_ESCAPE);
    else if ((pressed & IZ_BACK) && menu)
        tap_key(saveStringEnter ? DOOM_KEY_ESCAPE : DOOM_KEY_BACKSPACE);
    else if ((pressed & IZ_ACCEPT) && (menu || title))
        tap_key(menu ? DOOM_KEY_ENTER : DOOM_KEY_ESCAPE);
    if ((pressed & IZ_MAP) && !menu && !title && gamestate == GS_LEVEL)
        tap_key(DOOM_KEY_TAB);
    if (turn && !menu && !title && gamestate == GS_LEVEL)
        doom_mouse_move(turn, 0);

    doom_key_t weapon = DOOM_KEY_UNKNOWN;
    if (!menu && !title && gamestate == GS_LEVEL && !is_wiping_screen &&
        (pressed & (IZ_NEXT_WEAPON | IZ_PREVIOUS_WEAPON)))
        weapon = next_weapon_key((pressed & IZ_PREVIOUS_WEAPON) ? -1 : 1);
    if (weapon != DOOM_KEY_UNKNOWN) doom_key_down(weapon);
    ++game_ticks;
    doom_force_update();
    if (weapon != DOOM_KEY_UNKNOWN) doom_key_up(weapon);
    return GAME_RUNNING;
}

GameStatus game_tick(uint32_t held, uint32_t pressed, int turn)
{
    return tick(held, pressed, turn, 0, 0);
}

GameStatus game_tick_stick(uint32_t held, uint32_t pressed, int left_x, int left_y, int right_x)
{
    const int deadzone = 6500;
    int turn = 0;
    if (right_x > deadzone) turn = (right_x - deadzone) * 4 / (210 * 5);
    if (right_x < -deadzone) turn = (right_x + deadzone) * 4 / (210 * 5);
    return tick(held, pressed, turn, left_x, left_y);
}

static uint32_t frame_color(uint8_t index)
{
    const uint8_t *color = screen_palette + 3 * index;
    return 0xff000000 | color[0] | (uint32_t)color[1] << 8 | (uint32_t)color[2] << 16;
}

static void iz_compose_wide_frame(bool show_level)
{
    const uint8_t *shade = menuactive && !messageToPrint ? colormaps + MENU_SHADE * 256 : NULL;
    int left = automapactive ? 0 : viewwindowx;
    int top = automapactive ? 0 : viewwindowy;
    int height = automapactive ? IZ_GAME_HEIGHT - SBARHEIGHT : viewheight;
    for (int y = 0; y < IZ_GAME_HEIGHT; ++y) {
        int offset = y * IZ_GAME_WIDE_WIDTH;
        uint8_t *row = iz_wide_frame + offset;
        // The engine has already drawn the scene and WAD overlays in the center.
        memcpy(row + IZ_GAME_SIDE_WIDTH, screens[0] + y * IZ_GAME_WIDTH, IZ_GAME_WIDTH);
        for (int x = 0; x < IZ_GAME_SIDE_WIDTH; ++x) {
            int right = IZ_GAME_WIDE_WIDTH - 1 - x;
            if (!show_level) {
                row[x] = row[right] = 0;
                continue;
            }
            const uint8_t *source = y >= top && y < top + height && x >= left
                ? iz_wide_view : iz_wide_back;
            uint8_t first = source[offset + x], last = source[offset + right];
            row[x] = shade ? shade[first] : first;
            row[right] = shade ? shade[last] : last;
        }
    }
}

const uint8_t *game_frame(void)
{
    if (!iz_widescreen) return doom_get_framebuffer(4);

    static uint32_t wide[IZ_GAME_WIDE_WIDTH * IZ_GAME_HEIGHT];
    uint32_t palette[256];
    for (unsigned i = 0; i < 256; ++i)
        palette[i] = frame_color(i);
    for (size_t i = 0; i < sizeof(iz_wide_frame); ++i)
        wide[i] = palette[iz_wide_frame[i]];
    return (const uint8_t *)wide;
}

unsigned game_frame_width(void)
{
    return iz_widescreen ? IZ_GAME_WIDE_WIDTH : IZ_GAME_WIDTH;
}

void game_mix(int16_t *samples, size_t frames)
{
    music_select(&music, mus_playing_s_sound ? (unsigned)(mus_playing_s_sound - S_music) : 0);
    int volume = snd_MusicVolume < 0 ? 0 : snd_MusicVolume > 15 ? 15 : snd_MusicVolume;
    for (size_t i = 0; i < frames; ++i) {
        if (sfx_position == SAMPLECOUNT) {
            sfx_buffer = doom_get_sound_buffer();
            sfx_position = 0;
        }
        int song = mus_playing ? music_sample(&music, mus_loop) * volume / 15 : 0;
        for (unsigned channel = 0; channel < 2; ++channel) {
            int value = sfx_buffer[2 * sfx_position + channel] + song;
            samples[2 * i + channel] = value > INT16_MAX ? INT16_MAX : value < INT16_MIN ? INT16_MIN : value;
        }
        sfx_phase += DOOM_SAMPLERATE;
        if (sfx_phase >= IZ_AUDIO_RATE) {
            sfx_phase -= IZ_AUDIO_RATE;
            ++sfx_position;
        }
    }
}

void game_close(void)
{
    music_close(&music);
}
