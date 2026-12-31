@echo off
setlocal
cd /d "%~dp0"
if not defined EDPE_ROOT exit /b 2
if not exist "%EDPE_ROOT%\build\EDPE_CORE.lib" exit /b 3
cd CobraLab || exit /b 1
if not exist feed_generated mkdir feed_generated
fxc /nologo /T cs_5_0 /E extractPlanet /Fh feed_generated\planet.h /Vn planetShader planet.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E groundLight /Fh feed_generated\ground.h /Vn groundShader terrain.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E terrain /Fh feed_generated\terrain.h /Vn terrainShader terrain.hlsl || exit /b 1
dxc -T cs_6_5 -E main check_hit67.hlsl -Fh feed_generated\hit67.h -Vn hit67 || exit /b 1
fxc /nologo /T cs_5_0 /E bake /Fh feed_generated\bake65.h /Vn bakeShader check65.hlsl || exit /b 1
dxc -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\station.h -Vn stationShader || exit /b 1
dxc -DEDPT_REFERENCE77 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\station77.h -Vn station77Shader || exit /b 1
fxc /nologo /D CHECK_XYZ=1 /T cs_5_0 /E convert /Fh feed_generated\same.h /Vn sameShader gpu_feed.hlsl || exit /b 1
for %%i in (convert bake) do fxc /nologo /T cs_5_0 /E %%i /Fh feed_generated\%%i.h /Vn %%iShader gpu_feed.hlsl || exit /b 1
fxc /nologo /D GROUPED=1 /T cs_5_0 /E bake /Fh feed_generated\grouped.h /Vn groupedShader gpu_feed.hlsl || exit /b 1
fxc /nologo /D DELTA_ATLAS=1 /T cs_5_0 /E bake /Fh feed_generated\delta.h /Vn deltaShader gpu_feed.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E cluster /Fh feed_generated\cluster.h /Vn clusterShader gpu_grid.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E unpack /Fh feed_generated\unpack.h /Vn unpackShader gpu_unpack.hlsl || exit /b 1
cd ..\CobraLive || exit /b 1
>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\dllmain.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\d3d11_proxy.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\dxgi_proxy.cpp.obj"
>>feed_objects.rsp echo feed_observer.obj
>>feed_objects.rsp echo feed_context.obj
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\ui.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\ui_theme.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\ui_blur_pass.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\perf_overlay.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\input_hook.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\celestial_motion.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\station_motion.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\ui_layer.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\jitter_logger.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\jitter_debug_pass.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\motion_class_debug_pass.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\jitter_view_recorder.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\loading_mesh.rc.res"
cl /nologo /c /I"C:\Program Files\RenderDoc" /DCOBRA_FEED_OFFLINE /DCOBRA_FEED_EMBED /Fo:feed_context.obj -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I"%EDPE_ROOT%\external\ffx-dx11\include" -I"%EDPE_ROOT%\external\imgui" -I"%EDPE_ROOT%\external\imgui\backends" /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL src\context_census.cpp || exit /b 1
cl /nologo /c /DCOBRA_FEED_OFFLINE /DCOBRA_FEED_EMBED /I. /Fo:feed_observer.obj -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I"%EDPE_ROOT%\external\ffx-dx11\include" -I"%EDPE_ROOT%\external\imgui" -I"%EDPE_ROOT%\external\imgui\backends" /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL src\dxgi_observer.cpp || exit /b 1
cl /nologo /c /O2 /MD /std:c++20 /EHsc /DNOMINMAX /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR /DCOBRA_FEED_EMBED /DCOBRA_FEED_OFFLINE silent.cpp scene_output.cpp gpu_present.cpp src\camera_history.cpp || exit /b 1
link /nologo silent.obj @feed_objects.rsp scene_output.obj gpu_present.obj dcomp.lib d3d12.lib dxgi.lib /out:dxgi.dll /map:dxgi.map camera_history.obj /implib:edpt_proxy.lib /dll /machine:x64 /INCREMENTAL:NO /DEF:src\dxgi_proxy.def /LTCG /OPT:REF /OPT:ICF /libpath:"%EDPE_ROOT%\build" EDPE_CORE.lib EDPE_IMGUI.lib dxguid.lib shell32.lib d3dcompiler.lib dbghelp.lib winhttp.lib "%EDPE_ROOT%\external\ffx-dx11\lib\ffx_fsr3upscaler_x64.lib" "%EDPE_ROOT%\external\ffx-dx11\lib\ffx_backend_dx11_x64.lib" kernel32.lib user32.lib gdi32.lib winspool.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib
if errorlevel 1 exit /b 1

