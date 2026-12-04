@ECHO OFF
ECHO Decompression des musiques...
CD "D:\New folder (3)\OFF.fr\Music"
FOR %%i IN (*.ogg) DO CALL ..\OggDec "%%i" -Q
ECHO Decompression des sons...
CD "D:\New folder (3)\OFF.fr\Sound"
FOR %%i IN (*.ogg) DO CALL ..\OggDec "%%i" -Q
ECHO Suppression des fichiers temporaires...
DEL "D:\New folder (3)\OFF.fr\Music\*.ogg"
DEL "D:\New folder (3)\OFF.fr\Sound\*.ogg"
ECHO ON
