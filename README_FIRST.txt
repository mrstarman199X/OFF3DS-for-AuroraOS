OFF — AURORAOS DIY BUILD

This package contains the AuroraOS OFF application (OFF.bin) only.
The OFF game files are NOT embedded in the .bin and are NOT included in
the DIY ZIP. You supply your own legally obtained OFF game files.

INSTALLATION
  SD:/Aurora/Apps/C/OFF.bin
  SD:/Aurora/Apps/C/OFF/RPG_RT.ldb
  SD:/Aurora/Apps/C/OFF/RPG_RT.lmt
  SD:/Aurora/Apps/C/OFF/Map*.lmu
  SD:/Aurora/Apps/C/OFF/charset and the other original asset folders

Create the OFF folder and put all game files and asset folders directly
inside it. Do not add an extra language or project-folder level.

BUILD
Push to the dedan-fight-test branch or manually run
"Build OFF for AuroraOS (DIY)" from Actions. The workflow publishes
OFF-AuroraOS-DIY.zip.

FUTURE FULL-GAME BUILD
A separate full-game build is planned for later. It will embed the game data
inside the .bin using lossless compression, without replacing this DIY build.
