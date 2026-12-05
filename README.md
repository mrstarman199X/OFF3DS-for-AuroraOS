# OFF3DS for AuroraOS

It's OFF but on AuroraOS for 3DS. Primarily targets O3DS

## Build

The GitHub Actions workflow compiles the runner only. You must provide files yourself though in releases there will be an option for an easier download.

Push to `main` or run **Build OFF runner for AuroraOS** from the Actions tab. The workflow builds remotely using the devkitARM container and AuroraOS SDK, then publishes the `OFF-AuroraOS-Runner` artifact. Extract the artifact's `SD/` contents to the root of the 3DS SD card.

## Supplying game data

Game data is supplied separately by the user and is not included in the runner build. Place the game data under the runner's OFF app data directory on the SD card. The runtime data-discovery code searches immediate child folders for `RPG_RT.ldb` and `RPG_RT.lmt`, so the translation folder can have any name (for example `English`, `Français`, or `OFF.en`).
