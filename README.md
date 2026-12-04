# OFF3DS for AuroraOS

A native AuroraOS project targeting Nintendo 3DS.

## Supplying OFF game data

The original OFF game files are **not included** in this repository. Put each legally obtained game-data/translation set in its own folder under `game-data/`. Folder names are unrestricted; examples:

```
game-data/
  English/
    RPG_RT.ldb
    RPG_RT.lmt
    Map0001.lmu
    ...
  Français/
    RPG_RT.ldb
    RPG_RT.lmt
    Map0001.lmu
    ...
```

Keep each translation's original RPG Maker 2003 files and asset directories together inside its folder. The build checks for `RPG_RT.ldb`, `RPG_RT.lmt`, and `Map0001.lmu`, then copies every translation folder into:

`SD:/Aurora/Apps/C/OFF/<translation-folder-name>/`

The build places `OFF.bin` at:

`SD:/Aurora/Apps/C/OFF.bin`

## Building without installing tools on your PC

Push the project and your `game-data/` folders to the `main` branch, or start **Build OFF for AuroraOS** from the repository's Actions tab. GitHub Actions uses the devkitARM container and AuroraOS SDK remotely. Download the `OFF-AuroraOS-SD-Package` artifact from the completed workflow run and extract its `SD/` contents to the 3DS SD card.

## Current implementation status

The current `src/main.c` is a startup/data-discovery diagnostic. It can locate an OFF data folder with any name, but it is **not an OFF interpreter and does not run the game yet**. A successful build/package must not be mistaken for a playable OFF port.
