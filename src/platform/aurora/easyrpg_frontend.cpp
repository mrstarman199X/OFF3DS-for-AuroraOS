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
#include "game_party.h"
#include "main_data.h"
#include "player.h"
#include <lcf/reader_util.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <initializer_list>

extern "C" int off_choose_game_directory(char *out, size_t cap);
extern "C" size_t off_aurora_audio_batch(const int16_t *input, size_t frames);
extern "C" void off_aurora_audio_enable(int enabled);

namespace {
bool exit_requested = false;
bool core_loaded = false;
uint32_t current_keys = 0;
retro_frame_time_callback_t frame_time_callback = nullptr;
const char *system_path = nullptr;
const char *save_path = nullptr;
bool dedan_battle_ready = false;
bool dedan_battle_failed = false;
bool dedan_profile_ready = false;
bool dedan_profile_failed = false;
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


void draw_bottom_message_window(const void *frame, unsigned frame_width,
                                unsigned frame_height, size_t pitch) {
    static bool initialized = false;
    static int previous_x = -1, previous_y = -1;
    static int previous_w = 0, previous_h = 0;

    constexpr uint32_t background = RGB(128, 128, 128);
    if (!initialized) {
        gfx_clear(SCREEN_BOTTOM, background);
        initialized = true;
        gfx_mark(SCREEN_BOTTOM);
    }

    auto clear_previous = [&]() -> bool {
        if (previous_w <= 0 || previous_h <= 0) return false;
        gfx_rect(SCREEN_BOTTOM, previous_x, previous_y,
                 previous_w, previous_h, background);
        previous_x = previous_y = -1;
        previous_w = previous_h = 0;
        return true;
    };

    Window_Message *message = Game_Message::GetWindow();
    if (!frame || !message || !message->IsMessagePending()) {
        if (clear_previous()) gfx_mark(SCREEN_BOTTOM);
        return;
    }

    int sx = message->GetX();
    int sy = message->GetY();
    int width = message->GetWidth();
    int height = message->GetHeight();
    if (sx < 0) { width += sx; sx = 0; }
    if (sy < 0) { height += sy; sy = 0; }
    if (sx >= static_cast<int>(frame_width) ||
        sy >= static_cast<int>(frame_height)) {
        if (clear_previous()) gfx_mark(SCREEN_BOTTOM);
        return;
    }
    if (sx + width > static_cast<int>(frame_width))
        width = static_cast<int>(frame_width) - sx;
    if (sy + height > static_cast<int>(frame_height))
        height = static_cast<int>(frame_height) - sy;
    if (width <= 0 || height <= 0 || width > 320 || height > 240) {
        if (clear_previous()) gfx_mark(SCREEN_BOTTOM);
        return;
    }

    const int dx = (320 - width) / 2;
    const int dy = (240 - height) / 2;
    if (dx != previous_x || dy != previous_y ||
        width != previous_w || height != previous_h)
        clear_previous();

    uint8_t *fb = gfx_framebuffer(SCREEN_BOTTOM);
    if (!fb) return;
    const auto *bytes = static_cast<const uint8_t *>(frame);
    for (int y = 0; y < height; ++y) {
        const auto *row = reinterpret_cast<const uint32_t *>(
            bytes + static_cast<size_t>(sy + y) * pitch);
        for (int x = 0; x < width; ++x) {
            const uint32_t pixel = row[sx + x];
            const size_t at =
                (static_cast<size_t>(dx + x) * 240u +
                 static_cast<size_t>(239 - (dy + y))) * 3u;
            fb[at + 0] = static_cast<uint8_t>(pixel);
            fb[at + 1] = static_cast<uint8_t>(pixel >> 8);
            fb[at + 2] = static_cast<uint8_t>(pixel >> 16);
        }
    }
    previous_x = dx;
    previous_y = dy;
    previous_w = width;
    previous_h = height;
    gfx_mark(SCREEN_BOTTOM);
}

void RETRO_CALLCONV video_refresh(const void *data, unsigned width,
                                  unsigned height, size_t pitch) {
    static bool top_initialized = false;
    static int previous_draw_width = 0;
    static int previous_draw_height = 0;
    if (!data || !width || !height) {
        gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
        gfx_mark(SCREEN_TOP);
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
        draw_bottom_message_window(nullptr, width, height, pitch);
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
    draw_bottom_message_window(data, width, height, pitch);
}

std::string canonical_name(std::string_view name) {
    std::string out;
    out.reserve(name.size());
    for (unsigned char c : name) {
        if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

int find_dedan_troop() {
    for (size_t i = 1; i < lcf::Data::troops.size(); ++i) {
        auto *troop = lcf::ReaderUtil::GetElement(lcf::Data::troops,
                                                  static_cast<int>(i));
        if (!troop) continue;
        if (canonical_name(troop->name) == "dedan") return static_cast<int>(i);
        for (const auto &member : troop->members) {
            auto *enemy = lcf::ReaderUtil::GetElement(lcf::Data::enemies,
                                                       member.enemy_id);
            if (enemy && canonical_name(enemy->name) == "dedan")
                return static_cast<int>(i);
        }
    }
    return 0;
}


} // namespace

/* Called by the libretro bootstrap before Player::Run() creates the logo scene.
   This makes the logo scene skip its delay and sends the title scene directly
   into the RPG Maker 2003 battle-test path. */
void OffAuroraInitBattleMode() {
    Game_Battle::battle_test.enabled = true;
    /* Old 3DS target: preserve the 60 Hz simulation/audio updates while
       rendering/transferring 30 frames per second to reduce CPU load. */
    Player::SetFrameSkip(50);
}

/* Called by Player::CreateGameObjects after the real OFF LDB has loaded. */
bool OffAuroraPrepareDedanBattle() {
    const int troop_id = find_dedan_troop();
    if (!troop_id) {
        dedan_battle_failed = true;
        Game_Battle::battle_test.enabled = false;
        return false;
    }
    Game_Battle::battle_test.troop_id = troop_id;
    dedan_battle_ready = true;
    return true;
}

/* Called by Player::SetupBattleTest after EasyRPG builds its test party.
   Actor and item IDs are resolved from the original LDB. */
bool OffAuroraApplyDedanProfile() {
    if (!Main_Data::game_party || !Main_Data::game_actors) {
        dedan_profile_failed = true;
        return false;
    }

    int batter_id = 0, alpha_id = 0;
    int luck_ticket_id = 0, silver_flesh_id = 0, joker_id = 0;

    for (size_t i = 1; i < lcf::Data::actors.size(); ++i) {
        auto *actor = lcf::ReaderUtil::GetElement(lcf::Data::actors,
                                                   static_cast<int>(i));
        if (!actor) continue;
        const auto name = canonical_name(actor->name);
        /* OFF's supplied French database names these actors "Le batteur"
           and "Alpha"; other translations commonly keep the English labels. */
        if (name == "thebatter" || name == "batter" || name == "lebatteur")
            batter_id = static_cast<int>(i);
        if (name == "addonalpha" || name == "alpha")
            alpha_id = static_cast<int>(i);
    }
    for (size_t i = 1; i < lcf::Data::items.size(); ++i) {
        auto *item = lcf::ReaderUtil::GetElement(lcf::Data::items,
                                                  static_cast<int>(i));
        if (!item) continue;
        const auto name = canonical_name(item->name);
        /* French OFF: Billet de chance / Chair argent / Joker. */
        if (name == "luckticket" || name == "billetdechance")
            luck_ticket_id = static_cast<int>(i);
        if (name == "silverflesh" || name == "chairargent")
            silver_flesh_id = static_cast<int>(i);
        if (name == "joker") joker_id = static_cast<int>(i);
    }
    if (!batter_id || !alpha_id || !luck_ticket_id ||
        !silver_flesh_id || !joker_id) {
        dedan_profile_failed = true;
        return false;
    }

    Main_Data::game_party->Clear();
    Main_Data::game_party->AddActor(batter_id);
    Main_Data::game_party->AddActor(alpha_id);
    for (int id : {batter_id, alpha_id}) {
        Game_Actor *actor = Main_Data::game_actors->GetActor(id);
        if (!actor) return false;
        actor->ChangeLevel(7, nullptr);
        actor->SetHp(actor->GetMaxHp());
        actor->SetSp(actor->GetMaxSp());
    }
    Main_Data::game_party->AddItem(luck_ticket_id, 5);
    Main_Data::game_party->AddItem(silver_flesh_id, 5);
    Main_Data::game_party->AddItem(joker_id, 5);
    dedan_profile_ready = true;
    dedan_profile_failed = false;
    return true;
}

extern "C" int off_easyrpg_application_main(void) {
    char game_dir[640] = {};
    if (!off_choose_game_directory(game_dir, sizeof(game_dir))) {
        gfx_clear(SCREEN_TOP, RGB(8, 8, 12));
        gfx_clear(SCREEN_BOTTOM, RGB(8, 8, 12));
        gfx_print(SCREEN_TOP, 16, 20, FONT_TITLE, COLOR_WHITE, "OFF");
        gfx_print(SCREEN_BOTTOM, 10, 28, FONT_REGULAR, COLOR_WHITE,
                  "Game data not found");
        gfx_print(SCREEN_BOTTOM, 10, 58, FONT_SMALL, COLOR_GRAY,
                  "Add an OFF translation under the OFF app folder");
        while (app_loop() && !(hid_keys_down() & KEY_START)) {}
        return 1;
    }

    system_path = app_dir();
    save_path = game_dir;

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

    while (app_loop() && !exit_requested) {
        if (frame_time_callback) frame_time_callback(16667);
        retro_run();
        if (audio_output.callback) audio_output.callback();
    }

    off_aurora_audio_enable(0);
    if (audio_output.set_state) audio_output.set_state(false);
    if (core_loaded) retro_unload_game();
    retro_deinit();
    return 0;
}
