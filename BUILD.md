# EDPT v0.63 bauen

Die folgenden Befehle gelten für die x64 Native Tools Command Prompt von Visual Studio 2022 mit C++ und Windows SDK. cl, link, cmake, nmake, git, fxc und dxc müssen verfügbar sein. RenderDoc mit renderdoc_app.h unter C:\Program Files\RenderDoc installieren oder INCLUDE ergänzen.

## Abhängigkeiten

Das NVIDIA DLSS SDK neben das Repository legen. Für die untenstehenden separaten Testbefehle ebenfalls die SDK-Pfade setzen.

    git clone https://github.com/NVIDIA/DLSS.git ..\NVIDIA_DLSS
    git -C ..\NVIDIA_DLSS checkout 9981c6350dc58c0ce21f024fd65e31e851c31689
    set "INCLUDE=%CD%\..\NVIDIA_DLSS\include;%INCLUDE%"
    set "LIB=%CD%\..\NVIDIA_DLSS\lib\Windows_x86_64\x64;%LIB%"


Im EDPT-Quellordner starten. EDPE_ROOT auf einen neuen externen Ordner setzen. Die EDPE-Abhängigkeiten einschließlich ImGui und ffx-dx11 gemäß [EDPE](https://github.com/filispeen/EDPE) bereitstellen. Der Patch passt die Erfassung des Eingabelayouts und die bedingte NVIDIA-Integration an.

    set "EDPE_ROOT=C:\dev\EDPE"
    git clone https://github.com/filispeen/EDPE.git "%EDPE_ROOT%"
    git -C "%EDPE_ROOT%" checkout e8702e40c3f505cb09f6f29fa1f650aa2172634d
    git -C "%EDPE_ROOT%" submodule update --init --recursive
    git -C "%EDPE_ROOT%" apply "%CD%\edpe-build.patch"
    cmake -S "%EDPE_ROOT%" -B "%EDPE_ROOT%\build" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
    cmake --build "%EDPE_ROOT%\build"
    call build.cmd

Das Ergebnis liegt in `CobraLive\dxgi.dll`. Shader werden beim Build eingebettet. Für das Spiel reicht diese DLL. Die externe EDPE-Bibliothek bleibt im Build-Verzeichnis.

## Tests

Im selben Terminal nach erfolgreichem Build ausführen. Für den Grafiktest sind DX11 und DX12 mit DXR erforderlich. In einem leeren Testordner ohne frühere EDPT-Berichte lässt sich die Anzahl der Berichte direkt kontrollieren.

    cl /nologo /EHsc /std:c++20 CobraLive\check_maps.cpp
    check_maps.exe
    cl /nologo /EHsc /std:c++20 check_modes.cpp
    check_modes.exe
    cl /nologo /EHsc /O2 /MD /std:c++20 /DCOBRA_FEED_OFFLINE /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR check_fullscreen.cpp "%EDPE_ROOT%\build\EDPE_CORE.lib" shell32.lib advapi32.lib gdi32.lib ole32.lib CobraLive\gpu_present.obj CobraLive\silent.obj CobraLive\camera_history.obj dcomp.lib d3d11.lib d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib
    check_fullscreen.exe

Alle Tests müssen mit Exitcode 0 enden. Sie prüfen Kartenwechsel, Lichtmodi und eine simulierte Vollbild-Swapchain mit echten Grafikgeräten, AA-Vorgabe, ausgeblendete Statusbalken sowie das Verhalten bei abgelehnten Bildern und fehlgeschlagenem Start. Erwartet werden zwei manuelle EDPT-bug-Dateien, eine mit state=4 und eine mit failedDX12=1. Die Tests ersetzen keinen Flug im Spiel.

Für den Neustarttest verwende eine neue Testdatei. Beide Aufrufe müssen Exitcode 0 liefern. Der zweite Prozess prüft die gespeicherten Schalter sowie die unveränderten Startwerte für DX11 und Umgebungslicht.

    set "EDPT_TEST_INI=%CD%\test-%RANDOM%-%RANDOM%.ini"
    check_fullscreen.exe save
    check_fullscreen.exe load
    set "EDPT_TEST_INI="

Der HUD-Test speichert das ausgelesene Menü als `hud.rgba` (444 × 382 Pixel). Für den AO-Neustarttest nach `save` und `load` mit derselben Test-INI nacheinander `check_fullscreen.exe ao1`, `ao2`, `ao0` und `load` ausführen.
