@echo off
rem Makes the DLL of this mod out of all .c files in this folder. Uses the compiler of the launcher, nothing has to be installed.
setlocal enabledelayedexpansion
cd /d "%~dp0"
for %%I in ("%~dp0..") do set NAME=%%~nxI
set ZIG=%~dp0..\..\..\engine\zig\zig.exe
if not exist "%ZIG%" set ZIG=zig.exe
set ZIG_GLOBAL_CACHE_DIR=%TEMP%\usm-mod-build
set ZIG_LOCAL_CACHE_DIR=%TEMP%\usm-mod-build
set FILES=
for %%F in (*.c) do set FILES=!FILES! "%%F"
"%ZIG%" cc -target x86-windows-gnu -shared -s -O2 -Wall -I. -o "..\%NAME%.dll" !FILES!
if errorlevel 1 (echo. & echo It did not work. The first line with "error" says where. & pause & exit /b 1)
del "..\%NAME%.lib" "..\%NAME%.pdb" 2>nul
echo Done: %NAME%.dll. Now switch the mod on in the launcher, page "Mods".
if "%1"=="" pause
