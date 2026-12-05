# OFF for AuroraOS

A native AuroraOS application running the original OFF game through the EasyRPG Player interpreter. The primary target is the Old Nintendo 3DS.

## Build

Push to `dedan-fight-test` or manually run **Build OFF for AuroraOS** from the Actions tab. The workflow cross-compiles EasyRPG Player and packages the full OFF game data from this repository. It publishes `OFF-AuroraOS-Full-Game`; extract the `SD/` contents to the root of the SD card.

## SD layout

```
/Aurora/Apps/C/OFF.bin
/Aurora/Apps/C/OFF/
  RPG_RT.ldb
  RPG_RT.lmt
  Map*.lmu
  Backdrop/
  Battle/
  BattleCharSet/
  BattleWeapon/
  CharSet/
  ChipSet/
  FaceSet/
  GameOver/
  Monster/
  Panorama/
  Picture/
  Sound/
  System/
  System2/
  Title/
```

All game files and asset directories are placed directly inside `/Aurora/Apps/C/OFF/`. Do not add an extra language or project directory.

## Runtime

The application starts the normal OFF game through EasyRPG Player. It does not force a battle, alter the party, inject test inventory, or bypass the title/intro flow. Original RPG Maker database, maps, event commands, graphics, and audio are preserved for the interpreter.
