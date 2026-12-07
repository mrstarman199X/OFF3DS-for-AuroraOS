#!/usr/bin/env python3
"""Apply the AuroraOS dual-screen display patch to the pinned Player checkout.

This patch is deliberately applied during the OFF build; it does not modify the
original game archive or any RPG Maker map, event, graphic, or audio asset.
"""
from pathlib import Path
import re

ROOT = Path("EasyRPG")

def replace_once(path: str, old: str, new: str) -> None:
    p = ROOT / path
    data = p.read_text(encoding="utf-8")
    count = data.count(old)
    if count != 1:
        raise SystemExit(f"{path}: expected one patch anchor, found {count}: {old[:100]!r}")
    p.write_text(data.replace(old, new, 1), encoding="utf-8")

def replace_regex_once(path: str, pattern: str, replacement: str) -> None:
    p = ROOT / path
    data = p.read_text(encoding="utf-8")
    updated, count = re.subn(pattern, replacement, data, count=1, flags=re.S)
    if count != 1:
        raise SystemExit(f"{path}: expected one regex patch anchor, found {count}")
    p.write_text(updated, encoding="utf-8")

# Graphics are separated by z-layer: world/art on the top screen, windows on
# the touch screen, and transitions/overlays composed over both.
replace_once("src/graphics.h",
    "\tvoid Draw(Bitmap& dst);\n",
    "\tvoid Draw(Bitmap& dst);\n"
    "\tvoid DrawAuroraBackground(Bitmap& dst);\n"
    "\tvoid DrawAuroraUi(Bitmap& dst);\n"
    "\tvoid DrawAuroraOverlay(Bitmap& dst);\n")

replace_once("src/graphics.cpp",
    "\tstd::shared_ptr<Scene> current_scene;\n",
    "\tstd::shared_ptr<Scene> current_scene;\n"
    "\tbool aurora_scene_changed = true;\n")

replace_regex_once("src/graphics.cpp",
    r"(void Graphics::Draw\(Bitmap& dst\) \{.*?\n\})\n\nvoid Graphics::LocalDraw",
    r"""\1

void Graphics::DrawAuroraBackground(Bitmap& dst) {
	auto& transition = Transition::instance();
	if (transition.IsActive()) {
		return;
	}
	if (transition.IsErasedNotActive()) {
		dst.Clear();
		aurora_scene_changed = true;
		return;
	}

	if (aurora_scene_changed) {
		dst.Clear();
		aurora_scene_changed = false;
	}
	if (current_scene) {
		current_scene->DrawBackground(dst);
	}
	const auto min_z = std::numeric_limits<Drawable::Z_t>::min();
	LocalDraw(dst, min_z + 1, Priority_Window - 1);
}

void Graphics::DrawAuroraUi(Bitmap& dst) {
	auto& transition = Transition::instance();
	if (transition.IsActive() || transition.IsErasedNotActive()) {
		return;
	}
	LocalDraw(dst, Priority_Window, Priority_Transition - 1);
}

void Graphics::DrawAuroraOverlay(Bitmap& dst) {
	auto& transition = Transition::instance();
	const auto max_z = std::numeric_limits<Drawable::Z_t>::max();
	if (transition.IsActive()) {
		LocalDraw(dst, transition.GetZ(), max_z);
	} else if (transition.IsErasedNotActive()) {
		LocalDraw(dst, transition.GetZ() + 1, max_z);
	} else {
		LocalDraw(dst, Priority_Transition, max_z);
	}
}

void Graphics::LocalDraw""")

replace_once("src/graphics.cpp",
    "\tcurrent_scene = Scene::instance;\n",
    "\tcurrent_scene = Scene::instance;\n"
    "\taurora_scene_changed = true;\n")

# BaseUi keeps the normal one-surface renderer on other platforms. Aurora
# overrides this hook to render the same scene into world/UI/overlay layers.
replace_once("src/baseui.h",
    "\tvirtual void UpdateDisplay() = 0;\n",
    "\tvirtual void UpdateDisplay() = 0;\n"
    "\tvirtual void DrawScene();\n")

replace_once("src/baseui.cpp",
    '#include "baseui.h"\n',
    '#include "baseui.h"\n#include "graphics.h"\n')

replace_once("src/baseui.cpp",
    "BaseUi::BaseUi(const Game_Config& cfg)\n",
    "void BaseUi::DrawScene() {\n"
    "\tif (main_surface) {\n"
    "\t\tGraphics::Draw(*main_surface);\n"
    "\t}\n"
    "}\n\n"
    "BaseUi::BaseUi(const Game_Config& cfg)\n")

replace_once("src/player.cpp",
    "Graphics::Draw(*DisplayUi->GetDisplaySurface());",
    "DisplayUi->DrawScene();")

# The Aurora display uses the official 416x240 widescreen game viewport. This
# exposes only existing map tiles; no map files or events are enlarged/edited.
replace_once("src/platform/auroraos/ui.h",
    "    void UpdateDisplay() override;\n",
    "    void UpdateDisplay() override;\n"
    "    void DrawScene() override;\n")

replace_once("src/platform/auroraos/ui.h",
    "    void DrawScene() override;\n",
    "    void DrawScene() override;\n"
    "    bool vChangeDisplaySurfaceResolution(int new_width, int new_height) override;\n")

replace_once("src/platform/auroraos/ui.h",
    "    bool stretch_ = false;\n"
    "    bool touch_enabled_ = true;\n",
    "    bool touch_enabled_ = true;\n"
    "    BitmapRef background_surface;\n"
    "    BitmapRef ui_surface;\n"
    "    BitmapRef overlay_surface;\n")

replace_once("src/platform/auroraos/ui.cpp",
    "/* AuroraOS native UI backend for EasyRPG Player. */\n"
    "/* The SDK owns both screen buffers; this backend copies the composed Player\n"
    " * frame into the top-screen BGR framebuffer and leaves the bottom screen for\n"
    " * touch input / future message-window presentation.\n"
    " */\n",
    "/* AuroraOS dual-screen UI backend: world/art on top, native-size windows on\n"
    " * the touch screen. Original game assets and event data remain unchanged.\n"
    " */\n")

replace_once("src/platform/auroraos/ui.cpp",
    '#include "bitmap.h"\n',
    '#include <array>\n#include "bitmap.h"\n#include "graphics.h"\n#include "transition.h"\n')

replace_once("src/platform/auroraos/ui.cpp",
    "AuroraUi::~AuroraUi() = default;\n",
    "bool AuroraUi::vChangeDisplaySurfaceResolution(int new_width, int new_height) {\n"
    "    if (new_width <= 0 || new_height <= 0) return false;\n"
    "    current_display_mode.width = new_width;\n"
    "    current_display_mode.height = new_height;\n"
    "    main_surface = Bitmap::Create(new_width, new_height, Color(0, 0, 0, 255));\n"
    "    background_surface = Bitmap::Create(new_width, new_height, Color(0, 0, 0, 255));\n"
    "    ui_surface = Bitmap::Create(new_width, new_height, Color(0, 0, 0, 0));\n"
    "    overlay_surface = Bitmap::Create(new_width, new_height, Color(0, 0, 0, 0));\n"
    "    return true;\n"
    "}\n\n"
    "AuroraUi::~AuroraUi() = default;\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    stretch_ = vcfg.stretch.Get();\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n",
    "    SetGameResolution(ConfigEnum::GameResolution::Widescreen);\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n"
    "    background_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n"
    "    ui_surface = Bitmap::Create(width, height, Color(0, 0, 0, 0));\n"
    "    overlay_surface = Bitmap::Create(width, height, Color(0, 0, 0, 0));\n")

replace_once("src/platform/auroraos/ui.cpp",
    "        mouse_pos.x = hid_touch_x() * current_display_mode.width /\n"
    "                      SCREEN_BOTTOM_WIDTH;\n"
    "        const int lower_start = current_display_mode.height / 2;\n"
    "        mouse_pos.y = lower_start + hid_touch_y() *\n"
    "            (current_display_mode.height - lower_start) / SCREEN_HEIGHT;\n",
    "        const int source_width = current_display_mode.width;\n"
    "        const int source_x = std::max(0, (source_width - SCREEN_BOTTOM_WIDTH) / 2);\n"
    "        const int destination_x = std::max(0, (SCREEN_BOTTOM_WIDTH - source_width) / 2);\n"
    "        const int touch_x = std::max(0, std::min(SCREEN_BOTTOM_WIDTH - 1,\n"
    "            hid_touch_x() - destination_x));\n"
    "        mouse_pos.x = std::min(source_width - 1, source_x + touch_x);\n"
    "        mouse_pos.y = hid_touch_y() * current_display_mode.height / SCREEN_HEIGHT;\n")

replace_regex_once("src/platform/auroraos/ui.cpp",
    r"void AuroraUi::UpdateDisplay\(\) \{.*?\n\}\n\nvoid AuroraUi::ToggleStretch\(\)",
    r"""void AuroraUi::DrawScene() {
    if (!main_surface) return;

    const int width = main_surface->GetWidth();
    const int height = main_surface->GetHeight();
    if (!background_surface || background_surface->GetWidth() != width ||
        background_surface->GetHeight() != height) {
        background_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));
        ui_surface = Bitmap::Create(width, height, Color(0, 0, 0, 0));
        overlay_surface = Bitmap::Create(width, height, Color(0, 0, 0, 0));
    }

    const auto& transition = Transition::instance();
    if (!transition.IsActive()) {
        if (transition.IsErasedNotActive()) {
            background_surface->Clear();
            ui_surface->Fill(Color(0, 0, 0, 0));
        } else {
            Graphics::DrawAuroraBackground(*background_surface);
            ui_surface->Fill(Color(0, 0, 0, 0));
            Graphics::DrawAuroraUi(*ui_surface);
        }
    }

    overlay_surface->Fill(Color(0, 0, 0, 0));
    Graphics::DrawAuroraOverlay(*overlay_surface);

    main_surface->Blit(0, 0, *background_surface, background_surface->GetRect(), 255);
    main_surface->Blit(0, 0, *ui_surface, ui_surface->GetRect(), 255);
    main_surface->Blit(0, 0, *overlay_surface, overlay_surface->GetRect(), 255);
}

void AuroraUi::UpdateDisplay() {
    if (!background_surface || !ui_surface || !overlay_surface) return;

    const int src_w = background_surface->GetWidth();
    const int src_h = background_surface->GetHeight();
    const int bg_pitch = background_surface->pitch();
    const int ui_pitch = ui_surface->pitch();
    const int overlay_pitch = overlay_surface->pitch();
    const auto* bg = static_cast<const uint8_t*>(background_surface->pixels());
    const auto* ui = static_cast<const uint8_t*>(ui_surface->pixels());
    const auto* overlay = static_cast<const uint8_t*>(overlay_surface->pixels());
    uint8_t* top = gfx_framebuffer(SCREEN_TOP);
    uint8_t* bottom = gfx_framebuffer(SCREEN_BOTTOM);
    if (!bg || !ui || !overlay || !top || !bottom ||
        src_w <= 0 || src_h <= 0 || bg_pitch <= 0 || ui_pitch <= 0 || overlay_pitch <= 0) return;

    auto blend = [](uint8_t* dst, const uint8_t* src) {
        const unsigned a = src[3];
        if (a == 255) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
        } else if (a != 0) {
            const unsigned inv = 255 - a;
            dst[0] = static_cast<uint8_t>((src[0] * a + dst[0] * inv + 127) / 255);
            dst[1] = static_cast<uint8_t>((src[1] * a + dst[1] * inv + 127) / 255);
            dst[2] = static_cast<uint8_t>((src[2] * a + dst[2] * inv + 127) / 255);
        }
    };

    const int ui_copy_width = std::min(src_w, SCREEN_BOTTOM_WIDTH);
    const int ui_source_x = std::max(0, (src_w - SCREEN_BOTTOM_WIDTH) / 2);
    const int ui_destination_x = std::max(0, (SCREEN_BOTTOM_WIDTH - src_w) / 2);

    std::array<int, SCREEN_TOP_WIDTH> top_x{};
    std::array<int, SCREEN_BOTTOM_WIDTH> bottom_x{};
    std::array<int, SCREEN_HEIGHT> source_y{};
    for (int x = 0; x < SCREEN_TOP_WIDTH; ++x) top_x[x] = (x * src_w) / SCREEN_TOP_WIDTH;
    for (int x = 0; x < SCREEN_BOTTOM_WIDTH; ++x) bottom_x[x] = (x * src_w) / SCREEN_BOTTOM_WIDTH;
    for (int y = 0; y < SCREEN_HEIGHT; ++y) source_y[y] = (y * src_h) / SCREEN_HEIGHT;

    gfx_clear(SCREEN_TOP, COLOR_BLACK);
    gfx_clear(SCREEN_BOTTOM, COLOR_BLACK);

    // Top screen: the complete world/title/battle artwork, filling 400x240.
    // Windows and text are deliberately excluded from this layer.
    for (int x = 0; x < SCREEN_TOP_WIDTH; ++x) {
        const int sx = top_x[x];
        for (int y = 0; y < SCREEN_HEIGHT; ++y) {
            const int sy = source_y[y];
            const uint8_t* p = bg + sy * bg_pitch + sx * 4;
            const uint8_t* o = overlay + sy * overlay_pitch + sx * 4;
            uint8_t* q = top + ((x * SCREEN_HEIGHT) + (SCREEN_HEIGHT - 1 - y)) * 3;
            q[0] = p[0]; q[1] = p[1]; q[2] = p[2];
            blend(q, o);
        }
    }
    gfx_mark(SCREEN_TOP);

    // Bottom screen: stretched scene background, then native-size windows.
    // Dialogue text/faces and menu text are never scaled with the background.
    for (int x = 0; x < SCREEN_BOTTOM_WIDTH; ++x) {
        const int sx = bottom_x[x];
        const bool has_ui = x >= ui_destination_x &&
            x < ui_destination_x + ui_copy_width;
        const int ux = ui_source_x + x - ui_destination_x;
        for (int y = 0; y < SCREEN_HEIGHT; ++y) {
            const int sy = source_y[y];
            const uint8_t* p = bg + sy * bg_pitch + sx * 4;
            const uint8_t* o = overlay + sy * overlay_pitch + sx * 4;
            uint8_t* q = bottom + ((x * SCREEN_HEIGHT) + (SCREEN_HEIGHT - 1 - y)) * 3;
            q[0] = p[0]; q[1] = p[1]; q[2] = p[2];
            if (has_ui) {
                const uint8_t* u = ui + y * ui_pitch + ux * 4;
                blend(q, u);
            }
            blend(q, o);
        }
    }
    gfx_mark(SCREEN_BOTTOM);
}

void AuroraUi::ToggleStretch()""")

replace_once("src/platform/auroraos/ui.cpp",
    "void AuroraUi::ToggleStretch() {\n"
    "    stretch_ = !stretch_;\n"
    "    vcfg.stretch.Set(stretch_);\n"
    "}\n",
    "void AuroraUi::ToggleStretch() {\n"
    "    // AuroraOS uses a fixed full-screen dual-display layout.\n"
    "}\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    cfg.stretch.SetOptionVisible(true);\n",
    "    cfg.stretch.SetOptionVisible(false);\n")

# Title art fills the upper display; command windows are routed to the lower
# display by the z-layer split above.
replace_once("src/scene_title.cpp",
    "\ttitle->SetBitmap(bitmapRef);\n\n"
    "\t// If the title sprite doesn't fill the screen, center it to support custom resolutions\n",
    "\ttitle->SetBitmap(bitmapRef);\n"
    "#if defined(OFF_AURORAOS_BUILD)\n"
    "\tBitmapRef full_title = Bitmap::Create(Player::screen_width, Player::screen_height, Color(0, 0, 0, 255));\n"
    "\tfull_title->StretchBlit(full_title->GetRect(), *bitmapRef, bitmapRef->GetRect(), 255);\n"
    "\ttitle->SetBitmap(full_title);\n"
    "\ttitle->SetX(0);\n"
    "\ttitle->SetY(0);\n"
    "\treturn;\n"
    "#endif\n\n"
    "\t// If the title sprite doesn't fill the screen, center it to support custom resolutions\n")

# A compact party panel uses the game's real HP and SP/CP terms and values.
# It appears on the touch screen during map exploration and hides for dialogue.
replace_once("src/scene_map.cpp",
    '#include "scene_map.h"\n',
    '#include <algorithm>\n#include <cstddef>\n#include "scene_map.h"\n#include "window_base.h"\n#include "bitmap.h"\n')

replace_once("src/scene_map.cpp",
    "using namespace std::chrono_literals;\n\n",
    """using namespace std::chrono_literals;

#if defined(OFF_AURORAOS_BUILD)
namespace {
class Window_AuroraPartyStatus final : public Window_Base {
public:
    Window_AuroraPartyStatus()
        : Window_Base(Player::message_box_offset_x, Player::screen_height - 80, 320, 80) {
        SetZ(Priority_Window + 40);
        SetContents(Bitmap::Create(width - 16, height - 16));
        SetVisible(true);
    }

    void Update() override {
        Window_Base::Update();
        if (Game_Message::IsMessageActive() || !Main_Data::game_party || !contents) {
            SetVisible(false);
            return;
        }
        SetVisible(true);
        contents->Clear();
        const auto actors = Main_Data::game_party->GetActors();
        const std::size_t count = std::min<std::size_t>(actors.size(), 4);
        for (std::size_t i = 0; i < count; ++i) {
            if (!actors[i]) continue;
            const int y = static_cast<int>(i) * 16;
            DrawActorName(*actors[i], 0, y);
            DrawActorHp(*actors[i], 92, y, 4, true);
            DrawActorSp(*actors[i], 202, y, 4, true);
        }
    }
};
}
#endif

""")

replace_once("src/scene_map.h",
    "\tstd::unique_ptr<Window_Message> message_window;\n",
    "\tstd::unique_ptr<Window_Message> message_window;\n"
    "#if defined(OFF_AURORAOS_BUILD)\n"
    "\tstd::unique_ptr<Window_Base> aurora_status_window;\n"
    "#endif\n")

replace_once("src/scene_map.cpp",
    "\tmessage_window.reset(new Window_Message(Player::message_box_offset_x, Player::screen_height - MESSAGE_BOX_HEIGHT, MESSAGE_BOX_WIDTH, MESSAGE_BOX_HEIGHT));\n"
    "\n"
    "\tGame_Message::SetWindow(message_window.get());\n",
    "\tmessage_window.reset(new Window_Message(Player::message_box_offset_x, Player::screen_height - MESSAGE_BOX_HEIGHT, MESSAGE_BOX_WIDTH, MESSAGE_BOX_HEIGHT));\n"
    "\n"
    "\tGame_Message::SetWindow(message_window.get());\n"
    "#if defined(OFF_AURORAOS_BUILD)\n"
    "\taurora_status_window.reset(new Window_AuroraPartyStatus());\n"
    "#endif\n")

replace_once("src/scene_map.cpp",
    "void Scene_Map::UpdateGraphics() {\n"
    "\tspriteset->Update();\n"
    "}\n",
    "void Scene_Map::UpdateGraphics() {\n"
    "\tspriteset->Update();\n"
    "#if defined(OFF_AURORAOS_BUILD)\n"
    "\tif (aurora_status_window) aurora_status_window->Update();\n"
    "#endif\n"
    "}\n")

print("Applied AuroraOS dual-screen layout, widescreen viewport, touch mapping, and party HP/CP panel.")
