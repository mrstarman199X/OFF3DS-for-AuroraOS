/* AuroraOS PCM output for EasyRPG's libretro audio callback.
 * The Old 3DS ARM9 has no SDL backend; send one-shot mono chunks to the
 * AuroraOS ARM11 CSND voices. Seven slots rotate so DMA never reads a buffer
 * while the ARM9 is rewriting it.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <aurora_app.h>
#include "app_internal.h"
#include "audio.h"
#include <stdint.h>
#include <stddef.h>

#define OFF_AUDIO_RATE          48000u
#define OFF_AUDIO_FRAMES_SLOT   1024u
#define OFF_AUDIO_SLOT_BYTES    (OFF_AUDIO_FRAMES_SLOT * sizeof(int16_t))
#define OFF_AUDIO_SLOT_COUNT    7u
#define OFF_AUDIO_FULL_VOLUME   0x7000u

extern void os_dcache_clean_range(const void *address, uint32_t bytes);

static unsigned off_audio_next_slot;
static int off_audio_enabled;

void off_aurora_audio_enable(int enabled) {
    off_audio_enabled = enabled != 0;
    if (!off_audio_enabled && app_core() &&
        audio_version() >= AUDIO_VOICE_VERSION) {
        app_core_post(AUDIO_CMD_VOICE_STOP, AUDIO_VOICE_ALL, 0, 0, 0);
    }
}

/* libretro supplies interleaved stereo signed 16-bit samples. AuroraOS voices
 * consume mono signed 16-bit PCM; average L/R without clipping. */
size_t off_aurora_audio_batch(const int16_t *input, size_t frames) {
    if (!input || frames == 0)
        return 0;
    if (!off_audio_enabled || !app_core() ||
        audio_version() < AUDIO_VOICE_VERSION) {
        return frames;
    }

    size_t consumed = 0;
    while (consumed < frames) {
        size_t count = frames - consumed;
        if (count > OFF_AUDIO_FRAMES_SLOT)
            count = OFF_AUDIO_FRAMES_SLOT;

        const unsigned slot = off_audio_next_slot;
        off_audio_next_slot = (off_audio_next_slot + 1u) % OFF_AUDIO_SLOT_COUNT;

        const uintptr_t address = (uintptr_t)AUDIO_PCM_ADDR +
                                  (uintptr_t)slot * OFF_AUDIO_SLOT_BYTES;
        int16_t *mono = (int16_t *)address;
        const int16_t *stereo = input + consumed * 2u;

        for (size_t i = 0; i < count; ++i) {
            const int32_t left = stereo[i * 2u];
            const int32_t right = stereo[i * 2u + 1u];
            mono[i] = (int16_t)((left + right) / 2);
        }

        const uint32_t byte_count = (uint32_t)(count * sizeof(int16_t));
        os_dcache_clean_range(mono, byte_count);

        /* Channel 0 belongs to AuroraOS. Use channels 1..7 in rotation.
         * The chunk duration is at most 21.3 ms; a slot is not reused for
         * another 149 ms, so playback has finished before the next write. */
        const uint32_t voice = slot + 1u;
        const uint32_t flags = voice | AUDIO_VOICE_PCM16 |
                               AUDIO_VOICE_VOL(OFF_AUDIO_FULL_VOLUME);
        app_core_post(AUDIO_CMD_VOICE, flags, (uint32_t)address,
                      byte_count, OFF_AUDIO_RATE);
        consumed += count;
    }
    return consumed;
}
