@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /DNOMINMAX /nologo /std:c++20 /EHsc native_test.cpp d3d11.lib user32.lib && native_test.exe


