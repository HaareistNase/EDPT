@echo off
cd /d "%~dp0verify"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /EHsc /O2 /Febenchfixed.exe /std:c++20 bench204.cpp
