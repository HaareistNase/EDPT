# Path72 bauen

Die folgenden Befehle gelten für die x64 Native Tools Command Prompt von Visual Studio 2022 mit C++ und Windows SDK. cl, link, cmake, nmake, git, fxc und dxc müssen verfügbar sein. RenderDoc mit renderdoc_app.h unter C:\Program Files\RenderDoc installieren oder INCLUDE ergänzen.

## Abhängigkeiten

Im EDPT-Quellordner starten. EDPE_ROOT auf einen neuen externen Ordner setzen. Die EDPE-Abhängigkeiten einschließlich ImGui und ffx-dx11 gemäß [EDPE](https://github.com/filispeen/EDPE) bereitstellen. Der Patch passt die Erfassung des Eingabelayouts und die bedingte NVIDIA-Integration an.

    set "EDPE_ROOT=C:\dev\EDPE"
    git clone https://github.com/filispeen/EDPE.git "%EDPE_ROOT%"
    git -C "%EDPE_ROOT%" checkout e8702e40c3f505cb09f6f29fa1f650aa2172634d
    git -C "%EDPE_ROOT%" submodule update --init --recursive
    git -C "%EDPE_ROOT%" apply "%CD%\edpe-build.patch"
    cmake -S "%EDPE_ROOT%" -B "%EDPE_ROOT%\build" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
    cmake --build "%EDPE_ROOT%\build"
    call build.cmd

EDPT verwendet EDPE_CORE.lib, EDPE_IMGUI.lib und ausgewählte Objekte unter build\CMakeFiles\EDPE_DXGI.dir\src. Dasselbe MSVC-Toolset verwenden. build.cmd erzeugt die Shader unter CobraLab\feed_generated und die DLL unter CobraLive\dxgi.dll. Es erfolgt keine Installation.

## Lokale Tests ab EDPT-Quellordner

    cl /nologo /EHsc /std:c++20 check_modes.cpp && check_modes.exe
    cl /nologo /EHsc /std:c++20 CobraLive\check_maps.cpp && check_maps.exe
    cd CobraLab
    cl /nologo /EHsc /O2 /MD /std:c++20 check_gpu.cpp d3d11.lib d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib
    check_gpu.exe
    check_gpu.exe 1920 1080
    check_gpu.exe 2560 1440
    check_gpu.exe 3440 1440
    check_gpu.exe 1366 768

Der EDPT-Build wurde aus einem separaten Quellordner mit vorhandenem EDPE-Build geprüft. Ein frischer Download und Neubau aller externen Abhängigkeiten ist nicht verifiziert. Private Szenenaufnahmen, externe SDKs und Objektdateien sind nicht enthalten. Die synthetischen Tests benötigen keine Spieldaten.
