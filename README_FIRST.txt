OFF — AURORA OS REMOTE BUILD PACKAGE

This package moves compilation off your PC. GitHub Actions runs the official
AuroraOS C SDK inside devkitPro's own devkitARM Docker image. Nothing from
devkitPro is installed on your Windows PC.

IMPORTANT: The included C program is still only the existing bootstrap/data
check. This workflow proves the remote Aurora build route and produces an
AuroraOS .bin; it does NOT make OFF playable yet. The RPG Maker 2003 engine
(portable database/map parsing, renderer, event interpreter, menus, save/load,
audio and battle system) still has to be implemented before this is a game.

ONE-TIME SETUP
1. Sign in to GitHub (create a free account if you do not have one).
2. Open https://github.com/new and create a repository named
   OFF-Aurora-CloudBuild. Private is fine.
3. Open the new repository, choose Add file > Upload files.
4. Extract this ZIP on your PC. Upload the contents of the extracted folder,
   preserving the .github/workflows/build-aurora.yml path and the src folder.
   Commit the upload to the main branch.
5. Open the repository's Actions tab. Select "Build OFF for AuroraOS" and
   press "Run workflow". (A push to main also starts a build automatically.)
6. When the run finishes green, open it, find Artifacts, and download
   OFF-AuroraOS-build. That ZIP contains OFF.bin.

INSTALL LOCATION ON THE 3DS
Copy OFF.bin to:
  SD:/Aurora/Apps/C/OFF.bin

The game's data folder must be copied separately to:
  SD:/Aurora/Apps/C/OFF/OFF.fr/

The expected data includes RPG_RT.ldb, RPG_RT.lmt, Map0001.lmu through
Map0353.lmu, and the original asset folders from the French OFF game.

NO LOCAL BUILD TOOLS
You do not need devkitPro, devkitARM, Python, Git, Docker, or a compiler on
your PC. GitHub performs the build remotely. You only need a browser and a
GitHub account to upload this package and retrieve the build artifact.

AuroraOS is the required target. This does not use EasyRPG.
