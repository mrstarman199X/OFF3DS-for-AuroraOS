# OFF for AuroraOS

A native AuroraOS application running the OFF game through the EasyRPG Player interpreter. The primary target is the Old Nintendo 3DS.

## Current build: DIY

The current artifact is **OFF-AuroraOS-DIY.zip**. It contains **OFF.bin only**; the OFF game data is not embedded and is not included.

Install the application and supply your own OFF game files:

    /Aurora/Apps/C/OFF.bin
    /Aurora/Apps/C/OFF/
      RPG_RT.ldb
      RPG_RT.lmt
      Map*.lmu
      charset/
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

Put all game files and asset folders directly inside `/Aurora/Apps/C/OFF/`. Do not add an extra language or project directory.

Push to `dedan-fight-test` or manually run **Build OFF for AuroraOS (DIY)** from Actions. The workflow builds the runner and publishes `OFF-AuroraOS-DIY.zip`.

## Future full-game build

A separate full-game build is planned. It will embed the game data inside the `.bin` using lossless compression. The DIY build will remain available as a separate option.

## Runtime

The application is intended to start the normal OFF title/intro flow. It does not force the Dedan battle test, inject a test party, or use a test profile.
