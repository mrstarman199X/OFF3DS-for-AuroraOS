/* OFF AuroraOS platform bridge implementation.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "off_aurora_platform.h"
#include <aurora_app.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char game_directory[512];

static Screen aurora_screen(int screen) {
    return screen == OFF_SCREEN_BOTTOM ? SCREEN_BOTTOM : SCREEN_TOP;
}

static uint32_t map_keys(uint32_t keys) {
    uint32_t out = 0;
    if (keys & KEY_UP) out |= OFF_KEY_UP;
    if (keys & KEY_DOWN) out |= OFF_KEY_DOWN;
    if (keys & KEY_LEFT) out |= OFF_KEY_LEFT;
    if (keys & KEY_RIGHT) out |= OFF_KEY_RIGHT;
    if (keys & KEY_A) out |= OFF_KEY_A;
    if (keys & KEY_B) out |= OFF_KEY_B;
    if (keys & KEY_X) out |= OFF_KEY_X;
    if (keys & KEY_Y) out |= OFF_KEY_Y;
    if (keys & KEY_START) out |= OFF_KEY_START;
    if (keys & KEY_SELECT) out |= OFF_KEY_SELECT;
    if (keys & KEY_L) out |= OFF_KEY_L;
    if (keys & KEY_R) out |= OFF_KEY_R;
    return out;
}

int off_platform_begin_frame(void) {
    return app_loop() ? 1 : 0;
}
void off_platform_present(void) {
    /* AuroraOS presents at app_loop(); this is an explicit engine boundary. */
}
uint32_t off_platform_millis(void) { return sys_millis(); }
void off_platform_sleep(uint32_t ms) { sys_sleep(ms); }
uint32_t off_platform_keys_down(void) { return map_keys(hid_keys_down()); }
uint32_t off_platform_keys_held(void) { return map_keys(hid_keys_held()); }
int off_platform_touch(int *x, int *y) {
    if (!hid_touch_held()) return 0;
    if (x) *x = hid_touch_x();
    if (y) *y = hid_touch_y();
    return 1;
}
int off_platform_screen_width(int screen) {
    return gfx_width(aurora_screen(screen));
}
int off_platform_screen_height(int screen) { (void)screen; return 240; }
void off_platform_clear(int screen, uint32_t rgb) {
    gfx_clear(aurora_screen(screen), rgb & 0x00ffffffu);
}
void off_platform_blit_rgb565(int screen, const uint16_t *pixels,
                              int width, int height, int pitch) {
    int x, y, sw, sh;
    uint8_t *fb;
    Screen s = aurora_screen(screen);
    if (!pixels || width <= 0 || height <= 0 || pitch < width) return;
    sw = gfx_width(s);
    sh = 240;
    fb = gfx_framebuffer(s);
    if (!fb) return;
    if (width > sw) width = sw;
    if (height > sh) height = sh;
    for (x = 0; x < width; ++x) {
        for (y = 0; y < height; ++y) {
            uint16_t p = pixels[y * pitch + x];
            size_t at = ((size_t)x * 240u + (size_t)(239 - y)) * 3u;
            fb[at + 0] = (uint8_t)((p & 31u) * 255u / 31u);
            fb[at + 1] = (uint8_t)(((p >> 5) & 63u) * 255u / 63u);
            fb[at + 2] = (uint8_t)(((p >> 11) & 31u) * 255u / 31u);
        }
    }
    gfx_mark(s);
}
int off_platform_set_game_directory(const char *path) {
    size_t n;
    if (!path) return 0;
    n = strlen(path);
    if (n == 0 || n >= sizeof(game_directory)) return 0;
    memcpy(game_directory, path, n + 1);
    return 1;
}
const char *off_platform_game_directory(void) { return game_directory; }
void *off_platform_read_file(const char *relative, size_t *size) {
    char path[768];
    if (!relative || !game_directory[0] || relative[0] == '/' ||
        strstr(relative, "..")) return NULL;
    if (snprintf(path, sizeof(path), "%s/%s", game_directory, relative) >=
        (int)sizeof(path)) return NULL;
    return fs_read_file(path, size);
}
void off_platform_free(void *memory) { free(memory); }

int off_platform_audio_available(void) { return snd_available() ? 1 : 0; }
int off_platform_audio_load_wav(const char *relative) {
    char path[768];
    if (!relative || !game_directory[0] || relative[0] == '/' ||
        strstr(relative, "..")) return -1;
    if (snprintf(path, sizeof(path), "%s/%s", game_directory, relative) >=
        (int)sizeof(path)) return -1;
    return snd_load(path);
}
void off_platform_audio_play_effect(int handle, int volume) {
    if (handle >= 0) {
        if (volume < 0) volume = 0;
        if (volume > 100) volume = 100;
        snd_play_volume(handle, volume);
    }
}
void off_platform_audio_play_music(int handle, int volume) {
    if (handle >= 0) {
        if (volume < 0) volume = 0;
        if (volume > 100) volume = 100;
        snd_music_volume(handle, volume);
    }
}
void off_platform_audio_stop_music(void) { snd_stop_music(); }
void off_platform_audio_release_all(void) {
    snd_stop_music();
    snd_stop_sounds();
    snd_unload_all();
}
