@echo off
setlocal
cd /d "%~dp0"
if not defined EDPE_ROOT exit /b 2
if not exist "%EDPE_ROOT%\build\EDPE_CORE.lib" exit /b 3
cd CobraLab || exit /b 1
if not exist feed_generated mkdir feed_generated
fxc /nologo /T ps_5_0 /E horizon /Fh feed_generated\cockpitAO.h /Vn cockpitShader cockpit_ao.hlsl || exit /b 1
fxc /nologo /D WIDE_AO=1 /T ps_5_0 /E horizon /Fh feed_generated\wideAO.h /Vn wideShader cockpit_ao.hlsl || exit /b 1
fxc /nologo /T vs_5_0 /E fullscreen /Fh feed_generated\aaVS.h /Vn edgeVS aa.hlsl || exit /b 1
fxc /nologo /T ps_5_0 /E smoothEdges /Fh feed_generated\aaPS.h /Vn edgePS aa.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E extractPlanet /Fh feed_generated\planet.h /Vn planetShader planet.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E groundLight /Fh feed_generated\ground.h /Vn groundShader terrain.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E retain /Fh feed_generated\retain.h /Vn retainShader terrain.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E terrain /Fh feed_generated\terrain.h /Vn terrainShader terrain.hlsl || exit /b 1
dxc -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\station.h -Vn stationShader || exit /b 1
dxc -DFOOT_SHADOWS -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\foot.h -Vn footShader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=1 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace1.h -Vn trace1Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=2 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace2.h -Vn trace2Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=3 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace3.h -Vn trace3Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=4 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace4.h -Vn trace4Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=5 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace5.h -Vn trace5Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=6 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace6.h -Vn trace6Shader || exit /b 1
dxc -DFOOT_SHADOWS -DLIGHT_TEST=7 -DLIT -DENV_SPECULAR -DFAST_OVERLAY -DFAST_SHADOW -T cs_6_5 -E main gpu_draw.hlsl -Fh feed_generated\trace7.h -Vn trace7Shader || exit /b 1
fxc /nologo /D CHECK_XYZ=1 /T cs_5_0 /E convert /Fh feed_generated\same.h /Vn sameShader gpu_feed.hlsl || exit /b 1
for %%i in (convert bake) do fxc /nologo /T cs_5_0 /E %%i /Fh feed_generated\%%i.h /Vn %%iShader gpu_feed.hlsl || exit /b 1
fxc /nologo /D GROUPED=1 /T cs_5_0 /E bake /Fh feed_generated\grouped.h /Vn groupedShader gpu_feed.hlsl || exit /b 1
fxc /nologo /D DELTA_ATLAS=1 /T cs_5_0 /E bake /Fh feed_generated\delta.h /Vn deltaShader gpu_feed.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E cluster /Fh feed_generated\cluster.h /Vn clusterShader gpu_grid.hlsl || exit /b 1
fxc /nologo /T cs_5_0 /E unpack /Fh feed_generated\unpack.h /Vn unpackShader gpu_unpack.hlsl || exit /b 1
cd ..\CobraLive || exit /b 1
>feed_objects.rsp echo release_entry.obj
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\d3d11_proxy.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\dxgi_proxy.cpp.obj"
>>feed_objects.rsp echo feed_observer.obj
>>feed_objects.rsp echo feed_context.obj
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\ui_layer.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\input_hook.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\celestial_motion.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\station_motion.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\jitter_debug_pass.cpp.obj"
>>feed_objects.rsp echo "%EDPE_ROOT%\build\CMakeFiles\EDPE_DXGI.dir\src\motion_class_debug_pass.cpp.obj"
cl /nologo /c /DCOBRA_FEED_OFFLINE /DCOBRA_FEED_EMBED /Fo:release_entry.obj /I"%EDPE_ROOT%\src" -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I"%EDPE_ROOT%\external\ffx-dx11\include" -I"%EDPE_ROOT%\external\imgui" -I"%EDPE_ROOT%\external\imgui\backends" /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL release_entry.cpp || exit /b 1
cl /nologo /c /DCOBRA_FEED_OFFLINE /DCOBRA_FEED_EMBED /Fo:feed_context.obj -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I"%EDPE_ROOT%\external\ffx-dx11\include" -I"%EDPE_ROOT%\external\imgui" -I"%EDPE_ROOT%\external\imgui\backends" /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL src\context_census.cpp || exit /b 1
cl /nologo /c /DCOBRA_FEED_OFFLINE /DCOBRA_FEED_EMBED /I. /Fo:feed_observer.obj -DEDPE_DXGI_EXPORTS -DEDPE_ENABLE_FSR=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -Isrc -I"%EDPE_ROOT%\external\ffx-dx11\include" -I"%EDPE_ROOT%\external\imgui" -I"%EDPE_ROOT%\external\imgui\backends" /DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++20 -MD /Oi /Ot /Gw /GL src\dxgi_observer.cpp || exit /b 1
cl /nologo /c /O2 /MD /std:c++20 /EHsc /DNOMINMAX /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR /DCOBRA_FEED_EMBED /DCOBRA_FEED_OFFLINE silent.cpp scene_output.cpp gpu_present.cpp src\camera_history.cpp || exit /b 1
link /nologo silent.obj @feed_objects.rsp scene_output.obj gpu_present.obj dcomp.lib d3d12.lib dxgi.lib /out:dxgi.dll /map:dxgi.map camera_history.obj /implib:edpt_proxy.lib /dll /machine:x64 /INCREMENTAL:NO /DEF:src\dxgi_proxy.def /LTCG /OPT:REF /OPT:ICF /libpath:"%EDPE_ROOT%\build" EDPE_CORE.lib EDPE_IMGUI.lib dxguid.lib shell32.lib d3dcompiler.lib dbghelp.lib winhttp.lib "%EDPE_ROOT%\external\ffx-dx11\lib\ffx_fsr3upscaler_x64.lib" "%EDPE_ROOT%\external\ffx-dx11\lib\ffx_backend_dx11_x64.lib" kernel32.lib user32.lib gdi32.lib winspool.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib
if errorlevel 1 exit /b 1
