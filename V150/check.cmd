@echo off
cd /d "%~dp0verify"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /EHsc /std:c++20 test.cpp d3d11.lib user32.lib && test.exe
cl /nologo /EHsc /std:c++20 client.cpp
