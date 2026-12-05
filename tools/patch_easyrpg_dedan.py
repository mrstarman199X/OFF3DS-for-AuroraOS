#!/usr/bin/env python3
"""Patch the pinned EasyRPG Player for a direct OFF Dedan battle boot."""
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else "vendor/easyrpg-player")
player = root / "src" / "player.cpp"
libretro_ui = root / "src" / "platform" / "libretro" / "ui.cpp"
for path in (player, libretro_ui):
    if not path.is_file():
        raise SystemExit(f"EasyRPG source not found: {path}")

text = player.read_text(encoding="utf-8")
# FileFinder::DumpFilesystem recursively walks the entire game tree only to
# print debug output. On SD this delays every boot, so omit that debug-only walk.
dump_block = (
    '\tif (shared_game_and_save_directory) {\n'
    '\t\tOutput::DebugStr("Game and Save Directory:");\n'
    '\t\tFileFinder::DumpFilesystem(FileFinder::Game());\n'
    '\t} else {\n'
    '\t\tOutput::Debug("Game Directory:");\n'
    '\t\tFileFinder::DumpFilesystem(FileFinder::Game());\n'
    '\t\tOutput::Debug("SaveDirectory:", save_path);\n'
    '\t\tFileFinder::DumpFilesystem(FileFinder::Save());\n'
    '\t}'
)
if "FileFinder::DumpFilesystem(FileFinder::Game());" in text:
    if dump_block not in text:
        raise SystemExit("Could not locate EasyRPG filesystem debug dump block")
    text = text.replace(dump_block,
        "#ifndef OFF_AURORA_DEDAN_TEST\n" + dump_block +
        "\n#endif // OFF_AURORA_DEDAN_TEST")
declarations = (
    "#ifdef OFF_AURORA_DEDAN_TEST\n"
    "extern bool OffAuroraApplyDedanProfile();\n"
    "extern bool OffAuroraPrepareDedanBattle();\n"
    "#endif\n\n"
)
if "OffAuroraPrepareDedanBattle" not in text:
    marker = "namespace Player {"
    if text.count(marker) != 1:
        raise SystemExit("Could not locate Player namespace in player.cpp")
    text = text.replace(marker, declarations + marker, 1)

start = text.find("void Player::CreateGameObjects()")
if start < 0:
    raise SystemExit("Could not locate Player::CreateGameObjects()")
load = text.find("\tLoadDatabase();", start)
if load < 0:
    raise SystemExit("Could not locate database load in CreateGameObjects()")
if "OffAuroraPrepareDedanBattle()" not in text[start:load + 400]:
    end = load + len("\tLoadDatabase();")
    text = text[:end] + (
        "\n#ifdef OFF_AURORA_DEDAN_TEST\n"
        "\tif (!OffAuroraPrepareDedanBattle()) {\n"
        "\t\tOutput::Error(\"OFF AuroraOS: Dedan troop was not found in RPG_RT.ldb\");\n"
        "\t}\n"
        "#endif"
    ) + text[end:]

start = text.find("void Player::SetupBattleTest()")
if start < 0:
    raise SystemExit("Could not locate Player::SetupBattleTest()")
needle = "\t\tMain_Data::game_party->SetupBattleTest();"
pos = text.find(needle, start)
if pos < 0:
    raise SystemExit("Could not locate EasyRPG battle-test party setup")
end = pos + len(needle)
if "OffAuroraApplyDedanProfile()" not in text[end:end + 500]:
    text = text[:end] + (
        "\n#ifdef OFF_AURORA_DEDAN_TEST\n"
        "\t\tif (!OffAuroraApplyDedanProfile()) {\n"
        "\t\t\tOutput::Error(\"OFF AuroraOS: Dedan party profile items or actors are missing\");\n"
        "\t\t}\n"
        "#endif"
    ) + text[end:]
# Use EasyRPG's own frame-skip accumulator on the Old 3DS. Keep the
# 60 Hz logic/audio updates, but only rasterize and transfer half the frames.
draw_marker = "void Player::Draw() {"
draw_start = text.find(draw_marker)
if draw_start < 0:
    raise SystemExit("Could not locate Player::Draw()")
draw_end = text.find("\n}\n", draw_start)
if draw_end < 0:
    raise SystemExit("Could not locate end of Player::Draw()")
draw_end += 3
old_draw = text[draw_start:draw_end]
new_draw = """void Player::Draw() {
\tGraphics::Update();

\tframe_draw_accumulator += frame_draw_percentage;
\tif (frame_draw_accumulator >= 100) {
\t\tframe_draw_accumulator -= 100;
\t\tGraphics::Draw(*DisplayUi->GetDisplaySurface());
\t\tDisplayUi->UpdateDisplay();
\t}
}"""
if old_draw != new_draw:
    if "DisplayUi->UpdateDisplay();" not in old_draw or "frame_draw_accumulator" not in old_draw:
        raise SystemExit("Player::Draw() differs from expected EasyRPG frame-skip implementation")
    text = text[:draw_start] + new_draw + text[draw_end:]

player.write_text(text, encoding="utf-8")

text = libretro_ui.read_text(encoding="utf-8")
if "OffAuroraInitBattleMode" not in text:
    marker = "static void init_easy_rpg() {"
    if text.count(marker) != 1:
        raise SystemExit("Could not locate libretro init_easy_rpg()")
    text = text.replace(marker,
        "extern void OffAuroraInitBattleMode();\n\n" + marker, 1)
    needle = "\tPlayer::Init(args);"
    start = text.find(marker)
    pos = text.find(needle, start)
    if pos < 0:
        raise SystemExit("Could not locate Player::Init(args) in libretro bootstrap")
    end = pos + len(needle)
    text = text[:end] + (
        "\n#ifdef OFF_AURORA_DEDAN_TEST\n"
        "\tOffAuroraInitBattleMode();\n"
        "#endif"
    ) + text[end:]
libretro_ui.write_text(text, encoding="utf-8")
print("Patched EasyRPG Player to start directly in the OFF Dedan battle test.")
