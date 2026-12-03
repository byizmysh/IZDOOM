/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "game.h"
#include "music.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <switch.h>
#include <sys/stat.h>

enum {
    FRAME_WIDTH = 1280, FRAME_HEIGHT = 720,
    AUDIO_BUFFERS = 3, AUDIO_FRAMES = IZ_AUDIO_RATE / 50, AUDIO_ALIGNMENT = 4096
};

static const char storage[] = "sdmc:/switch/izdoom";
static Framebuffer display;
static AudioOutBuffer audio[AUDIO_BUFFERS];
static _Alignas(AUDIO_ALIGNMENT) int16_t pcm[AUDIO_BUFFERS][AUDIO_ALIGNMENT / sizeof(int16_t)];
static bool audio_open;

static Result queue_audio(AudioOutBuffer *buffer)
{
    game_mix(buffer->buffer, AUDIO_FRAMES);
    armDCacheClean(buffer->buffer, buffer->data_size);
    return audoutAppendAudioOutBuffer(buffer);
}

static Result start_audio(void)
{
    Result rc = audoutInitialize();
    if (R_FAILED(rc)) return rc;
    audio_open = true;
    if (audoutGetSampleRate() != IZ_AUDIO_RATE || audoutGetChannelCount() != 2 ||
        audoutGetPcmFormat() != PcmFormat_Int16)
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);

    for (unsigned i = 0; i < AUDIO_BUFFERS; ++i) {
        audio[i] = (AudioOutBuffer){
            .buffer = pcm[i], .buffer_size = sizeof(pcm[i]),
            .data_size = AUDIO_FRAMES * 2 * sizeof(int16_t)
        };
        rc = queue_audio(&audio[i]);
        if (R_FAILED(rc)) return rc;
    }
    return audoutStartAudioOut();
}

static Result update_audio(void)
{
    for (unsigned i = 0; i < AUDIO_BUFFERS; ++i) {
        AudioOutBuffer *released = NULL;
        u32 count = 0;
        Result rc = audoutGetReleasedAudioOutBuffer(&released, &count);
        if (R_FAILED(rc) || count == 0) return rc;
        if (released != &audio[0] && released != &audio[1] && released != &audio[2])
            return MAKERESULT(Module_Libnx, LibnxError_BadInput);
        rc = queue_audio(released);
        if (R_FAILED(rc)) return rc;
    }
    return 0;
}

static uint32_t buttons(u64 raw)
{
    uint32_t result = 0;
    if (raw & HidNpadButton_Up) result |= IZ_UP;
    if (raw & HidNpadButton_Down) result |= IZ_DOWN;
    if (raw & HidNpadButton_Left) result |= IZ_LEFT;
    if (raw & HidNpadButton_Right) result |= IZ_RIGHT;
    if (raw & HidNpadButton_A) result |= IZ_ACCEPT | IZ_USE;
    if (raw & HidNpadButton_B) result |= IZ_BACK;
    if (raw & HidNpadButton_ZR) result |= IZ_FIRE;
    if (raw & HidNpadButton_ZL) result |= IZ_RUN;
    if (raw & HidNpadButton_L) result |= IZ_PREVIOUS_WEAPON;
    if (raw & HidNpadButton_R) result |= IZ_NEXT_WEAPON;
    if (raw & HidNpadButton_Plus) result |= IZ_MENU;
    if (raw & HidNpadButton_Minus) result |= IZ_MAP;
    return result;
}

static bool present(const uint8_t *frame)
{
    u32 stride;
    uint8_t *image = framebufferBegin(&display, &stride);
    if (!image) return false;

    uint32_t row[FRAME_WIDTH];
    uint16_t columns[FRAME_WIDTH];
    unsigned source_width = game_frame_width();
    unsigned view_width = source_width == IZ_GAME_WIDTH ? FRAME_HEIGHT * 4 / 3 : FRAME_WIDTH;
    unsigned bar_width = (FRAME_WIDTH - view_width) / 2;
    for (unsigned x = 0; x < view_width; ++x)
        columns[x] = x * source_width / view_width;
    for (unsigned x = 0; x < bar_width; ++x) {
        row[x] = 0xff000000;
        row[FRAME_WIDTH - 1 - x] = 0xff000000;
    }
    unsigned previous_row = IZ_GAME_HEIGHT;
    for (unsigned y = 0; y < FRAME_HEIGHT; ++y) {
        unsigned source_y = y * IZ_GAME_HEIGHT / FRAME_HEIGHT;
        if (source_y != previous_row) {
            const uint8_t *source = frame + source_y * source_width * 4;
            for (unsigned x = 0; x < view_width; ++x)
                memcpy(&row[bar_width + x], source + 4 * columns[x], sizeof(row[0]));
            previous_row = source_y;
        }
        memcpy(image + y * stride, row, sizeof(row));
    }
    framebufferEnd(&display);
    return true;
}

static void show_failure(const char *message, Result rc)
{
    consoleInit(NULL);
    printf("IZDOOM\n\n%s\n", message);
    if (rc) printf("libounce result: 0x%08x\n", rc);
    printf("\nPress + or B to return.\n");
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & (HidNpadButton_Plus | HidNpadButton_B)) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

int main(void)
{
    const char *failure = NULL;
    Result rc = 0;
    bool mounted_sd = false, mounted_romfs = false, have_display = false;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    if (!fsdevGetDeviceFileSystem("sdmc")) {
        rc = fsdevMountSdmc();
        if (R_FAILED(rc)) { failure = "Could not mount the SD card."; goto done; }
        mounted_sd = true;
    }
    if ((mkdir("sdmc:/switch", 0777) && errno != EEXIST) ||
        (mkdir(storage, 0777) && errno != EEXIST)) {
        failure = "Could not create the save directory.";
        goto done;
    }
    rc = romfsInit();
    if (R_FAILED(rc)) { failure = "Could not open the bundled game data."; goto done; }
    mounted_romfs = true;
    if (game_start("romfs:", storage) != GAME_RUNNING) {
        failure = "Could not start the game. Check the NRO file.";
        goto done;
    }
    rc = framebufferCreate(&display, nwindowGetDefault(), FRAME_WIDTH, FRAME_HEIGHT, PIXEL_FORMAT_RGBA_8888, 2);
    if (R_FAILED(rc)) { failure = "Could not open the display."; goto done; }
    have_display = true;
    rc = framebufferMakeLinear(&display);
    if (R_FAILED(rc)) { failure = "Could not initialize the display."; goto done; }

    PadState pad;
    padInitializeDefault(&pad);
    uint32_t pressed = 0;
    const u64 step = armGetSystemTickFreq() / IZ_GAME_RATE;
    u64 deadline = armGetSystemTick();
    bool audio_started = false;
    while (appletMainLoop()) {
        AppletFocusState focus = appletGetFocusState();
        if (focus == AppletFocusState_Background || focus == AppletFocusState_OutOfFocus) {
            pressed = 0;
            svcSleepThread(20000000);
            continue;
        }
        padUpdate(&pad);
        pressed |= buttons(padGetButtonsDown(&pad));
        u64 now = armGetSystemTick();

        if (now >= deadline) {
            // Skip excess catch-up after suspend or a long display stall.
            if (now - deadline >= 3 * step) deadline = now;
            uint32_t held = buttons(padGetButtons(&pad));
            HidAnalogStickState left = padGetStickPos(&pad, 0);
            HidAnalogStickState right = padGetStickPos(&pad, 1);
            GameStatus status = game_tick_stick(held, pressed, left.x, left.y, right.x);
            pressed = 0;
            deadline += step;
            if (status != GAME_RUNNING) {
                if (status == GAME_ERROR) failure = "The game stopped unexpectedly.";
                break;
            }
            if (!audio_started) {
                rc = start_audio();
                if (R_FAILED(rc)) { failure = "Could not start audio."; break; }
                audio_started = true;
            }
            if (!present(game_frame())) { failure = "Could not present the game frame."; break; }
        }
        if (audio_started) {
            rc = update_audio();
            if (R_FAILED(rc)) { failure = "Audio playback stopped."; break; }
        }
        svcSleepThread(4000000);
    }

done:
    if (audio_open) {
        audoutStopAudioOut();
        audoutExit();
    }
    if (have_display) framebufferClose(&display);
    game_close();
    if (mounted_romfs) romfsExit();
    if (mounted_sd) fsdevUnmountDevice("sdmc");
    if (failure) {
        show_failure(failure, rc);
        return 1;
    }
    return 0;
}
