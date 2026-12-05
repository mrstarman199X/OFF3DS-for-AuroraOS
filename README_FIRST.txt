OFF — AURORA OS FULL-GAME BUILD

The original OFF game data is stored in this repository. The GitHub Actions
workflow cross-compiles EasyRPG Player for AuroraOS and packages the game data
together with the application.

REQUIRED GAME FILES
- RPG_RT.ldb and RPG_RT.lmt
- Map*.lmu files
- Original asset folders: Backdrop, Battle, BattleCharSet, BattleWeapon,
  CharSet, ChipSet, FaceSet, GameOver, Monster, Panorama, Picture, Sound,
  System, System2 and Title

BUILD
Push to the dedan-fight-test branch or manually run "Build OFF for AuroraOS"
from Actions. The workflow publishes OFF-AuroraOS-Full-Game.

SD CARD LAYOUT
  SD:/Aurora/Apps/C/OFF.bin
  SD:/Aurora/Apps/C/OFF/RPG_RT.ldb
  SD:/Aurora/Apps/C/OFF/RPG_RT.lmt
  SD:/Aurora/Apps/C/OFF/Map*.lmu
  SD:/Aurora/Apps/C/OFF/charset and the other original asset folders

All OFF files and asset folders go directly inside the OFF directory. There
is no extra language-folder level.

GAME STARTUP
The application starts the normal OFF game through EasyRPG Player. The
Dedan battle-test boot, forced party setup, and test inventory have been
removed. The original title/intro and regular game flow are retained.
