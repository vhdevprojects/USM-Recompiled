@echo off
rem Called by build.js: builds usm-launcher.exe (64 bit) with the C++ compiler of Visual Studio. VCVARS, OUT, SDL and VULKAN are folders and files named by build.js.
setlocal
cd /d "%~dp0"
call "%VCVARS%" >nul || exit /b 1
if "%OUT%"=="" (echo start it with: node build.js launcher & exit /b 1)
if not exist %OUT%\SDL3.lib (
  dumpbin /nologo /exports "%SDL%\x86_64-w64-mingw32\bin\SDL3.dll" > %OUT%\exports.txt
  node makedef.js %OUT%\exports.txt %OUT%\SDL3.def
  lib /nologo /machine:x64 /def:%OUT%\SDL3.def /out:%OUT%\SDL3.lib >nul || exit /b 1
)
rc /nologo /fo %OUT%\launcher.res src\launcher.rc || exit /b 1
cl /nologo /std:c++20 /utf-8 /O2 /MT /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /permissive- /MP2 /Fo:%OUT%\ /Fe:%OUT%\usm-launcher.exe /I "%VULKAN%\include" /I "%SDL%\x86_64-w64-mingw32\include" src\*.cpp %OUT%\launcher.res %OUT%\SDL3.lib gdi32.lib user32.lib advapi32.lib shell32.lib ole32.lib /link /subsystem:windows || exit /b 1
echo built
