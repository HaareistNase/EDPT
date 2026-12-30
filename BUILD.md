# EDPT v0.2 bauen

Für die Installation genügt das ZIP des Releases. Diese Anleitung richtet sich an Entwickler.

Der Quellstand enthält die Renderer- und Integrationsdateien für Path52. Er setzt einen bereits kompilierten EDPE-Baum voraus. Die EDPE-Bibliotheken und Objektdateien, das NVIDIA SDK, RenderDoc und private Testaufnahmen sind nicht Teil des Git-Repositories.

## Voraussetzungen

1. Visual Studio 2022 mit C++ x64 und Windows SDK. In der **x64 Native Tools Command Prompt** müssen cl, link, fxc und dxc verfügbar sein.
2. [EDPE](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d) mit den externen Abhängigkeiten einschließlich ImGui und ffx-dx11. Baue den Release-Stand mit dem CMake-Generator **NMake Makefiles** im Unterordner build. Benötigt werden EDPE_CORE.lib, EDPE_IMGUI.lib und die in build.cmd benannten Objekte unter build/CMakeFiles/EDPE_DXGI.dir/src. Verwende dasselbe MSVC-Toolset für beide Builds.
3.RenderDoc mit renderdoc_app.h unter C:\Program Files\RenderDoc oder einem passenden INCLUDE-Pfad.

## Kompilieren

In der x64-Konsole im Projektverzeichnis ausführen und EDPE_ROOT anpassen.

    set "EDPE_ROOT=C:\dev\EDPE"
    call build.cmd

Das Ergebnis ist CobraLive\dxgi.dll. Der Build installiert nichts und benötigt kein separates DLSS SDK. Die EDPE-Bibliotheken bleiben Voraussetzung.

## GPU-Test

    cd CobraLab
    cl /nologo /EHsc /O2 /MD /std:c++20 check_gpu.cpp d3d11.lib d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib
    check_gpu.exe 3840 2160 1920 1080 2560 1440 3440 1440 1366 768

Pro Größe prüft der Test vier Wechsel des Materialzustands ohne Spielgeometrie und 68 HDR-Übergaben mit zwei Befehlssätzen. Er prüft keine Flugsequenz und keinen FPS-Gewinn. Die Testausgabe kommt aus dem separaten Prüfprogramm. Der Renderer behält die Synchronisation über GPU-Fences bei und verzichtet auf Zeitabfragen und Diagnose-Readbacks.
