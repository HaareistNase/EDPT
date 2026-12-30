# EDPT v0.1 bauen

Für die Installation genügt das ZIP des Releases. Diese Anleitung richtet sich an Entwickler.

Der Quellstand enthält die Renderer- und Integrationsdateien für Path49. Er setzt einen bereits kompilierten EDPE-Baum voraus. Die EDPE-Bibliotheken und Objektdateien, das NVIDIA SDK, RenderDoc und private Testaufnahmen sind nicht Teil des Git-Repositories.

## Voraussetzungen

1. Visual Studio 2022 mit C++ x64 und Windows SDK. In der **x64 Native Tools Command Prompt** müssen cl, link, fxc und dxc verfügbar sein.
2. [EDPE](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d) mit den externen Abhängigkeiten einschließlich ImGui und ffx-dx11. Baue den Release-Stand mit dem CMake-Generator **NMake Makefiles** im Unterordner build. Benötigt werden EDPE_CORE.lib, EDPE_IMGUI.lib und die in build.cmd benannten Objekte unter build/CMakeFiles/EDPE_DXGI.dir/src. Verwende dasselbe MSVC-Toolset für beide Builds.
3. [DLSS SDK](https://github.com/NVIDIA/DLSS) mit include und lib/Windows_x86_64/x64/nvsdk_ngx_d.lib. Die geprüfte DLSS-SR-Laufzeit hat Version 310.9.16.0.
4. RenderDoc mit renderdoc_app.h unter C:\Program Files\RenderDoc oder einem passenden INCLUDE-Pfad.

## Kompilieren

Passe die beiden Beispielpfade an und führe im Wurzelverzeichnis aus.

    set "EDPE_ROOT=C:\dev\EDPE"
    set "DLSS_ROOT=C:\dev\DLSS"
    build.cmd

Das Skript übersetzt die Shader, erstellt die Proxy-Objekte und schreibt CobraLive\dxgi.dll. Kopiere für einen lokalen Test die DLL und die Release-Version von nvngx_dlss.dll aus dem SDK wie in INSTALLATION.md beschrieben. Das Skript verändert die Spielinstallation nicht.

Der Build wurde mit den lokal vorhandenen Abhängigkeiten geprüft. Ein vollständig neuer EDPE-Build auf einem zweiten Rechner ist noch nicht verifiziert.

## GPU-Tests

In derselben x64-Konsole nach dem Build ausführen. Die Runtime für den Test gehört neben check_quality.exe.

    cd CobraLab
    set "INCLUDE=%DLSS_ROOT%\include;%INCLUDE%"
    set "LIB=%DLSS_ROOT%\lib\Windows_x86_64\x64;%LIB%"
    for %f in (check_gpu check_quality) do cl /nologo /EHsc /O2 /MD /std:c++20 %f.cpp d3d11.lib d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib
    copy "%DLSS_ROOT%\lib\Windows_x86_64\rel\nvngx_dlss.dll" .
    check_gpu.exe 3840 2160 1920 1080 2560 1440 3440 1440 1366 768 3840 2160
    check_quality.exe 3840 2160 1920 1080

check_gpu prüft pro Größe 68 Übergaben eines definierten Testmusters und die Wiederherstellung des Renderziels. check_quality prüft die Initialisierung und drei NGX-Auswertungen je Größe mit kontrollierten Eingaben. Keiner der Tests bewertet die Bildqualität, die Bewegung im Spiel oder die tatsächliche Swapchain-Umschaltung.

Der Quality-Pfad berechnet Strahlen mit zeitlich versetzten Abtastpunkten, übergibt HDR-Farbe, umgekehrte Tiefe und aus den vorherigen Dreieckspositionen berechnete Bewegungsvektoren an NGX und schreibt das Resultat vor dem HUD ins gemeinsame HDR-Ziel. Bei mehrdeutiger Zuordnung bleibt der Vektor null. Der native Pfad bleibt separat verfügbar.
