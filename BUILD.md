# EDPT .001 bauen

Für die Installation genügt das ZIP des Releases. Diese Anleitung richtet sich an Entwickler.

Der Quellstand enthält die Renderer- und Integrationsdateien für Path13. Er setzt einen bereits kompilierten EDPE-Baum voraus. Die EDPE-Bibliotheken und Objektdateien, das NVIDIA SDK, RenderDoc und private Testaufnahmen sind nicht Teil des Git-Repositories.

## Voraussetzungen

1. Visual Studio 2022 mit C++ x64 und Windows SDK. In der **x64 Native Tools Command Prompt** müssen cl, link, fxc und dxc verfügbar sein.
2. [EDPE](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d) mit den externen Abhängigkeiten einschließlich ImGui und ffx-dx11. Baue den Release-Stand mit dem CMake-Generator **NMake Makefiles** im Unterordner build. Benötigt werden EDPE_CORE.lib, EDPE_IMGUI.lib und die in build.cmd benannten Objekte unter build/CMakeFiles/EDPE_DXGI.dir/src. Verwende dasselbe MSVC-Toolset für beide Builds.
3. [DLSS SDK](https://github.com/NVIDIA/DLSS) mit include und lib/Windows_x86_64/x64/nvsdk_ngx_d.lib. Die geprüfte RR-Laufzeit hat Version 310.9.16.0.
4. RenderDoc mit renderdoc_app.h unter C:\Program Files\RenderDoc oder einem passenden INCLUDE-Pfad.

## Kompilieren

Passe die beiden Beispielpfade an und führe im Wurzelverzeichnis aus.

    set "EDPE_ROOT=C:\dev\EDPE"
    set "DLSS_ROOT=C:\dev\DLSS"
    build.cmd

Das Skript übersetzt die Shader, erstellt die Proxy-Objekte und schreibt CobraLive\dxgi.dll. Kopiere für einen lokalen Test die DLL und die Release-Version von nvngx_dlssd.dll aus dem SDK wie in INSTALLATION.md beschrieben. Das Skript verändert die Spielinstallation nicht.

Der Build wurde mit den lokal vorhandenen Abhängigkeiten geprüft. Ein vollständig neuer EDPE-Build auf einem zweiten Rechner ist noch nicht verifiziert. Die Release-Binary stammt aus dem getesteten Path13-Build.
