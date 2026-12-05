#!/usr/bin/env python3
"""Apply the OFF-specific test profile hook to the pinned EasyRPG Player source."""
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else "vendor/easyrpg-player")
player = root / "src" / "player.cpp"
if not player.is_file():
    raise SystemExit(f"EasyRPG source not found: {player}")
text = player.read_text(encoding="utf-8")

declaration = "#ifdef OFF_AURORA_DEDAN_TEST\nextern bool OffAuroraApplyDedanProfile();\n#endif\n\n"
if "OffAuroraApplyDedanProfile" not in text:
    marker = "namespace Player {"
    if text.count(marker) != 1:
        raise SystemExit("Could not locate Player namespace in player.cpp")
    text = text.replace(marker, declaration + marker, 1)

needle = "\tif (Game_Battle::battle_test.enabled) {\n\t\tMain_Data::game_party->SetupBattleTest();\n\t}"
replacement = (
    "\tif (Game_Battle::battle_test.enabled) {\n"
    "\t\tMain_Data::game_party->SetupBattleTest();\n"
    "#ifdef OFF_AURORA_DEDAN_TEST\n"
    "\t\tif (!OffAuroraApplyDedanProfile()) {\n"
    "\t\t\tOutput::Error(\"OFF AuroraOS: Dedan test profile data not found in RPG_RT.ldb\");\n"
    "\t\t}\n"
    "#endif\n"
    "\t}"
)
if needle in text:
    text = text.replace(needle, replacement, 1)
elif replacement not in text:
    raise SystemExit("Could not locate the battle-test party setup hook")
player.write_text(text, encoding="utf-8")
print("Applied OFF Dedan profile hook to EasyRPG Player.")
