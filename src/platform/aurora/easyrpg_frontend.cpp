/*
 * OFF for AuroraOS: EasyRPG Player's libretro frontend bound to AuroraOS.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <aurora_app.h>
#include "libretro.h"
#include "game_actor.h"
#include "game_actors.h"
#include "game_battle.h"
#include "game_message.h"
#include "window_message.h"
#include "bitmap.h"
#include "game_party.h"
#include "main_data.h"
#include "player.h"
#include "cache.h"
#include "window_base.h"
#include "font.h"
#include <lcf/reader_util.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <initializer_list>
#include <png.h>
#include <vector>

extern "C" int off_choose_game_directory(char *out, size_t cap);
extern "C" const char *off_data_pack_error(void);
extern "C" size_t off_aurora_audio_batch(const int16_t *input, size_t frames);
extern "C" void off_aurora_audio_enable(int enabled);
extern "C" int off_prepare_image_cache(const char *game_dir, int (*progress)(unsigned, unsigned));
extern "C" int off_delete_image_cache(const char *game_dir, unsigned *deleted);

namespace {
bool exit_requested = false;
bool core_loaded = false;
std::string off_active_game_dir;
uint32_t current_keys = 0;
retro_frame_time_callback_t frame_time_callback = nullptr;
const char *system_path = nullptr;
const char *save_path = nullptr;
retro_audio_callback audio_output = {};

uint32_t key_mask(unsigned id) {
    switch (id) {
        case RETRO_DEVICE_ID_JOYPAD_UP: return KEY_UP;
        case RETRO_DEVICE_ID_JOYPAD_DOWN: return KEY_DOWN;
        case RETRO_DEVICE_ID_JOYPAD_LEFT: return KEY_LEFT;
        case RETRO_DEVICE_ID_JOYPAD_RIGHT: return KEY_RIGHT;
        case RETRO_DEVICE_ID_JOYPAD_A: return KEY_A;
        case RETRO_DEVICE_ID_JOYPAD_B: return KEY_B;
        case RETRO_DEVICE_ID_JOYPAD_X: return KEY_X;
        case RETRO_DEVICE_ID_JOYPAD_Y: return KEY_Y;
        case RETRO_DEVICE_ID_JOYPAD_START: return KEY_START;
        case RETRO_DEVICE_ID_JOYPAD_SELECT: return KEY_SELECT;
        case RETRO_DEVICE_ID_JOYPAD_L: return KEY_L;
        case RETRO_DEVICE_ID_JOYPAD_R: return KEY_R;
        default: return 0;
    }
}

void RETRO_CALLCONV input_poll() {
    current_keys = hid_keys_held();
}

int16_t RETRO_CALLCONV input_state(unsigned, unsigned device,
                                   unsigned index, unsigned id) {
    if (device != RETRO_DEVICE_JOYPAD || index != 0) return 0;
    const uint32_t mask = key_mask(id);
    return mask && (current_keys & mask) ? 1 : 0;
}

void RETRO_CALLCONV log_printf(enum retro_log_level, const char *, ...) {
    /* No formatted console is available in the AuroraOS app ABI. */
}

bool RETRO_CALLCONV environment(unsigned command, void *data) {
    switch (command) {
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            return data && *static_cast<enum retro_pixel_format *>(data) ==
                           RETRO_PIXEL_FORMAT_XRGB8888;
        case RETRO_ENVIRONMENT_SET_GEOMETRY:
        case RETRO_ENVIRONMENT_SET_VARIABLES:
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
        case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            if (data) *static_cast<bool *>(data) = false;
            return data != nullptr;
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            auto *variable = static_cast<retro_variable *>(data);
            if (!variable) return false;
            static const char disabled[] = "Disabled";
            variable->value = disabled;
            return true;
        }
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
            auto *log = static_cast<retro_log_callback *>(data);
            if (!log) return false;
            log->log = log_printf;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_FRAME_TIME_CALLBACK: {
            auto *callback = static_cast<retro_frame_time_callback *>(data);
            if (!callback) return false;
            frame_time_callback = callback->callback;
            return true;
        }
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            if (data) *static_cast<const char **>(data) = system_path;
            return data != nullptr;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            if (data) *static_cast<const char **>(data) = save_path;
            return data != nullptr;
        case RETRO_ENVIRONMENT_SET_AUDIO_CALLBACK: {
            auto *callback = static_cast<retro_audio_callback *>(data);
            if (!callback || !callback->callback || !callback->set_state)
                return false;
            audio_output = *callback;
            return true;
        }
        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:
            /* Use EasyRPG's native stdio filesystem, backed by AuroraOS SD I/O. */
            return false;
        case RETRO_ENVIRONMENT_SHUTDOWN:
            exit_requested = true;
            return true;
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            if (data) *static_cast<bool *>(data) = false;
            return data != nullptr;
        default:
            return false;
    }
}


#include "off_preprocess_banner.h"
GfxImage *prep_banner_image = nullptr;
bool prep_banner_loaded = false;
unsigned long long prep_started_ms = 0;
void prep_banner_begin() {
    if (prep_banner_loaded) return;
    prep_banner_loaded = true;
    prep_banner_image = gfx_image_new(400, 240);
    if (!prep_banner_image || !prep_banner_image->pixels) return;
    for (unsigned i = 0; i < 400u * 240u; ++i) {
        const uint16_t p = OFF_PREP_BANNER_RGB565[i];
        const unsigned r = ((p >> 11) & 31u) * 255u / 31u;
        const unsigned g = ((p >> 5) & 63u) * 255u / 63u;
        const unsigned bl = (p & 31u) * 255u / 31u;
        prep_banner_image->pixels[i] = 0xFF000000u | (r << 16) | (g << 8) | bl;
    }
}
BitmapRef off_load_patch_skin(const char *game_dir);

void prep_draw_window_to_bottom(Window &window, Bitmap &canvas) {
    canvas.Clear();
    window.Update();
    window.Draw(canvas);
    const auto *pixels = static_cast<const uint32_t *>(canvas.pixels());
    const size_t source_pitch = static_cast<size_t>(canvas.pitch()) / sizeof(uint32_t);
    uint8_t *fb = gfx_framebuffer(SCREEN_BOTTOM);
    if (!pixels || !fb) return;
    for (int x = 0; x < 320; ++x) {
        for (int y = 0; y < 240; ++y) {
            const uint32_t pixel = pixels[static_cast<size_t>(y) * source_pitch + x];
            const size_t at = (static_cast<size_t>(x) * 240u +
                               static_cast<size_t>(239 - y)) * 3u;
            fb[at] = static_cast<uint8_t>(pixel);
            fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
            fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
        }
    }
    gfx_mark(SCREEN_BOTTOM);
}

int off_aurora_preprocess_progress(unsigned current, unsigned total) {
    prep_banner_begin();
    const unsigned long long now = sys_millis();
    if (!prep_started_ms) prep_started_ms = now ? now : 1;
    const unsigned percent = total ? (current > total ? 100u : current * 100u / total) : 100u;
    const unsigned long long elapsed = now >= prep_started_ms ? now - prep_started_ms : 0;
    unsigned long long remaining = 0;
    if (current > 0 && total > current)
        remaining = (elapsed * (total - current)) / current;

    /* Keep the full OFF banner unobstructed on the top screen. The lower
       screen uses an authentic RPG Maker textbox, not a stretched duplicate
       of the banner or a generic opaque panel. */
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    if (prep_banner_image) gfx_image(SCREEN_TOP, prep_banner_image, 0, 0);
    gfx_clear(SCREEN_BOTTOM, RGB(0, 0, 0));

    static BitmapRef progress_canvas = Bitmap::Create(320, 240, false);
    static Window progress_window;
    static bool configured = false;
    if (!configured) {
        progress_window.SetVisible(false);
        progress_window.SetFont(Font::DefaultBitmapFont());
        progress_window.SetContents(Bitmap::Create(296, 76, false));
        configured = true;
    }
    progress_window.SetX(4);
    progress_window.SetY(144);
    progress_window.SetWidth(312);
    progress_window.SetHeight(92);
    progress_window.SetWindowskin(off_load_patch_skin(off_active_game_dir.c_str()));
    progress_window.SetStretch(true);
    progress_window.SetBackOpacity(192);
    progress_window.SetFrameOpacity(255);
    progress_window.SetContentsOpacity(255);
    progress_window.SetOpacity(255);
    progress_window.SetFont(Font::DefaultBitmapFont());
    progress_window.GetContents()->Clear();

    progress_window.GetContents()->TextDraw(
        12, 7, Font::ColorDefault, "PURIFICATION IN PROGRESS");
    progress_window.GetContents()->TextDraw(
        12, 28, Font::ColorDefault,
        std::to_string(current) + " / " + std::to_string(total) + " images");
    progress_window.GetContents()->TextDraw(
        230, 28, Font::ColorDefault, std::to_string(percent) + "%");

    std::string remaining_text;
    if (current == 0) {
        remaining_text = "Estimating time...";
    } else if (current >= total) {
        remaining_text = "Finishing...";
    } else {
        const unsigned long long seconds = (remaining + 999u) / 1000u;
        char estimate[48];
        std::snprintf(estimate, sizeof(estimate), "About %llu:%02llu remaining",
                      seconds / 60u, seconds % 60u);
        remaining_text = estimate;
    }
    progress_window.GetContents()->TextDraw(
        12, 54, Font::ColorDefault, remaining_text);

    prep_draw_window_to_bottom(progress_window, *progress_canvas);
    /* A narrow progress indicator sits inside the textbox's lower content
       area; it never masks the banner or character artwork. */
    gfx_rect(SCREEN_BOTTOM, 24, 216, 272, 4, RGB(64, 64, 64));
    const int bar_width = static_cast<int>((272u * percent) / 100u);
    if (bar_width > 0)
        gfx_rect(SCREEN_BOTTOM, 24, 216, bar_width, 4, RGB(190, 32, 32));
    return app_loop() ? 1 : 0;
}

void prep_banner_end() {
    if (prep_banner_image) gfx_image_free(prep_banner_image);
    prep_banner_image = nullptr;
    prep_banner_loaded = false;
    prep_started_ms = 0;
}

/* The marker lives beside the OFF data and records a completed image patch. */
std::string off_patch_marker(const char *game_dir) {
    return std::string(game_dir) + "/install.txt";
}
bool off_patch_is_installed(const char *game_dir) {
    if (!game_dir || !*game_dir) return false;
    FILE *f = std::fopen(off_patch_marker(game_dir).c_str(), "rb");
    if (!f) return false;
    char marker[64] = {};
    const size_t bytes = std::fread(marker, 1, sizeof(marker) - 1, f);
    const bool read_ok = !std::ferror(f);
    const bool close_ok = std::fclose(f) == 0;
    return read_ok && close_ok && bytes >= 25 &&
           std::memcmp(marker, "OFF image patch installed", 25) == 0;
}
bool off_patch_write_marker(const char *game_dir) {
    if (!game_dir || !*game_dir) return false;
    const std::string path = off_patch_marker(game_dir);
    const std::string temporary = path + ".tmp";
    FILE *f = std::fopen(temporary.c_str(), "wb");
    if (!f) return false;
    const char marker[] = "OFF image patch installed\n";
    const bool wrote = std::fwrite(marker, 1, sizeof(marker) - 1, f) == sizeof(marker) - 1;
    const bool flushed = wrote && std::fflush(f) == 0;
    const bool closed = std::fclose(f) == 0;
    if (!wrote || !flushed || !closed || std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    return off_patch_is_installed(game_dir);
}
void off_patch_remove_marker(const char *game_dir) {
    if (!game_dir || !*game_dir) return;
    const std::string path = off_patch_marker(game_dir);
    std::remove(path.c_str());
    std::remove((path + ".tmp").c_str());
}

void off_menu_draw_background(const char *game_dir, const char *section);
void off_patch_draw_textbox(const char *title,
                            const std::vector<std::string> &lines,
                            int selected, const char *footer);

bool off_purification_begin(const char *game_dir) {
    prep_banner_begin();
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    if (prep_banner_image) gfx_image(SCREEN_TOP, prep_banner_image, 0, 0);
    static BitmapRef begin_canvas = Bitmap::Create(320, 240, false);
    static Window begin_window;
    static bool begin_configured = false;
    if (!begin_configured) {
        begin_window.SetVisible(false);
        begin_window.SetFont(Font::DefaultBitmapFont());
        begin_window.SetContents(Bitmap::Create(296, 76, false));
        begin_configured = true;
    }
    begin_window.SetX(4);
    begin_window.SetY(70);
    begin_window.SetWidth(312);
    begin_window.SetHeight(92);
    begin_window.SetWindowskin(off_load_patch_skin(game_dir));
    begin_window.SetStretch(true);
    begin_window.SetBackOpacity(192);
    begin_window.SetFrameOpacity(255);
    begin_window.SetContentsOpacity(255);
    begin_window.SetOpacity(255);
    begin_window.SetFont(Font::DefaultBitmapFont());
    begin_window.GetContents()->Clear();
    begin_window.GetContents()->TextDraw(12, 7, Font::ColorDefault,
                                         "PURIFICATION IN PROGRESS");
    begin_window.GetContents()->TextDraw(12, 34, Font::ColorDefault,
                                         "Please wait...");
    gfx_clear(SCREEN_BOTTOM, RGB(0, 0, 0));
    prep_draw_window_to_bottom(begin_window, *begin_canvas);
    /* Respect HOME/exit before beginning destructive SD-card work. */
    if (!app_loop()) {
        prep_banner_end();
        return false;
    }

    /* AuroraOS loops the loaded music handle on its dedicated music voice.
       Missing audio is non-fatal: patching must still work silently. */
    static int peppersteak = -2;
    if (peppersteak == -2)
        peppersteak = snd_load((std::string(game_dir) +
                                "/peppersteak_banner_15s.wav").c_str());
    if (peppersteak >= 0) snd_music_volume(peppersteak, 68);
    return true;
}
void off_purification_finish(const char *game_dir, bool success) {
    snd_stop_music();
    prep_banner_end();
    static int damage_sound = -2;
    if (success) {
        if (damage_sound == -2)
            damage_sound = snd_load((std::string(game_dir) + "/Sound/00 - strike01.wav").c_str());
        if (damage_sound >= 0) snd_play_volume(damage_sound, 100);
    }
    while (app_loop()) {
        const uint32_t keys = hid_keys_down();
        off_patch_draw_textbox("PURIFICATION",
            {success ? "ADVERSARIES PURIFIED" : "PURIFICATION FAILED"},
            -1, "PRESS A TO CONTINUE");
        if (keys & KEY_A) return;
    }
}

/* OFF-native patch menu artwork is loaded from the installed game data. */
GfxImage *off_menu_title = nullptr;
GfxImage *off_menu_backdrop = nullptr;
std::string off_menu_asset_dir;

GfxImage *off_load_menu_png(const std::string &path) {
    png_image image = {};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path.c_str())) return nullptr;
    if (!image.width || !image.height || image.width > 2048 || image.height > 2048) {
        png_image_free(&image);
        return nullptr;
    }
    image.format = PNG_FORMAT_RGBA;
    std::vector<uint8_t> rgba(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr)) {
        png_image_free(&image);
        return nullptr;
    }
    GfxImage *out = gfx_image_new(image.width, image.height);
    if (out && out->pixels) {
        const size_t count = static_cast<size_t>(image.width) * image.height;
        for (size_t i = 0; i < count; ++i) {
            const uint8_t *p = rgba.data() + i * 4;
            out->pixels[i] = (static_cast<uint32_t>(p[3]) << 24) |
                             (static_cast<uint32_t>(p[0]) << 16) |
                             (static_cast<uint32_t>(p[1]) << 8) | p[2];
        }
    } else if (out) {
        gfx_image_free(out);
        out = nullptr;
    }
    png_image_free(&image);
    return out;
}

BitmapRef off_load_patch_skin(const char *game_dir) {
    static BitmapRef cached_skin;
    static std::string cached_directory;
    if (!game_dir || !*game_dir) return {};
    if (cached_skin && cached_directory == game_dir) return cached_skin;

    /* RPG_RT.ldb names system4 as OFF's active windowskin. Boxxsystem is
       only a fallback for alternate game-data layouts. */
    GfxImage *image = off_load_menu_png(std::string(game_dir) +
                                        "/System/system4.png");
    if (!image)
        image = off_load_menu_png(std::string(game_dir) +
                                  "/System/Boxxsystem.png");
    if (!image) return {};

    BitmapRef skin = Bitmap::Create(image->w, image->h, true);
    if (skin && skin->pixels()) {
        auto *destination = static_cast<uint32_t *>(skin->pixels());
        const size_t pitch = static_cast<size_t>(skin->pitch()) / sizeof(uint32_t);
        for (int y = 0; y < image->h; ++y)
            std::memcpy(destination + static_cast<size_t>(y) * pitch,
                        image->pixels + static_cast<size_t>(y) * image->w,
                        static_cast<size_t>(image->w) * sizeof(uint32_t));
    }
    gfx_image_free(image);
    if (skin) {
        cached_skin = skin;
        cached_directory = game_dir;
    }
    return skin;
}

void off_menu_load_assets(const char *game_dir) {
    if (off_menu_asset_dir == game_dir) return;
    if (off_menu_title) gfx_image_free(off_menu_title);
    if (off_menu_backdrop) gfx_image_free(off_menu_backdrop);
    off_menu_title = nullptr;
    off_menu_backdrop = nullptr;
    off_menu_asset_dir = game_dir;
    off_menu_title = off_load_menu_png(std::string(game_dir) + "/Title/off.png");
    off_menu_backdrop = off_load_menu_png(std::string(game_dir) + "/Picture/title-01.png");
}

void off_menu_draw_background(const char *game_dir, const char *section) {
    off_menu_load_assets(game_dir);
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    gfx_clear(SCREEN_BOTTOM, RGB(0, 0, 0));
    if (off_menu_title)
        gfx_image_scaled(SCREEN_TOP, off_menu_title, 0, 0, 400, 240);
    else
        gfx_print(SCREEN_TOP, 18, 18, FONT_TITLE, COLOR_WHITE, "OFF");
    if (off_menu_backdrop)
        gfx_image_scaled(SCREEN_BOTTOM, off_menu_backdrop, 0, 0, 320, 240);
    /* OFF's stark black-and-white menu treatment, with a restrained red rule. */
    gfx_rect(SCREEN_BOTTOM, 8, 8, 304, 30, RGB(0, 0, 0));
    gfx_rect(SCREEN_BOTTOM, 8, 8, 304, 2, RGB(170, 24, 24));
    gfx_rect(SCREEN_BOTTOM, 8, 200, 304, 32, RGB(0, 0, 0));
    gfx_print(SCREEN_BOTTOM, 18, 20, FONT_BOLD, COLOR_WHITE, "%s", section);
}

/* The patch manager uses the game's own RPG Maker windowskin and bitmap font.
   Its lower screen stays black behind one native textbox; the OFF banner is
   kept clear on the top screen instead of being hidden under a black plate. */
void off_patch_draw_textbox(const char *title,
                            const std::vector<std::string> &lines,
                            int selected = -1,
                            const char *footer = nullptr) {
    prep_banner_begin();
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    if (prep_banner_image) gfx_image(SCREEN_TOP, prep_banner_image, 0, 0);
    static BitmapRef canvas = Bitmap::Create(320, 240, false);
    static Window window;
    static bool window_configured = false;
    if (!window_configured) {
        window.SetVisible(false);
        window.SetFont(Font::DefaultBitmapFont());
        window.SetContents(Bitmap::Create(296, 208, false));
        window_configured = true;
    }
    window.SetX(4);
    window.SetY(8);
    window.SetWidth(312);
    window.SetHeight(224);
    window.SetWindowskin(off_load_patch_skin(off_active_game_dir.c_str()));
    window.SetStretch(true);
    window.SetBackOpacity(208);
    window.SetFrameOpacity(255);
    window.SetContentsOpacity(255);
    window.SetOpacity(255);
    window.SetFont(Font::DefaultBitmapFont());
    window.GetContents()->Clear();
    window.GetContents()->TextDraw(12, 8, Font::ColorDefault, title);
    for (size_t i = 0; i < lines.size() && i < 4; ++i) {
        const std::string line = (static_cast<int>(i) == selected ? "> " : "  ") + lines[i];
        window.GetContents()->TextDraw(12, 46 + static_cast<int>(i) * 32,
                                       Font::ColorDefault, line);
    }
    if (footer && *footer)
        window.GetContents()->TextDraw(12, 184, Font::ColorDefault, footer);
    gfx_clear(SCREEN_BOTTOM, RGB(0, 0, 0));
    prep_draw_window_to_bottom(window, *canvas);
}

int off_patch_manager_menu(const char *game_dir) {
    int selected = 0;
    const char *items[] = {"START OFF", "BUILD IMAGE PATCH", "DELETE IMAGE PATCH"};
    while (app_loop()) {
        const uint32_t keys = hid_keys_down();
        if (keys & KEY_UP) selected = (selected + 2) % 3;
        if (keys & KEY_DOWN) selected = (selected + 1) % 3;
        off_patch_draw_textbox("OPTIONS",
            {"START OFF", "BUILD IMAGE PATCH", "DELETE IMAGE PATCH"},
            selected, "UP/DOWN SELECT   A CONFIRM");
        if (keys & KEY_A) return selected;
        if (keys & KEY_B) return 0;
    }
    return 0;
}

bool off_confirm_delete_patch(const char *game_dir) {
    while (app_loop()) {
        const uint32_t keys = hid_keys_down();
        off_patch_draw_textbox("DELETE IMAGE PATCH",
            {"Remove the generated image patch?",
             "Original images and saves stay untouched.",
             "A: DELETE", "B: CANCEL"});
        if (keys & KEY_A) return true;
        if (keys & KEY_B) return false;
    }
    return false;
}

void off_show_patch_result(const char *game_dir, const char *message) {
    while (app_loop()) {
        const uint32_t keys = hid_keys_down();
        off_patch_draw_textbox("IMAGE PATCH", {message ? message : ""},
                                -1, "PRESS A TO CONTINUE");
        if (keys & KEY_A) return;
    }
}

void draw_bottom_message_window(const void *frame, unsigned frame_width,
                                unsigned frame_height, size_t pitch) {

    Window_Message *message = Game_Message::GetWindow();
    const bool dialogue = frame && message && message->IsMessagePending();

    if (dialogue) {
        /* Render the actual EasyRPG window object a second time on the
           touchscreen. Window::Draw stretches only the window background,
           rebuilds the frame from its 8px borders, and blits the original
           contents bitmap at native size. This keeps glyphs and faces crisp. */
        static Window bottom_window;
        static BitmapRef bottom_canvas = Bitmap::Create(320, 240, false);
        static bool hidden_from_scene = false;
        if (!hidden_from_scene) {
            bottom_window.SetVisible(false);
            hidden_from_scene = true;
        }

        /* Keep the full-screen touchscreen dialogue presentation. The game
           scene stays on the top screen; only the message window is drawn here.
           EasyRPG stretches the window frame/background while its contents
           bitmap (text and face graphics) remains at its native dimensions. */
        bottom_window.SetWidth(320);
        bottom_window.SetHeight(240);
        bottom_window.SetX(0);
        bottom_window.SetY(0);
        bottom_window.SetWindowskin(message->GetWindowskin());
        bottom_window.SetStretch(message->GetStretch());
        bottom_window.SetFont(message->GetFont());
        bottom_window.SetContents(message->GetContents());
        bottom_window.SetBorderX(message->GetBorderX());
        bottom_window.SetBorderY(message->GetBorderY());
        bottom_window.SetOx(message->GetOx());
        bottom_window.SetOy(message->GetOy());
        bottom_window.SetOpacity(message->GetOpacity());
        bottom_window.SetFrameOpacity(message->GetFrameOpacity());
        bottom_window.SetBackOpacity(message->GetBackOpacity());
        bottom_window.SetContentsOpacity(message->GetContentsOpacity());
        bottom_window.SetBackgroundAlpha(message->GetBackgroundAlpha());
        bottom_window.SetBackgroundPreserveTransparentColor(
            message->GetBackgroundPreserveTransparentColor());
        bottom_window.SetCursorRect(message->GetCursorRect());
        bottom_window.SetActive(message->GetActive());
        bottom_window.SetPause(message->GetPause());
        bottom_window.SetUpArrow(message->GetUpArrow());
        bottom_window.SetDownArrow(message->GetDownArrow());
        bottom_window.SetLeftArrow(message->GetLeftArrow());
        bottom_window.SetRightArrow(message->GetRightArrow());
        bottom_window.SetAnimateArrows(message->GetAnimateArrows());

        bottom_canvas->Clear();
        bottom_window.Update();
        bottom_window.Draw(*bottom_canvas);

        /* AuroraOS framebuffer is column-major BGR24. EasyRPG's bitmap is
           row-major XRGB8888, so convert once while writing the final screen. */
        const auto *pixels = static_cast<const uint32_t *>(bottom_canvas->pixels());
        const size_t source_pitch = static_cast<size_t>(bottom_canvas->pitch()) /
                                    sizeof(uint32_t);
        uint8_t *fb = gfx_framebuffer(SCREEN_BOTTOM);
        if (pixels && fb) {
            for (int x = 0; x < 320; ++x) {
                for (int y = 0; y < 240; ++y) {
                    const uint32_t pixel = pixels[static_cast<size_t>(y) *
                                                  source_pitch + x];
                    const size_t at = (static_cast<size_t>(x) * 240u +
                                       static_cast<size_t>(239 - y)) * 3u;
                    fb[at] = static_cast<uint8_t>(pixel);
                    fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
                    fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
                }
            }
            gfx_mark(SCREEN_BOTTOM);
        }
        (void)frame;
        (void)frame_width;
        (void)frame_height;
        (void)pitch;
        return;
    }

    /*
     * Use EasyRPG's own actor drawing routines for the idle touchscreen.
     * They crop FaceSet frames with the engine's transparency rules and draw
     * text through the same active font as the game's message window.
     *
     * One full-screen OFF windowskin frame replaces the previous stack of
     * nested generic cards. Four compact actor areas sit inside it; no extra
     * party heading or debug/status copy is drawn.
     */
    static BitmapRef status_canvas = Bitmap::Create(320, 240, false);
    static Window_Base actor0(4, 4, 154, 114);
    static Window_Base actor1(162, 4, 154, 114);
    static Window_Base actor2(4, 122, 154, 114);
    static Window_Base actor3(162, 122, 154, 114);
    static Window_Base *actor_windows[4] = {
        &actor0, &actor1, &actor2, &actor3
    };
    static bool windows_hidden = false;
    static std::string rendered_state;
    if (!windows_hidden) {
        for (Window_Base *window : actor_windows)
            window->SetVisible(false);
        windows_hidden = true;
    }

    const BitmapRef skin = Cache::System();
    for (Window_Base *window : actor_windows) {
        window->SetWindowskin(skin);
        window->SetStretch(true);
        window->SetBackOpacity(224);
        window->SetFrameOpacity(255);
        window->SetContentsOpacity(255);
        window->SetOpacity(255);
        if (message)
            window->SetFont(message->GetFont());
        else
            window->SetFont(Font::DefaultBitmapFont());
    }

    /*
     * Each character gets one real RPG Maker window. EasyRPG's FaceSet
     * loader selects the correct 48x48 cell and applies palette-index
     * transparency, so the sprite sheet's colored backing is not displayed.
     * Only rebuild contents when actor data changes; face requests are async.
     */
    std::string state;
    const int count = (Main_Data::game_party && Main_Data::game_actors)
        ? std::min(4, Main_Data::game_party->GetBattlerCount()) : 0;
    for (int i = 0; i < count; ++i) {
        Game_Actor &actor = (*Main_Data::game_party)[i];
        state += std::string(actor.GetName()) + "|" +
                 std::string(actor.GetFaceName()) + "|" +
                 std::to_string(actor.GetFaceIndex()) + "|" +
                 std::to_string(actor.GetHp()) + "|" +
                 std::to_string(actor.GetMaxHp()) + "|" +
                 std::to_string(actor.GetSp()) + "|" +
                 std::to_string(actor.GetMaxSp()) + ";";
    }

    if (state != rendered_state) {
        for (Window_Base *window : actor_windows) {
            /* This pinned EasyRPG revision declares CancelFace but does not
               provide a linkable implementation. Keep the contents clear;
               face requests remain managed by Window_Base's async handler. */
            window->GetContents()->Clear();
        }
        for (int i = 0; i < count; ++i) {
            Game_Actor &actor = (*Main_Data::game_party)[i];
            Window_Base &window = *actor_windows[i];
            window.DrawActorFace(actor, 2, 12);
            window.DrawActorName(actor, 56, 8);
            window.DrawActorHp(actor, 56, 38, 4, true);

            // OFF calls the RPG Maker SP resource "CP" (Competence).
            // Keep the engine's underlying SP values, but render OFF's label.
            window.GetContents()->TextDraw(56, 64, 1, "CP");
            window.GetContents()->TextDraw(56 + 12 + 24, 64,
                Font::ColorDefault, std::to_string(actor.GetSp()), Text::AlignRight);
            window.GetContents()->TextDraw(56 + 24, 64,
                Font::ColorDefault, "/");
            window.GetContents()->TextDraw(56 + 24 + 6 + 24, 64,
                Font::ColorDefault, std::to_string(actor.GetMaxSp()), Text::AlignRight);
        }
        rendered_state = state;
    }

    status_canvas->Clear();
    for (Window_Base *window : actor_windows)
        window->Draw(*status_canvas);
    const auto *status_pixels = static_cast<const uint32_t *>(status_canvas->pixels());
    const size_t status_pitch = static_cast<size_t>(status_canvas->pitch()) /
                                sizeof(uint32_t);
    uint8_t *status_fb = gfx_framebuffer(SCREEN_BOTTOM);
    if (status_pixels && status_fb) {
        for (int x = 0; x < 320; ++x) {
            for (int y = 0; y < 240; ++y) {
                const uint32_t pixel = status_pixels[
                    static_cast<size_t>(y) * status_pitch + x];
                const size_t at = (static_cast<size_t>(x) * 240u +
                                   static_cast<size_t>(239 - y)) * 3u;
                status_fb[at] = static_cast<uint8_t>(pixel);
                status_fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
                status_fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
            }
        }
        gfx_mark(SCREEN_BOTTOM);
    }
}

void RETRO_CALLCONV video_refresh(const void *data, unsigned width,
                                  unsigned height, size_t pitch) {
    static bool top_initialized = false;
    static unsigned bottom_refresh_counter = 0;
    auto refresh_bottom_at_30fps = [&]() {
        if ((bottom_refresh_counter++ & 1u) == 0u)
            draw_bottom_message_window(data, width, height, pitch);
    };
    static int previous_draw_width = 0;
    static int previous_draw_height = 0;
    if (!data || !width || !height) {
        gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
        gfx_mark(SCREEN_TOP);
        if ((bottom_refresh_counter++ & 1u) == 0u)
            draw_bottom_message_window(nullptr, 0, 0, 0);
        return;
    }

    /* Preserve the 4:3 game image on the wider 400x240 top screen. */
    int draw_w = 320;
    int draw_h = 240;
    if (static_cast<uint64_t>(width) * 240u >
        static_cast<uint64_t>(height) * 320u) {
        draw_h = static_cast<int>(
            (static_cast<uint64_t>(height) * 320u) / width);
    } else {
        draw_w = static_cast<int>(
            (static_cast<uint64_t>(width) * 240u) / height);
    }
    if (draw_w <= 0 || draw_h <= 0) {
        refresh_bottom_at_30fps();
        return;
    }

    /* Clear only at startup or when the output geometry changes. The
       previous version cleared all 400x240 pixels before every 320x240 copy. */
    if (!top_initialized || draw_w != previous_draw_width ||
        draw_h != previous_draw_height) {
        gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
        top_initialized = true;
        previous_draw_width = draw_w;
        previous_draw_height = draw_h;
    }

    const int left = (400 - draw_w) / 2;
    const int top = (240 - draw_h) / 2;
    uint8_t *fb = gfx_framebuffer(SCREEN_TOP);
    if (!fb) return;
    const auto *bytes = static_cast<const uint8_t *>(data);

    if (width == static_cast<unsigned>(draw_w) &&
        height == static_cast<unsigned>(draw_h)) {
        /* Normal RPG Maker 2003 frame. AuroraOS stores pixels column-major.
           8x8 tiles keep each group of source rows in cache while writing
           contiguous vertical destination runs instead of scattering every
           output pixel across a 720-byte stride. No scaling/division here. */
        constexpr int tile = 8;
        for (int ty = 0; ty < draw_h; ty += tile) {
            for (int tx = 0; tx < draw_w; tx += tile) {
                const int ymax = std::min(ty + tile, draw_h);
                const int xmax = std::min(tx + tile, draw_w);
                for (int x = tx; x < xmax; ++x) {
                    for (int y = ty; y < ymax; ++y) {
                        const auto *row = reinterpret_cast<const uint32_t *>(
                            bytes + static_cast<size_t>(y) * pitch);
                        const uint32_t pixel = row[x];
                        const size_t at =
                            (static_cast<size_t>(left + x) * 240u +
                             static_cast<size_t>(239 - (top + y))) * 3u;
                        fb[at + 0] = static_cast<uint8_t>(pixel);
                        fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
                        fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
                    }
                }
            }
        }
    } else {
        /* Fixed-point nearest-neighbour scaling avoids 64-bit division in
           the inner pixel loop on the Old 3DS ARM946E-S. */
        const uint32_t x_step = static_cast<uint32_t>(
            (static_cast<uint64_t>(width) << 16) / draw_w);
        const uint32_t y_step = static_cast<uint32_t>(
            (static_cast<uint64_t>(height) << 16) / draw_h);
        uint32_t src_y_fp = 0;
        for (int y = 0; y < draw_h; ++y, src_y_fp += y_step) {
            const auto *row = reinterpret_cast<const uint32_t *>(
                bytes + static_cast<size_t>(src_y_fp >> 16) * pitch);
            uint32_t src_x_fp = 0;
            for (int x = 0; x < draw_w; ++x, src_x_fp += x_step) {
                const uint32_t pixel = row[src_x_fp >> 16];
                const size_t at =
                    (static_cast<size_t>(left + x) * 240u +
                     static_cast<size_t>(239 - (top + y))) * 3u;
                fb[at + 0] = static_cast<uint8_t>(pixel);
                fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
                fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
            }
        }
    }
    gfx_mark(SCREEN_TOP);
    refresh_bottom_at_30fps();
}

} // namespace

extern "C" int off_easyrpg_application_main(void) {
    /* Holding A while launching OFF opens its patch manager; normal launch plays immediately. */
    const bool launch_patch_menu = (hid_keys_held() & KEY_A) != 0;
    char game_dir[640] = {};
    if (!off_choose_game_directory(game_dir, sizeof(game_dir))) {
        gfx_clear(SCREEN_TOP, RGB(8, 8, 12));
        gfx_clear(SCREEN_BOTTOM, RGB(8, 8, 12));
        gfx_print(SCREEN_TOP, 16, 20, FONT_TITLE, COLOR_WHITE, "OFF");
        gfx_print(SCREEN_BOTTOM, 10, 24, FONT_REGULAR, COLOR_WHITE,
                  "Embedded OFF data could not be prepared");
        gfx_print(SCREEN_BOTTOM, 10, 54, FONT_SMALL, COLOR_GRAY,
                  "%s", off_data_pack_error());
        gfx_print(SCREEN_BOTTOM, 10, 86, FONT_SMALL, COLOR_GRAY,
                  "Check the game data embedded in OFF.bin");
        while (app_loop() && !(hid_keys_down() & KEY_START)) {}
        return 1;
    }

    system_path = app_dir();
    save_path = game_dir;
    off_active_game_dir = game_dir;

    bool launch_game = false;
    const bool patch_installed = off_patch_is_installed(game_dir);
    /* First install needs the builder; later launches enter it only with A held. */
    bool enter_menu = !patch_installed || launch_patch_menu;
    while (!launch_game && app_loop()) {
        if (!enter_menu) { launch_game = true; break; }
        const int action = off_patch_manager_menu(game_dir);
        if (action == 2) {
            if (off_confirm_delete_patch(game_dir)) {
                unsigned deleted = 0;
                if (!off_purification_begin(game_dir)) return 0;
                const bool ok = off_delete_image_cache(game_dir, &deleted) != 0;
                /* Even a partial delete invalidates the installed marker. */
                off_patch_remove_marker(game_dir);
                off_purification_finish(game_dir, ok);
            }
            enter_menu = true;
            continue;
        }
        if (action == 1) {
            prep_started_ms = 0;
            if (!off_purification_begin(game_dir)) return 0;
            /* A failed rebuild must never leave an old marker claiming success. */
            off_patch_remove_marker(game_dir);
            if (!off_prepare_image_cache(game_dir, off_aurora_preprocess_progress)) {
                prep_banner_end();
                off_purification_finish(game_dir, false);
                enter_menu = true;
                continue;
            }
            prep_banner_end();
            if (!off_patch_write_marker(game_dir)) {
                off_purification_finish(game_dir, false);
                enter_menu = true;
                continue;
            }
            off_purification_finish(game_dir, true);
            enter_menu = true;
            continue;
        }
        launch_game = true;
    }
    if (!launch_game) return 0;
    prep_banner_end();

    retro_set_environment(environment);
    retro_set_video_refresh(video_refresh);
    retro_set_audio_sample(nullptr);
    retro_set_audio_sample_batch(off_aurora_audio_batch);
    retro_set_input_poll(input_poll);
    retro_set_input_state(input_state);
    retro_init();

    retro_game_info info = {};
    info.path = game_dir;
    if (!retro_load_game(&info)) {
        gfx_clear(SCREEN_BOTTOM, RGB(8, 8, 12));
        gfx_print(SCREEN_BOTTOM, 10, 30, FONT_REGULAR, COLOR_WHITE,
                  "EasyRPG could not load OFF");
        while (app_loop() && !(hid_keys_down() & KEY_START)) {}
        retro_deinit();
        return 2;
    }
    core_loaded = true;
    if (audio_output.set_state) audio_output.set_state(true);
    off_aurora_audio_enable(1);

    /* Adapt rendering load to the Old 3DS without slowing game logic.
       EasyRPG still updates every frame; only expensive screen draws are
       skipped when a sustained over-budget frame time is detected. */
    int draw_percentage = 100;
    unsigned slow_frames = 0;
    unsigned fast_frames = 0;
    while (app_loop() && !exit_requested) {
        if (frame_time_callback) frame_time_callback(16667);
        const uint32_t frame_start = sys_millis();
        retro_run();
        const uint32_t elapsed_ms = sys_millis() - frame_start;

        if (elapsed_ms > 21) {
            ++slow_frames;
            fast_frames = 0;
        } else if (elapsed_ms < 17) {
            ++fast_frames;
            slow_frames = 0;
        } else {
            slow_frames = 0;
            fast_frames = 0;
        }

        if (slow_frames >= 8 && draw_percentage > 50) {
            draw_percentage = std::max(50, draw_percentage - 10);
            Player::SetFrameSkip(draw_percentage);
            slow_frames = 0;
        } else if (fast_frames >= 120 && draw_percentage < 100) {
            draw_percentage = std::min(100, draw_percentage + 5);
            Player::SetFrameSkip(draw_percentage);
            fast_frames = 0;
        }

        if (audio_output.callback) audio_output.callback();
    }

    off_aurora_audio_enable(0);
    if (audio_output.set_state) audio_output.set_state(false);
    if (core_loaded) retro_unload_game();
    retro_deinit();
    return 0;
}
