# EDPT .001 · Path Tracing für Elite Dangerous Odyssey

[**EDPT .001 für Windows herunterladen (ZIP)**](https://github.com/HaareistNase/EDPT/releases/download/v0.001/EDPT-0.001-win64.zip) · [Installation Schritt für Schritt](INSTALLATION.md) · [Release](https://github.com/HaareistNase/EDPT/releases/tag/v0.001)

Experimenteller Grafikmod für die 64-Bit-Version von Odyssey. EDPT übernimmt Geometrie, Material- und Lichtdaten aus der laufenden DX11-Szene und berechnet die Beleuchtung unterstützter Bilder mit DX12 und DXR. Die Ausgabe bleibt bei **3840 × 2160**. Ray Reconstruction verarbeitet die Szene in derselben Auflösung. Das HUD wird danach eingeblendet.

## Schnellstart

1. Stelle im Spiel **3840 × 2160** ein und beende Spiel und Launcher.
2. Lade die oben verlinkte ZIP-Datei herunter. Rechtsklick → **Alle extrahieren**.
3. Öffne in Steam die Bibliothek. Rechtsklick auf **Elite Dangerous → Verwalten → Lokale Dateien durchsuchen**. Öffne dann **Products → elite-dangerous-odyssey-64**.
4. Sichere vorhandene gleichnamige Dateien außerhalb des Spielordners. Kopiere **dxgi.dll** und **nvngx_dlssd.dll** aus dem entpackten Ordner neben **EliteDangerous64.exe**.
5. Starte Odyssey. Im Cockpit kannst du mit **Strg + F6** zwischen der Originalansicht und EDPT wechseln.

[Die ausführliche Anleitung](INSTALLATION.md) enthält Voraussetzungen, Funktionsprüfung, Hilfe bei Startproblemen und Deinstallation.

## Grenzen dieser Version

- Getesteter Zielpfad ist Windows x64 mit einer RTX-Grafikkarte, DXR und 4K. Andere Auflösungen und VR sind für diesen Stand nicht validiert.
- Bei unvollständigen Szenendaten kann der Originalrenderer sichtbar bleiben. Die Geometrieabdeckung und indirekte Beleuchtung sind begrenzt.
- Bei Kopfbewegungen können Schatten flackern. Einzelne Menüs können zu durchsichtig oder zu dunkel sein. Die letzten HUD-Korrekturen sind nur in aufgezeichneten Szenen geprüft.
- Ray Reconstruction benötigt GPU-Zeit. Die Bildrate hängt von Szene und Hardware ab. Diese Version enthält kein Super Resolution und keine Frame Generation.

## Entwicklung

[CobraLab](CobraLab) enthält die Shader und den DX12-Renderer. [CobraLive](CobraLive) verbindet ihn mit dem Spiel. [Build-Anleitung](BUILD.md) · [Fremdkomponenten und Lizenzen](THIRD_PARTY_NOTICES.md).

Inoffizielles Community-Projekt. Die Veröffentlichung enthält keine Spielinstallation. Vor dem Einsatz im Online-Spiel bitte die geltenden Spielregeln beachten.

## English quick start

Download **EDPT-0.001-win64.zip** above. Set Odyssey to 3840 × 2160 and close the game and launcher. Extract the ZIP. Back up any existing files with the same names outside the game folder. Copy **dxgi.dll** and **nvngx_dlssd.dll** beside **EliteDangerous64.exe** in **Products/elite-dangerous-odyssey-64**. Start Odyssey and press **Ctrl + F6** in the cockpit to compare. To uninstall, close the game, remove those two mod files and restore your backups.
