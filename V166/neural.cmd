@echo off
cd /d "%~dp0"
set TEMP=%CD%
set TMP=%CD%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
dxc -T cs_6_5 -E main lighting199.hlsl -Fo lighting199.bin || exit /b 1
dxc -T cs_6_5 -E main count167.hlsl -Fo count167.bin || exit /b 1
dxc -D EDPT_SCALE=5 -T cs_6_5 -E main neural.hlsl -Fo neural.bin || exit /b 1
dxc -D SINGLE172=1 -D EDPT_SCALE=5 -T cs_6_5 -E main neural.hlsl -Fo single172.bin || exit /b 1
dxc -D SHARED182=1 -D SINGLE172=1 -D EDPT_SCALE=5 -T cs_6_5 -E main neural.hlsl -Fo shared182.bin || exit /b 1
for %%I in (1 2 3 4 5 6) do dxc -D OMIT202=%%I -D SINGLE172=1 -D EDPT_SCALE=5 -T cs_6_5 -E main neural.hlsl -Fo omit202_%%I.bin || exit /b 1
cl /nologo /EHsc /O2 /MD /std:c++17 /DEDPT_SCALE=5 /I..\NVIDIA_DLSS\include neural.cpp ..\NVIDIA_DLSS\lib\Windows_x86_64\x64\nvsdk_ngx_d.lib d3d12.lib "%WindowsSdkDir%Lib\%WindowsSDKVersion%um\x64\dxgi.lib" advapi32.lib user32.lib
