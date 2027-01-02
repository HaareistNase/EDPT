# Credits und Lizenzhinweise

EDPT 0.63 NVIDIA-Test nutzt folgende Komponenten. Die Lizenztexte liegen im Ordner licenses.

- EDPE von filispeen, Apache License 2.0, siehe licenses/EDPE-Apache-2.0.txt. Basis der DXGI- und D3D11-Integration. EDPT ändert die Erfassung der Geometrie und die Ausgabe über DX12. https://github.com/filispeen/EDPE
- Dear ImGui, Copyright (c) 2014–2026 Omar Cornut, MIT, siehe licenses/Dear-ImGui-MIT.txt.
- AMD FidelityFX, Copyright (c) 2023 Advanced Micro Devices, Inc., MIT, siehe licenses/FidelityFX-MIT.txt.
- NVIDIA. This software contains source code provided by NVIDIA Corporation. Siehe licenses/NVIDIA-RTX-SDKs.txt für die enthaltenen Integrationsanteile. Enthalten sind die NVIDIA-Laufzeitbibliotheken nvngx_dlss.dll, nvngx_dlssd.dll und nvngx_dlssg.dll.

Elite Dangerous und Odyssey gehören ihren jeweiligen Rechteinhabern. EDPT ist ein unabhängiges Projekt.

## Weitere Quellen

- [EDPE-Basisstand](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d) und lokale Anpassungen in edpe-build.patch im Quellpaket
- [Dear ImGui](https://github.com/ocornut/imgui)
- [AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK)
- [NVIDIA RTX](https://developer.nvidia.com/rtx)
- [Microsoft DirectX Raytracing Specification](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html)
- [ED-UP](https://github.com/characterecho-sean/ed-unofficial-patch/blob/main/docs/fixes.md) als Hintergrund zur Diskussion der Stationsperformance

EDPT passt den EDPE-Einstiegspunkt an und ersetzt die Protokollschnittstellen durch inaktive Funktionen. Die genaue Quellversion und der Patch sind in BUILD.md im Repository dokumentiert.
