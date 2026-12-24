# Quellen und Lizenzhinweise

Die folgenden Angaben beziehen sich auf die lokal verwendeten Projektstände. Die Originaltexte liegen unverändert unter `licenses/`.

| Projekt | Rolle in EDPT | Lizenztext |
| --- | --- | --- |
| [filispeen/EDPE](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d) | Direkte Basis für D3D11-Integration, Draw-Erfassung und Proxy. EDPT erweitert insbesondere `context_census.cpp` und `d3d11_proxy.cpp`. Der Streamline-Patch schützt einen optionalen Codepfad. | [Apache License 2.0](licenses/EDPE-Apache-2.0.txt) |
| [characterecho-sean/ED-UP](https://github.com/characterecho-sean/ed-unofficial-patch/tree/ce8188049189467c4f2a25f6988b22b1366e09f9) | Referenzprojekt im Elite-Dangerous-Modding. Copyright (c) 2026 characterecho-sean. Der Verweis dokumentiert die lokal vorhandene Referenz. Eine direkte Übernahme von ED-UP-Quellcode wurde für diesen Snapshot nicht festgestellt. | [MIT](licenses/ED-UP-MIT.txt) |
| [NVIDIA DLSS / NGX](https://github.com/NVIDIA/DLSS) | Separates SDK für Super Resolution und Ray Reconstruction. Die Integration befindet sich in `V150/neural.h` und `neural.cpp`. SDK, Bibliotheken und Laufzeit-DLLs sind nicht enthalten. | [NVIDIA RTX SDKs License](licenses/NVIDIA-RTX-SDKs.txt) |
| AMD FidelityFX, lokales ffx-dx11 mit FSR 3.1.2 | Abhängigkeit des EDPE-Builds. Der lokale Stand nennt Commit `9b04fa49abae5aa341c0007af13c8ba1b4ad9913`. Copyright © 2023 Advanced Micro Devices, Inc. | [MIT](licenses/FidelityFX-MIT.txt) |
| [Dear ImGui](https://github.com/ocornut/imgui) | Oberfläche und Build-Abhängigkeit von EDPE. Copyright (c) 2014–2026 Omar Cornut. | [MIT](licenses/Dear-ImGui-MIT.txt) |

Python, [NumPy](https://numpy.org/doc/stable/license.html), [Pillow](https://pillow.readthedocs.io/en/stable/about.html#license), die Windows-Entwicklungswerkzeuge und das Spiel werden separat installiert. Die genannten Fremdlizenzen gelten jeweils für die zugehörigen Komponenten. Dieses Archiv enthält keine Spielinstallation, extrahierten Spieltexturen, Mesh-Archive oder NVIDIA-Laufzeitdateien.
