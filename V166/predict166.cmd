@echo off
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /EHsc /O2 /fp:precise /MT /std:c++17 /LD predict166.cpp /Fe:predict166.dll
