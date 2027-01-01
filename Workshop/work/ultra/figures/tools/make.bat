@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d %~dp0..\build
cl /nologo /O2 /EHsc /std:c++17 ..\tools\figshot.cpp /link d3d11.lib d3dcompiler.lib windowscodecs.lib ole32.lib gdiplus.lib gdi32.lib user32.lib mfplat.lib mfreadwrite.lib mfuuid.lib > build.log 2>&1
type build.log
