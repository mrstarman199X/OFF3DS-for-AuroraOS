#!/usr/bin/env python3
"""Apply the dual-screen and native-aspect map-viewport patch to the pinned run-476 engine."""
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

# The game canvas is 416x240. The physical top display is 400x240.
# Player offsets keep the original 320px-wide menus/dialogue centered.
replace_once("src/player.cpp",
    "\tMain_Data::Init();\n\n\tDisplayUi.reset();\n",
    "    Main_Data::Init();\n\n"
    "#if defined(PLAYER_AURORAOS)\n"
    "    Player::screen_width = 400;\n"
    "    Player::screen_height = 240;\n"
    "    Player::menu_offset_x = 40;\n"
    "    Player::menu_offset_y = 0;\n"
    "    Player::message_box_offset_x = 40;\n"
    "#endif\n\n"
    "    DisplayUi.reset();\n")

# Add a dedicated 320x240 touch-screen surface. Non-Aurora platforms keep the
# original renderer and receive an empty bottom-surface reference.
replace_once("src/baseui.h",
    "\tBitmapRef& GetDisplaySurface();\n",
    "\tBitmapRef& GetDisplaySurface();\n"
    "\tvirtual BitmapRef GetBottomSurface() const { return BitmapRef(); }\n")

# Remember the one legacy image path that intentionally keeps RGB values
# un-premultiplied in transparent pixels; binary-alpha OVER is not valid there.
replace_once("src/bitmap.h",
    "\tImageOpacity image_opacity = ImageOpacity::Alpha_8Bit;\n",
    "\tImageOpacity image_opacity = ImageOpacity::Alpha_8Bit;\n"
    "\tbool system_bg_preserve_color = false;\n");
replace_once("src/bitmap.cpp",
    "void Bitmap::ConvertImage(int& width, int& height, void*& pixels, bool transparent, uint32_t flags) {\n"
    "\tconst DynamicFormat& img_format = transparent ? image_format : opaque_image_format;",
    "void Bitmap::ConvertImage(int& width, int& height, void*& pixels, bool transparent, uint32_t flags) {\n"
    "\tsystem_bg_preserve_color = (flags & Flag_SystemBgPreserveColor) != 0;\n"
    "\tconst DynamicFormat& img_format = transparent ? image_format : opaque_image_format;");
replace_once("src/bitmap.cpp",
    "Bitmap::Bitmap(Bitmap const& source, Rect const& src_rect, bool transparent) {\n"
    "\tformat = (transparent ? pixel_format : opaque_pixel_format);",
    "Bitmap::Bitmap(Bitmap const& source, Rect const& src_rect, bool transparent) {\n"
    "\tsystem_bg_preserve_color = source.system_bg_preserve_color;\n"
    "\tformat = (transparent ? pixel_format : opaque_pixel_format);");

# Expose the selected bitmap channel layout via a read-only accessor.
replace_once("src/bitmap.h",
    "public:\n",
    "public:\n"
    "\tconst DynamicFormat& GetPixelFormat() const { return format; }\n")

replace_once("src/platform/auroraos/ui.h",
    "#include <memory>\n",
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
    "    std::array<uint32_t, 240> top_y_offset_{};\n"
    "    int map_src_w_ = 0;\n"
    "    int map_src_h_ = 0;\n"
    "    bool touch_enabled_ = true;\n"
    "    bool vChangeDisplaySurfaceResolution(int new_width, int new_height) override;\n")

replace_once("src/platform/auroraos/ui.cpp",
    "    SetIsFullscreen(true);\n"
    "    stretch_ = vcfg.stretch.Get();\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n",
    "    SetIsFullscreen(true);\n"
    "    touch_enabled_ = vcfg.touch_ui.Get();\n")
replace_once("src/platform/auroraos/ui.cpp",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n",
    "    main_surface = Bitmap::Create(width, height, Color(0, 0, 0, 255));\n"
    "    bottom_surface_ = Bitmap::Create(SCREEN_BOTTOM_WIDTH, SCREEN_HEIGHT, Color(0, 0, 0, 255));\n")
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
    // Bitmap::ChooseFormat may select a channel layout different from the
    // requested B8G8R8A8 format. Read the actual component byte offsets.
    const auto& src_format = main_surface->GetPixelFormat();
    const auto& bottom_format = bottom_surface_->GetPixelFormat();
    if (src_format.bytes != 4 || bottom_format.bytes != 4 ||
        src_format.r.bits != 8 || src_format.g.bits != 8 || src_format.b.bits != 8 ||
        bottom_format.r.bits != 8 || bottom_format.g.bits != 8 || bottom_format.b.bits != 8)
        return;
    const auto* src = static_cast<const uint8_t*>(main_surface->pixels());
    const auto* bottom_src = static_cast<const uint8_t*>(bottom_surface_->pixels());
    uint8_t* top = gfx_framebuffer(SCREEN_TOP);
    uint8_t* bottom = gfx_framebuffer(SCREEN_BOTTOM);
    if (!src || !bottom_src || !top || !bottom ||
        src_w <= 0 || src_h <= 0 || src_pitch <= 0 || bottom_pitch <= 0) return;

    constexpr int top_w = SCREEN_TOP_WIDTH;
    constexpr int screen_h = SCREEN_HEIGHT;
    if (map_src_w_ != src_w || map_src_h_ != src_h) {
        for (int x = 0; x < top_w; ++x)
            top_x_map_[x] = static_cast<uint32_t>((x * src_w) / top_w);
        for (int y = 0; y < screen_h; ++y)
            top_y_offset_[y] = static_cast<uint32_t>((y * src_h) / screen_h) * static_cast<uint32_t>(src_pitch);
        map_src_w_ = src_w;
        map_src_h_ = src_h;
    }

    // Transpose small tiles while converting. The game bitmap is row-major,
    // but Aurora's 3DS framebuffer is column-major. A direct per-column walk
    // causes a cache miss on nearly every source pixel; 8x8 tiles make source
    // reads contiguous and destination writes contiguous without extra full-frame
    // buffers or per-pixel division.
    constexpr int tile_size = 8;
    uint8_t tile[tile_size][tile_size][3];
    for (int y0 = 0; y0 < screen_h; y0 += tile_size) {
        const int th = std::min(tile_size, screen_h - y0);
        for (int x0 = 0; x0 < top_w; x0 += tile_size) {
            const int tw = std::min(tile_size, top_w - x0);
            for (int ty = 0; ty < th; ++ty) {
                const uint8_t* row = src + top_y_offset_[y0 + ty];
                for (int tx = 0; tx < tw; ++tx) {
                    const uint8_t* p = row + top_x_map_[x0 + tx] * 4u;
                    tile[ty][tx][0] = p[src_format.b.byte];
                    tile[ty][tx][1] = p[src_format.g.byte];
                    tile[ty][tx][2] = p[src_format.r.byte];
                }
            }
            for (int tx = 0; tx < tw; ++tx) {
                uint8_t* out = top + ((x0 + tx) * screen_h + screen_h - 1 - y0) * 3;
                for (int ty = 0; ty < th; ++ty) {
                    out[0] = tile[ty][tx][0];
                    out[1] = tile[ty][tx][1];
                    out[2] = tile[ty][tx][2];
                    out -= 3;
                }
            }
        }
    }

    for (int y0 = 0; y0 < screen_h; y0 += tile_size) {
        const int th = std::min(tile_size, screen_h - y0);
        for (int x0 = 0; x0 < SCREEN_BOTTOM_WIDTH; x0 += tile_size) {
            const int tw = std::min(tile_size, SCREEN_BOTTOM_WIDTH - x0);
            for (int ty = 0; ty < th; ++ty) {
                const uint8_t* row = bottom_src + (y0 + ty) * bottom_pitch + x0 * 4;
                for (int tx = 0; tx < tw; ++tx) {
                    const uint8_t* p = row + tx * 4;
                    tile[ty][tx][0] = p[bottom_format.b.byte];
                    tile[ty][tx][1] = p[bottom_format.g.byte];
                    tile[ty][tx][2] = p[bottom_format.r.byte];
                }
            }
            for (int tx = 0; tx < tw; ++tx) {
                uint8_t* out = bottom + ((x0 + tx) * screen_h + screen_h - 1 - y0) * 3;
                for (int ty = 0; ty < th; ++ty) {
                    out[0] = tile[ty][tx][0];
                    out[1] = tile[ty][tx][1];
                    out[2] = tile[ty][tx][2];
                    out -= 3;
                }
            }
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
    "    // Full-screen dual-display layout is fixed on AuroraOS.\n"
    "}\n")
replace_once("src/platform/auroraos/ui.cpp",
    "    cfg.stretch.SetOptionVisible(true);\n",
    "    cfg.stretch.SetOptionVisible(false);\n")

# Add an idle-map status panel and give map dialogue the full lower display.
replace_once("src/graphics.cpp",
    "#include \"graphics.h\"\n",
    "#include \"graphics.h\"\n"
    "#include \"main_data.h\"\n"
    "#include \"game_party.h\"\n"
    "#include \"game_actor.h\"\n"
    "#include \"game_message.h\"\n")

replace_once("src/scene_map.cpp",
    "\tmessage_window.reset(new Window_Message(Player::message_box_offset_x, Player::screen_height - MESSAGE_BOX_HEIGHT, MESSAGE_BOX_WIDTH, MESSAGE_BOX_HEIGHT));\n",
    "#ifdef PLAYER_AURORAOS\n"
    "    message_window.reset(new Window_Message(Player::message_box_offset_x, 16, MESSAGE_BOX_WIDTH, 224));\n"
    "#else\n"
    "\tmessage_window.reset(new Window_Message(Player::message_box_offset_x, Player::screen_height - MESSAGE_BOX_HEIGHT, MESSAGE_BOX_WIDTH, MESSAGE_BOX_HEIGHT));\n"
    "#endif\n")

# Draw the scene's world layer only on the top screen. The lower display is an
# independent UI surface; windows and text are composited there at native size.
replace_once("src/graphics.cpp",
    "\tstd::shared_ptr<Scene> current_scene;\n",
    "\tstd::shared_ptr<Scene> current_scene;\n"
    "#ifdef PLAYER_AURORAOS\n"
    "\tBitmapRef aurora_ui_surface;\n"
    "#endif\n")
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

#ifdef PLAYER_AURORAOS
    if (DisplayUi) {
        BitmapRef bottom = DisplayUi->GetBottomSurface();
        if (bottom) {
            if (transition.IsActive() || transition.IsErasedNotActive()) {
                LocalDraw(dst, min_z, max_z);
                // Keep transitions on the top display; never duplicate the world.
                bottom->Fill(Color(0, 0, 0, 255));
                return;
            }

            LocalDraw(dst, min_z, Priority_Window - 1);
            // Keep the lower display independent: never copy the map/world
            // canvas here. Only actual window/UI drawables are composited below.
            bottom->Fill(Color(0, 0, 0, 255));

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

            // The idle map view uses the lower display for readable character
            // stats only. Dialogue and all menu scenes keep their own windows.
            if (Scene::instance && Scene::instance->type == Scene::Map &&
                    !Game_Message::IsMessageActive() &&
                    !Game_Message::IsMessagePending() && Main_Data::game_party) {
                const auto actors = Main_Data::game_party->GetActors();
                int y = 4;
                for (const auto* actor : actors) {
                    if (y > 172) break;
                    if (!actor) continue;
                    bottom->TextDraw(16, y, 0, std::string(actor->GetName()));
                    bottom->TextDraw(16, y + 18, 0, "Health");
                    bottom->TextDraw(174, y + 18, 0,
                        std::to_string(actor->GetHp()) + " / " +
                        std::to_string(actor->GetMaxHp()));
                    bottom->TextDraw(16, y + 36, 0, "Competence");
                    bottom->TextDraw(174, y + 36, 0,
                        std::to_string(actor->GetSp()) + " / " +
                        std::to_string(actor->GetMaxSp()));
                    y += 56;
                }
            }
            LocalDraw(dst, Priority_Transition, max_z);
            return;
        }
    }
#endif
    LocalDraw(dst, min_z, max_z);
}""")

# The lower-screen overlay surface is transparent and recreated from scratch
# every frame. Clear's zero-fill is exactly transparent black and avoids the
# general Pixman solid-fill path for the full 416x240 surface.
replace_once("src/graphics.cpp",
    "            aurora_ui_surface->Fill(Color(0, 0, 0, 0));",
    "            aurora_ui_surface->Clear();");

# Opaque tile blits dominate the software map renderer. Pixman's generic
# composite path has significant per-call overhead on ARM946E-S. When source
# and destination formats match, copy the clipped rows directly; retain Pixman
# for aliasing or format conversions.
replace_once("src/bitmap.cpp",
    "void Bitmap::BlitFast(int x, int y, Bitmap const & src, Rect const & src_rect, Opacity const & opacity) {\n"
    "\tif (opacity.IsTransparent()) {\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tpixman_image_composite32(PIXMAN_OP_SRC,\n"
    "\t\tsrc.bitmap.get(),\n"
    "\t\tnullptr, bitmap.get(),\n"
    "\t\tsrc_rect.x, src_rect.y,\n"
    "\t\t0, 0,\n"
    "\t\tx, y,\n"
    "\t\tsrc_rect.width, src_rect.height);\n"
    "}",
    "void Bitmap::BlitFast(int x, int y, Bitmap const & src, Rect const & src_rect, Opacity const & opacity) {\n"
    "\tif (opacity.IsTransparent()) return;\n"
    "\n"
    "\t// Raw copies are safe only for fully opaque operations and exactly\n"
    "\t// matching channel masks. code_alpha() alone omits component bit widths\n"
    "\t// and can misclassify different pixel layouts as compatible.\n"
    "\tif (&src != this && opacity.IsOpaque() &&\n"
    "\t\tformat.bits == src.format.bits && format.bytes == src.format.bytes &&\n"
    "\t\tformat.r.mask == src.format.r.mask &&\n"
    "\t\tformat.g.mask == src.format.g.mask &&\n"
    "\t\tformat.b.mask == src.format.b.mask &&\n"
    "\t\tformat.a.mask == src.format.a.mask &&\n"
    "\t\tformat.alpha_type == src.format.alpha_type && bpp() > 0) {\n"
    "\t\tint sx = src_rect.x, sy = src_rect.y;\n"
    "\t\tint dx = x, dy = y;\n"
    "\t\tint w = src_rect.width, h = src_rect.height;\n"
    "\t\tif (sx < 0) { int n = -sx; sx = 0; dx += n; w -= n; }\n"
    "\t\tif (sy < 0) { int n = -sy; sy = 0; dy += n; h -= n; }\n"
    "\t\tif (dx < 0) { int n = -dx; dx = 0; sx += n; w -= n; }\n"
    "\t\tif (dy < 0) { int n = -dy; dy = 0; sy += n; h -= n; }\n"
    "\t\tw = std::min(w, std::min(src.width() - sx, width() - dx));\n"
    "\t\th = std::min(h, std::min(src.height() - sy, height() - dy));\n"
    "\t\tif (w <= 0 || h <= 0) return;\n"
    "\t\tconst size_t row_bytes = static_cast<size_t>(w) * static_cast<size_t>(bpp());\n"
    "\t\tconst auto* source = static_cast<const uint8_t*>(src.pixels()) +\n"
    "\t\t\tstatic_cast<size_t>(sy) * src.pitch() + static_cast<size_t>(sx) * src.bpp();\n"
    "\t\tauto* target = static_cast<uint8_t*>(pixels()) +\n"
    "\t\t\tstatic_cast<size_t>(dy) * pitch() + static_cast<size_t>(dx) * bpp();\n"
    "\t\tfor (int row = 0; row < h; ++row) {\n"
    "\t\t\tstd::memcpy(target, source, row_bytes);\n"
    "\t\t\ttarget += pitch();\n"
    "\t\t\tsource += src.pitch();\n"
    "\t\t}\n"
    "\t\treturn;\n"
    "\t}\n"
    "\n"
    "\tpixman_image_composite32(PIXMAN_OP_SRC, src.bitmap.get(), nullptr, bitmap.get(),\n"
    "\t\tsrc_rect.x, src_rect.y, 0, 0, x, y, src_rect.width, src_rect.height);\n"
    "}");

# Opaque sprite/image blits also bypass Pixman's generic compositor when safe.
# This makes the common no-effect sprite path use the same clipped row-copy fast
# path as opaque map tiles, while alpha-bearing sprites retain normal compositing.
replace_once("src/bitmap.cpp",
    "void Bitmap::Blit(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {\n"
    "\tif (opacity.IsTransparent()) {\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tauto mask = CreateMask(opacity, src_rect);",
    "void Bitmap::Blit(int x, int y, Bitmap const& src, Rect const& src_rect, Opacity const& opacity, Bitmap::BlendMode blend_mode) {\n"
    "\tif (opacity.IsTransparent()) {\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tif (&src != this && blend_mode == BlendMode::Default && opacity.IsOpaque() &&\n"
    "\t\tsrc.GetImageOpacity() == ImageOpacity::Opaque) {\n"
    "\t\tBlitFast(x, y, src, src_rect, opacity);\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tauto mask = CreateMask(opacity, src_rect);");

# Binary-alpha sprite images do not need general Pixman blending: in
# premultiplied-alpha OVER, alpha 0 keeps the destination and alpha 255 copies
# the source. Preserve Pixman for fractional alpha, masks, and other blend modes.
replace_once("src/bitmap.cpp",
    "\tif (&src != this && blend_mode == BlendMode::Default && opacity.IsOpaque() &&\n"
    "\t\tsrc.GetImageOpacity() == ImageOpacity::Opaque) {\n"
    "\t\tBlitFast(x, y, src, src_rect, opacity);\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tauto mask = CreateMask(opacity, src_rect);",
    "\tif (&src != this && blend_mode == BlendMode::Default && opacity.IsOpaque() &&\n"
    "\t\tsrc.GetImageOpacity() == ImageOpacity::Opaque) {\n"
    "\t\tBlitFast(x, y, src, src_rect, opacity);\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tif (&src != this &&\n"
    "\t\t(blend_mode == BlendMode::Default || blend_mode == BlendMode::Normal) &&\n"
    "\t\topacity.IsOpaque() && !src.system_bg_preserve_color &&\n"
    "\t\tsrc.GetTransparent() &&\n"
    "\t\tsrc.GetImageOpacity() == ImageOpacity::Alpha_1Bit &&\n"
    "\t\tformat.bits == 32 && src.format.bits == 32 &&\n"
    "\t\tformat.bytes == 4 && src.format.bytes == 4 &&\n"
    "\t\tformat.r.mask == src.format.r.mask &&\n"
    "\t\tformat.g.mask == src.format.g.mask &&\n"
    "\t\tformat.b.mask == src.format.b.mask &&\n"
    "\t\tformat.a.mask == src.format.a.mask &&\n"
    "\t\tformat.alpha_type == src.format.alpha_type) {\n"
    "\t\tint sx = src_rect.x, sy = src_rect.y;\n"
    "\t\tint dx = x, dy = y;\n"
    "\t\tint w = src_rect.width, h = src_rect.height;\n"
    "\t\tif (sx < 0) { int n = -sx; sx = 0; dx += n; w -= n; }\n"
    "\t\tif (sy < 0) { int n = -sy; sy = 0; dy += n; h -= n; }\n"
    "\t\tif (dx < 0) { int n = -dx; dx = 0; sx += n; w -= n; }\n"
    "\t\tif (dy < 0) { int n = -dy; dy = 0; sy += n; h -= n; }\n"
    "\t\tw = std::min(w, std::min(src.width() - sx, width() - dx));\n"
    "\t\th = std::min(h, std::min(src.height() - sy, height() - dy));\n"
    "\t\tif (w <= 0 || h <= 0) return;\n"
    "\t\tconst uint32_t alpha_mask = src.format.rgba_to_uint32_t(0, 0, 0, 0xFF);\n"
    "\t\tconst auto* source = reinterpret_cast<const uint32_t*>(\n"
    "\t\t\tstatic_cast<const uint8_t*>(src.pixels()) +\n"
    "\t\t\tstatic_cast<size_t>(sy) * src.pitch() + static_cast<size_t>(sx) * 4u);\n"
    "\t\tauto* target = reinterpret_cast<uint32_t*>(\n"
    "\t\t\tstatic_cast<uint8_t*>(pixels()) +\n"
    "\t\t\tstatic_cast<size_t>(dy) * pitch() + static_cast<size_t>(dx) * 4u);\n"
    "\t\tconst int source_stride = src.pitch() / 4;\n"
    "\t\tconst int target_stride = pitch() / 4;\n"
    "\t\tfor (int row = 0; row < h; ++row) {\n"
    "\t\t\tfor (int col = 0; col < w; ++col) {\n"
    "\t\t\t\tconst uint32_t pixel = source[col];\n"
    "\t\t\t\tif ((pixel & alpha_mask) != 0) target[col] = pixel;\n"
    "\t\t\t}\n"
    "\t\t\tsource += source_stride;\n"
    "\t\t\ttarget += target_stride;\n"
    "\t\t}\n"
    "\t\treturn;\n"
    "\t}\n\n"
    "\tauto mask = CreateMask(opacity, src_rect);");

# TilemapLayer::Draw runs several times per frame. Avoid two soft-float ceil()
# calls on ARM946E-S; integer ceiling division is exact for positive dimensions.
replace_once("src/tilemap_layer.cpp",
    "\tint tiles_x = (int)ceil(Player::screen_width / (float)TILE_SIZE);\n"
    "\tint tiles_y = (int)ceil(Player::screen_height / (float)TILE_SIZE);\n",
    "\tint tiles_x = (Player::screen_width + TILE_SIZE - 1) / TILE_SIZE;\n"
    "\tint tiles_y = (Player::screen_height + TILE_SIZE - 1) / TILE_SIZE;\n");

# Build the map tile-data cache in the same row-major order used by both
# the source map data and the frame renderer. This keeps initialization and
# full cache rebuilds sequential in memory instead of walking columns.
replace_once("src/tilemap_layer.cpp",
    "\tdata_cache_vec.resize(width * height);\n"
    "\tfor (int x = 0; x < width; x++) {\n"
    "\t\tfor (int y = 0; y < height; y++) {\n",
    "\tdata_cache_vec.resize(width * height);\n"
    "\tfor (int y = 0; y < height; ++y) {\n"
    "\t\tfor (int x = 0; x < width; ++x) {\n");

# The bottom surface has an RGBA format and the framebuffer copies RGB
# while treating black as the background. Clearing to transparent black gives
# the same visible result as filling opaque black before alpha compositing,
# without invoking Pixman's full-surface solid-fill operation.
replace_once("src/graphics.cpp",
    "            bottom->Fill(Color(0, 0, 0, 255));",
    "            bottom->Clear();");

# TilemapLayer::Draw runs once per z sublayer. Hoist map-Y wrapping and the
# row index out of the inner loop, and increment X/destination coordinates
# rather than recalculating them for every tile. Draw order, animation selection,
# bounds checks, and tile content remain unchanged.
replace_regex_once("src/tilemap_layer.cpp",
    r"for \(int y = 0; y < tiles_y; y\+\+\) \{\s+for \(int x = 0; x < tiles_x; x\+\+\) \{\s+// Get the real maps tile coordinates\s+int map_x = div_ox \+ x;\s+int map_y = div_oy \+ y;\s+if \(loop_h\) map_x = mod\(map_x, width\);\s+if \(loop_v\) map_y = mod\(map_y, height\);\s+bool out_of_bounds =\s+map_x < 0 \|\| map_x >= width \|\|\s+map_y < 0 \|\| map_y >= height;\s+if \(out_of_bounds\) \{\s+continue;\s+\}\s+int map_draw_x = x \* TILE_SIZE - mod_ox;\s+int map_draw_y = y \* TILE_SIZE - mod_oy;\s+// Get the tile data\s+TileData &tile = GetDataCache\(map_x, map_y\);",
    r"""for (int y = 0; y < tiles_y; ++y) {
        int map_y = div_oy + y;
        if (loop_v && height > 0) map_y = mod(map_y, height);
        const bool row_out_of_bounds = map_y < 0 || map_y >= height;
        const int map_row_offset = row_out_of_bounds ? 0 : map_y * width;
        const int first_map_x = (loop_h && width > 0) ? mod(div_ox, width) : div_ox;
        const int map_draw_y = y * TILE_SIZE - mod_oy;

        for (int x = 0, map_x = first_map_x, map_draw_x = -mod_ox;
             x < tiles_x;
             ++x,
             map_x = (loop_h && width > 0)
                 ? (map_x + 1 == width ? 0 : map_x + 1)
                 : map_x + 1,
             map_draw_x += TILE_SIZE) {
            if (row_out_of_bounds || map_x < 0 || map_x >= width) {
                continue;
            }

            TileData &tile = data_cache_vec[map_row_offset + map_x];""");

# Missing graphics are not development placeholders. OFF intentionally uses
# empty/black backgrounds in some scenes: use a solid black bitmap for missing
# opaque background resources, and an empty transparent bitmap for missing
# sprite/overlay resources. Never draw the generic checkerboard substitute.
replace_regex_once("src/cache.cpp",
    r"template<Material::Type T>\s*BitmapRef DrawCheckerboard\(\)\s*\{.*?\n\t\}",
    r"""template<Material::Type T>
    BitmapRef DrawCheckerboard() {
        static_assert(Material::REND < T && T < Material::END, "Invalid material.");
        const Spec& s = spec[T];
        if (s.transparent) {
            return Bitmap::Create(s.max_width, s.max_height, true);
        }
        return Bitmap::Create(s.max_width, s.max_height, Color(0, 0, 0, 255));
    }""");

print("Applied native 400x240 viewport, proper two-screen composition, native-size touch UI, and faster framebuffer conversion.")
