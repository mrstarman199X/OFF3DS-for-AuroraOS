OFF — AURORA OS BUILD

The repository is arranged so the original French OFF game-data files live
directly in the repository root. The GitHub Actions workflow copies them into
the correct AuroraOS app data folder automatically; there is no external
download URL or GitHub secret required.

REQUIRED GAME FILES
- RPG_RT.ldb
- RPG_RT.lmt
- Map0001.lmu and the remaining Map*.lmu files
- Original asset folders: Backdrop, Battle, BattleCharSet, BattleWeapon,
  CharSet, ChipSet, FaceSet, GameOver, Monster, Panorama, Picture, Sound,
  System, System2 and Title

BUILD
A push to main or a manual run from Actions builds OFF.bin remotely with the
official AuroraOS C SDK and packages the app together with all root-level
game data. No devkitPro, Python, compiler or source-code editing is required
on the user's Windows PC.

The resulting artifact is named OFF-AuroraOS-SD-Package. Its contents are
arranged for the SD card:
  SD:/Aurora/Apps/C/OFF.bin
  SD:/Aurora/Apps/C/OFF/OFF.fr/...

BANNER
The current OFF.icon is a temporary app icon. The requested custom banner will
be added after the user supplies it.

IMPORTANT STATUS
The current C program is still a bootstrap/data checker, not a playable OFF
port. Packaging the original game files correctly is a separate step from
implementing the RPG Maker 2003 runtime. The engine, renderer, event
interpreter, menus, save/load, audio and battle system still need to be
implemented and tested on the Old Nintendo 3DS.
