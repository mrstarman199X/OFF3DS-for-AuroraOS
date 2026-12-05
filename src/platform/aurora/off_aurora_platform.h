/* OFF AuroraOS platform bridge.
 * C ABI boundary for the OFF runtime and the EasyRPG-derived compatibility
 * layer. Keep AuroraOS SDK calls here; game/engine code must not draw UI
 * directly through the SDK.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OFF_AURORA_PLATFORM_H
#define OFF_AURORA_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum OffScreen {
    OFF_SCREEN_TOP = 0,
    OFF_SCREEN_BOTTOM = 1
};

enum OffKey {
    OFF_KEY_UP      = 1u << 0,
    OFF_KEY_DOWN    = 1u << 1,
    OFF_KEY_LEFT    = 1u << 2,
    OFF_KEY_RIGHT   = 1u << 3,
    OFF_KEY_A       = 1u << 4,
    OFF_KEY_B       = 1u << 5,
    OFF_KEY_X       = 1u << 6,
    OFF_KEY_Y       = 1u << 7,
    OFF_KEY_START   = 1u << 8,
    OFF_KEY_SELECT  = 1u << 9,
    OFF_KEY_L       = 1u << 10,
    OFF_KEY_R       = 1u << 11
};

/* Frame and timing. off_platform_begin_frame() pumps AuroraOS and returns
 * zero when the app should exit. */
int off_platform_begin_frame(void);
void off_platform_present(void);
uint32_t off_platform_millis(void);
void off_platform_sleep(uint32_t milliseconds);

/* Input uses stable OFF-owned bit values, not AuroraOS SDK key constants. */
uint32_t off_platform_keys_down(void);
uint32_t off_platform_keys_held(void);
int off_platform_touch(int *x, int *y);

/* Display access. The engine renders to its own 16-bit RGB565 framebuffer;
 * this bridge performs the final conversion to AuroraOS' native surface. */
int off_platform_screen_width(int screen);
int off_platform_screen_height(int screen);
void off_platform_clear(int screen, uint32_t rgb888);
void off_platform_blit_rgb565(int screen, const uint16_t *pixels,
                              int width, int height, int pitch_pixels);

/* File access is rooted at the discovered OFF game directory. Returned
 * buffers are allocated with malloc and released with off_platform_free. */
int off_platform_set_game_directory(const char *path);
void *off_platform_read_file(const char *relative_path, size_t *size);
void off_platform_free(void *memory);

/* AuroraOS PCM output hooks; the engine owns decoding and resampling. */
int off_platform_audio_available(void);
int off_platform_audio_load_wav(const char *relative_path);
void off_platform_audio_play_effect(int handle, int volume);
void off_platform_audio_play_music(int handle, int volume);
void off_platform_audio_stop_music(void);
void off_platform_audio_release_all(void);
const char *off_platform_game_directory(void);

#ifdef __cplusplus
}
#endif
#endif
