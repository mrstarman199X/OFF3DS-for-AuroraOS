@echo off
setlocal
if "%~1"=="" (
  echo Drag your OFF game folder onto this file.
  echo Example: the folder containing RPG_RT.ldb and RPG_RT.lmt
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Prepare-OFF-Cache.ps1" -GameDir "%~1"
if errorlevel 1 (
  echo.
  echo Cache conversion failed. Your original files are unchanged.
)
pause
