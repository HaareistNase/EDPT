@echo off
cd /d "%~dp0"
set TEMP=%CD%
set TMP=%CD%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /c /Fo:context97.obj -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I..\V110build\external\ffx-dx11\include -I..\V110build\external\imgui -I..\V110build\external\imgui\backends /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL src\context_census.cpp || exit /b 1
link /nologo @objects97.rsp /out:EDPT166C.testbin /implib:edpt_proxy166c.lib /dll /machine:x64 /INCREMENTAL:NO /DEF:src\dxgi_proxy.def /LTCG /OPT:REF /OPT:ICF /libpath:E:\KI\EDPT\EDPE\build EDPE_CORE.lib EDPE_IMGUI.lib dxguid.lib shell32.lib d3dcompiler.lib dbghelp.lib winhttp.lib ..\V110build\external\ffx-dx11\lib\ffx_fsr3upscaler_x64.lib ..\V110build\external\ffx-dx11\lib\ffx_backend_dx11_x64.lib kernel32.lib user32.lib gdi32.lib winspool.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib
