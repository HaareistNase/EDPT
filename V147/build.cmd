@echo off
cd /d "%~dp0"
set TEMP=%CD%
set TMP=%CD%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
dxc -T cs_6_5 -E main scene.hlsl -Fo scene.bin || exit /b 1
cl /nologo /EHsc /O2 /std:c++17 scene.cpp d3d12.lib dxgi.lib || exit /b 1
dxc -D SCALE=2 -T cs_6_5 -E main scene.hlsl -Fo scene2.bin || exit /b 1
cl /DEDPT_SCALE=2 /Fe:scene2.exe /nologo /EHsc /O2 /std:c++17 scene.cpp d3d12.lib dxgi.lib || exit /b 1
dxc -D SCALE=5 -T cs_6_5 -E main scene.hlsl -Fo scene5.bin || exit /b 1
cl /DEDPT_SCALE=5 /Fe:scene5.exe /nologo /EHsc /O2 /std:c++17 scene.cpp d3d12.lib dxgi.lib
