#!/usr/bin/env python3
"""Backport the full AuroraOS dual-screen path onto the exact run-476 engine.

The original OFF game archive is not edited. The top display receives the
world/art layer; the bottom display receives a stretched copy of that scene
with RPG Maker windows composited at their original pixel size.
"""
from pathlib import Path
import re
import shutil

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

# BaseUi exposes an optional native secondary surface. Other platforms remain
# unchanged and return an empty BitmapRef.
replace_once("src/baseui.h",
    "\tBitmapRef& GetDisplaySurface();\n",
    "\tBitmapRef& GetDisplaySurface();\n"
    "\tvirtual BitmapRef GetBottomSurface() const { return BitmapRef(); }\n")

# Aurora renders the world at 416x240, with a 320x240 bottom surface.
replace_once("src/platform/auroraos/ui.h",
    "#include <array>\n#include <memory>\n",
    "#include <array>\n#include <cstdint>\n#include <memory>\n")

replace_once("src/platform/auroraos/ui.h",
    "    void UpdateDisplay() override;\n",
    "    void UpdateDisplay() override;\n"
    "    BitmapRef GetBottomSurface() const override { return bottom_surface_; }\n")

replace_once("src/platform/auroraos/ui.h",
    "private:\n"
    "    bool stretch_ = false;\n"
    "    bool touch_enabled_ = true;\n",
    "private:\n"
    "    BitmapRef bottom_surface_;\n"
    "    std::array<uint32_t, 400> top_x_map_{};\n"
    "    std::array<uint32_t, 240> top_y_map_{};\n"
    "    int map_src_w_ = 0;\n"
    "    int map_src_h_ = 0;\n"
    "    bool run11_supported_ = false;\n"
    "    bool touch_enabled_ = true;\n"
    "    bool vChangeDisplaySurfaceResolution(int new_width, int new_height) override;\n")

# Install the ARM11 worker sources into the pinned engine checkout.
worker_dir = ROOT / "src/platform/auroraos/arm11"
worker_dir.mkdir(parents=True, exist_ok=True)
shutil.copyfile(Path("patches/aurora/arm11/blit11.c"), worker_dir / "blit11.c")
shutil.copyfile(Path("patches/aurora/arm11/blit11.ld"), worker_dir / "blit11.ld")
shutil.copyfile(Path("patches/aurora/blit11.h"), ROOT / "src/platform/auroraos/blit11.h")
(ROOT / "tools").mkdir(parents=True, exist_ok=True)
shutil.copyfile(Path("tools/build_blit11.py"), ROOT / "tools/build_blit11.py")

# Aurora SDK worker support. The generated audio header and worker blob are
# supplied by the build workflow before CMake compilation.
replace_once("src/platform/auroraos/ui.cpp",
    "/* AuroraOS native UI backend for EasyRPG Player. */\n"
    "/* The SDK owns both screen buffers; this backend copies the composed Player\n"
    " * frame into the top-screen BGR framebuffer and leaves the bottom screen for\n"
    " * touch input / future message-window presentation.\n"
    " */\n",
    "/* AuroraOS dual-screen backend: game world on top, native-size UI below. */\n")

replace_once("src/platform/auroraos/ui.cpp",
    "#include <aurora_app.h>\n",
    "#include <aurora_app.h>\n"
    "#include \"aurora_core_audio.h\"\n")

replace_once("src/platform/auroraos/ui.cpp",
    "#include <cstdint>\n",
    "#include <cstdint>\n"
    "#include <cstring>\n")

replace_once("src/platform/auroraos/ui.cpp",
    '#include "bitmap.h"\n',
    '#include "bitmap.h"\n'
    '#include "blit11.h"\n'
    '#include "blit11_blob.h"\n')

replace_once("src/platform/auroraos/ui.cpp",
    "AuroraUi::AuroraUi(int width, int height, const Game_Config& cfg)\n",
    """extern "C" void os_cache_sync(void);

namespace {

static inline void run11_invalidate_line(const volatile void* address) {
    __asm__ volatile("mcr p15, 0, %0, c7, c6, 1" :: "r"(address) : "memory");
}

bool run11_core_idle(volatile AudioCtrl* ctrl) {
    run11_invalidate_line(&ctrl->ack_seq);
    return ctrl->ack_seq == ctrl->cmd_seq;
}

bool run11_wait_idle(volatile AudioCtrl* ctrl, uint32_t timeout_ms) {
    const uint32_t start = sys_millis();
    while (!run11_core_idle(ctrl)) {
        if (sys_millis() - start > timeout_ms) return false;
    }
    return true;
}

bool run11_blit(const AuroraBlitParams& params) {
    volatile AudioCtrl* ctrl =
        reinterpret_cast<volatile AudioCtrl*>(AUDIO_CTRL_ADDR);
    if (!run11_wait_idle(ctrl, 2000)) return false;

    AuroraBlitParams* shared =
        reinterpret_cast<AuroraBlitParams*>(BLIT11_PARAMS);
    *shared = params;
    os_cache_sync();

    ctrl->cmd = AUDIO_CMD_RUN11;
    ctrl->arg0 = BLIT11_CODE;
    ctrl->arg1 = BLIT11_PARAMS;
    os_cache_sync();
    ctrl->cmd_seq = ctrl->cmd_seq + 1;
    os_cache_sync();
    return run11_wait_idle(ctrl, 500);
}

} // namespace

AuroraUi::AuroraUi(int width, int height, const Game_Config& cfg)
""")

replace_once("src/platform/auroraos/ui.cpp",
    "    SetIsFullscreen(true);\n"
    "    stretch_ = vcfg.stretch.Get();\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n",
    "    SetIsFullscreen(true);\n"
    "    SetGameResolution(ConfigEnum::GameResolution::Widescreen);\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n"
    "    bottom_surface_ = Bitmap::Create(SCREEN_BOTTOM_WIDTH, SCREEN_HEIGHT, Color(0, 0, 0, 255));\n"
    "\n"
    "    // Use AuroraOS's ARM11 worker for the final framebuffer conversion when\n"
    "    // the installed core supports bounded RUN11 jobs. ARM9 fallback remains.\n"
    "    if (app_from_home()) {\n"
    "        volatile AudioCtrl* ctrl = reinterpret_cast<volatile AudioCtrl*>(AUDIO_CTRL_ADDR);\n"
    "        os_cache_sync();\n"
    "        if (ctrl->magic == AUDIO_MAGIC && ctrl->version >= AUDIO_RUN11_VERSION &&\n"
    "            BLIT11_SIZE <= BLIT11_CODE_MAX) {\n"
    "            std::memcpy(reinterpret_cast<void*>(BLIT11_CODE), blit11_blob, BLIT11_SIZE);\n"
    "            os_cache_sync();\n"
    "            run11_supported_ = true;\n"
    "        }\n"
    "    }\n")

replace_once("src/platform/auroraos/ui.cpp",
    "AuroraUi::~AuroraUi() = default;\n",
    "bool AuroraUi::vChangeDisplaySurfaceResolution(int new_width, int new_height) {\n"
    "    if (new_width <= 0 || new_height <= 0) return false;\n"
    "    current_display_mode.width = new_width;\n"
    "    current_display_mode.height = new_height;\n"
    "    main_surface = Bitmap::Create(new_width, new_height, Color(0, 0, 0, 255));\n"
    "    map_src_w_ = 0;\n"
    "    map_src_h_ = 0;\n"
    "    return true;\n"
    "}\n\n"
    "AuroraUi::~AuroraUi() = default;\n")

replace_once("src/platform/auroraos/ui.cpp",
    "        mouse_pos.x = hid_touch_x() * current_display_mode.width /\n"
    "                      SCREEN_BOTTOM_WIDTH;\n"
    "        const int lower_start = current_display_mode.height / 2;\n"
    "        mouse_pos.y = lower_start + hid_touch_y() *\n"
    "            (current_display_mode.height - lower_start) / SCREEN_HEIGHT;\n",
    "        const int crop_x = std::max(0, (current_display_mode.width - SCREEN_BOTTOM_WIDTH) / 2);\n"
    "        mouse_pos.x = std::min(current_display_mode.width - 1, crop_x + hid_touch_x());\n"
    "        mouse_pos.y = hid_touch_y() * current_display_mode.height / SCREEN_HEIGHT;\n")

replace_regex_once("src/platform/auroraos/ui.cpp",
    r"void AuroraUi::UpdateDisplay\(\) \{.*?\n\}\n\nvoid AuroraUi::ToggleStretch\(\)",
    r"""void AuroraUi::UpdateDisplay() {
    if (!main_surface || !bottom_surface_) return;

    const int src_w = main_surface->GetWidth();
    const int src_h = main_surface->GetHeight();
    const int src_pitch = main_surface->pitch();
    const int bottom_pitch = bottom_surface_->pitch();
    const auto* src = static_cast<const uint8_t*>(main_surface->pixels());
    const auto* bottom_src = static_cast<const uint8_t*>(bottom_surface_->pixels());
    uint8_t* dst = gfx_framebuffer(SCREEN_TOP);
    uint8_t* lower = gfx_framebuffer(SCREEN_BOTTOM);
    if (!src || !bottom_src || !dst || !lower ||
        src_w <= 0 || src_h <= 0 || src_pitch <= 0 || bottom_pitch <= 0) return;

    constexpr int draw_w = SCREEN_TOP_WIDTH;
    constexpr int draw_h = SCREEN_HEIGHT;
    if (map_src_w_ != src_w || map_src_h_ != src_h) {
        for (int x = 0; x < draw_w; ++x)
            top_x_map_[x] = static_cast<uint32_t>(std::min(src_w - 1, (x * src_w) / draw_w));
        for (int y = 0; y < draw_h; ++y)
            top_y_map_[y] = static_cast<uint32_t>(std::min(src_h - 1, (y * src_h) / draw_h));
        map_src_w_ = src_w;
        map_src_h_ = src_h;
    }

    if (run11_supported_) {
        const AuroraBlitParams params = {
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(src)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bottom_src)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dst)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lower)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(top_x_map_.data())),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(top_y_map_.data())),
            static_cast<uint32_t>(src_pitch),
            static_cast<uint32_t>(bottom_pitch),
            static_cast<uint32_t>(draw_w),
            static_cast<uint32_t>(draw_h),
            0u,
            0u
        };
        if (run11_blit(params)) {
            gfx_mark(SCREEN_TOP);
            gfx_mark(SCREEN_BOTTOM);
            return;
        }
        run11_supported_ = false;
    }

    // Full-screen top view: 416x240 world is mapped to 400x240 without bars.
    for (int x = 0; x < draw_w; ++x) {
        const uint8_t* column = src + top_x_map_[x] * 4u;
        uint8_t* q = dst + (x * SCREEN_HEIGHT + SCREEN_HEIGHT - 1) * 3;
        for (int y = 0; y < draw_h; ++y) {
            const uint8_t* p = column + top_y_map_[y] * src_pitch;
            q[0] = p[0];
            q[1] = p[1];
            q[2] = p[2];
            q -= 3;
        }
    }

    // Bottom is already composed at 320x240; copy windows and background 1:1.
    for (int x = 0; x < SCREEN_BOTTOM_WIDTH; ++x) {
        const uint8_t* column = bottom_src + x * 4u;
        uint8_t* q = lower + (x * SCREEN_HEIGHT + SCREEN_HEIGHT - 1) * 3;
        for (int y = 0; y < SCREEN_HEIGHT; ++y) {
            const uint8_t* p = column + y * bottom_pitch;
            q[0] = p[0];
            q[1] = p[1];
            q[2] = p[2];
            q -= 3;
        }
    }
    gfx_mark(SCREEN_TOP);
    gfx_mark(SCREEN_BOTTOM);
}

void AuroraUi::ToggleStretch()""")

replace_once("src/platform/auroraos/ui.cpp",
    "void AuroraUi::ToggleStretch() {\n"
    "    stretch_ = !stretch_;\n"
    "    vcfg.stretch.Set(stretch_);\n"
    "}\n",
    "void AuroraUi::ToggleStretch() {\n"
    "    // AuroraOS uses the full-screen dual-display layout.\n"
    "}\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    cfg.stretch.SetOptionVisible(true);\n",
    "    cfg.stretch.SetOptionVisible(false);\n")

# Graphics routes all RPG Maker windows to the touchscreen. The bottom
# background is a stretched world-only frame; the UI layer is cropped at 1:1.
replace_once("src/graphics.cpp",
    '#include "graphics.h"\n',
    '#include "graphics.h"\n#include "bitmap.h"\n#include <algorithm>\n')

replace_once("src/graphics.cpp",
    "\tstd::shared_ptr<Scene> current_scene;\n",
    "\tstd::shared_ptr<Scene> current_scene;\n"
    "#ifdef OFF_AURORAOS_BUILD\n"
    "\tBitmapRef aurora_ui_surface;\n"
    "#endif\n")

replace_once("src/graphics.cpp",
    "\tfps_overlay.reset();\n",
    "#ifdef OFF_AURORAOS_BUILD\n"
    "\taurora_ui_surface.reset();\n"
    "#endif\n"
    "\tfps_overlay.reset();\n")

replace_regex_once("src/graphics.cpp",
    r"void Graphics::Draw\(Bitmap& dst\) \{.*?\n\}",
    r"""void Graphics::Draw(Bitmap& dst) {
    auto& transition = Transition::instance();

    auto min_z = std::numeric_limits<Drawable::Z_t>::min();
    auto max_z = std::numeric_limits<Drawable::Z_t>::max();
    if (transition.IsActive()) {
        min_z = transition.GetZ();
    } else if (transition.IsErasedNotActive()) {
        min_z = transition.GetZ() + 1;
        dst.Clear();
    }

#ifdef OFF_AURORAOS_BUILD
    if (auto bottom = DisplayUi->GetBottomSurface()) {
        // During transitions, mirror the composed transition frame to both
        // screens and avoid presenting stale windows.
        if (transition.IsActive() || transition.IsErasedNotActive()) {
            LocalDraw(dst, min_z, max_z);
            bottom->StretchBlit(bottom->GetRect(), dst, dst.GetRect(), 255);
            return;
        }

        // Top screen: world, characters, pictures and title artwork only.
        LocalDraw(dst, min_z, Priority_Window - 1);

        // Bottom screen: same scene as a full-screen background, with the
        // original RPG Maker windows composited afterward at native size.
        bottom->Fill(Color(0, 0, 0, 255));
        bottom->StretchBlit(bottom->GetRect(), dst, dst.GetRect(), 255);

        if (!aurora_ui_surface ||
            aurora_ui_surface->GetWidth() != dst.GetWidth() ||
            aurora_ui_surface->GetHeight() != dst.GetHeight()) {
            aurora_ui_surface = Bitmap::Create(
                dst.GetWidth(), dst.GetHeight(), Color(0, 0, 0, 0));
        }
        aurora_ui_surface->Fill(Color(0, 0, 0, 0));
        LocalDraw(*aurora_ui_surface, Priority_Window, max_z);

        const int crop_x = std::max(0, (dst.GetWidth() - bottom->GetWidth()) / 2);
        bottom->Blit(0, 0, *aurora_ui_surface,
            Rect(crop_x, 0, bottom->GetWidth(), bottom->GetHeight()), 255);

        // Keep the top-screen world free of message/menu windows.
        LocalDraw(dst, Priority_Transition, max_z);
        return;
    }
#endif

    LocalDraw(dst, min_z, max_z);
}""")

# A simple map HUD uses the game's real HP and SP term (OFF labels it CP).
# It is hidden while a message window is active, which takes the lower screen.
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
        Window_Message* message = Game_Message::GetWindow();
        if ((message && message->IsVisible()) || !Main_Data::game_party || !contents) {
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

# Stretch only the title background art. Menu commands remain native-size UI
# and are routed to the bottom screen by Graphics::Draw.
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

print("Applied AuroraOS full-screen dual display, native-size UI, HP/CP HUD, and ARM11 blitter.")
