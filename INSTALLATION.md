# EDPT v0.1 installieren und testen

## Vorbereitung

Du brauchst Windows x64, Elite Dangerous Odyssey und eine DXR-fähige GPU. Für DLSS Quality brauchst du zusätzlich eine kompatible NVIDIA RTX mit passendem Treiber. Verwende den Fenster- oder randlosen Fenstermodus und starte mit 1,0× Spielauflösung ohne weitere Upscaler. Die eigene DX12-Ausgabe ist für den Fenstermodus ausgelegt.

1. Beende Elite und den Launcher. Lade **EDPT-0.1-win64.zip** aus dem [Release v0.1](https://github.com/HaareistNase/EDPT/releases/tag/v0.1) und entpacke das Archiv.
2. Öffne den Ordner mit **EliteDangerous64.exe**. Bei Steam findest du ihn über Verwalten → Lokale Dateien durchsuchen → Products → elite-dangerous-odyssey-64.
3. Sichere vorhandene dxgi.dll und nvngx_dlss.dll außerhalb des Spielordners. Das gilt auch für Path48 und andere Grafikmods. Vermische keine DXGI-Proxys.
4. Kopiere **dxgi.dll** und **nvngx_dlss.dll** direkt neben EliteDangerous64.exe. Die Datei nvngx_dlssd.dll aus dem alten RR-Paket ersetzt die neue DLL nicht. Windows-Systemordner bleiben unverändert.
5. Starte Elite. Drücke im Cockpit Strg+F6 für DX12. Prüfe den grünen Balken und schalte erst dann mit Strg+F7 DLSS Quality ein. Strg+F9 blendet den Balken aus oder wieder ein.

## Kontrolle

EDPT-DLSS.log im Spielordner protokolliert die letzte Aktivierung, die Ein- und Ausgabegröße sowie das Ausschalten. Bei 4K wurde im NGX-Test 2560 × 1440 gewählt. Bei Full HD war es 1280 × 720. Der erste Aufruf kann wegen der Initialisierung länger dauern. Bei fehlender Laufzeit oder einem gemeldeten NGX-Fehler bleibt die native Berechnung aktiv. Nach Behebung des Fehlers Elite neu starten.

edpe.log enthält die DX12-Diagnose. „post=11/11 verifiedBackbuffer=1“ bestätigt die geprüfte Ausgabe. „HDR compare“ meldet stichprobenartig Pixel, die bei der Übergabe auf null gefallen sind. Das kann auch bei korrekten Schatten vorkommen. „planet“ protokolliert Wechsel der erkannten Planetenebene.

## Zurück zu Path48 oder zum Original

Zum direkten Vergleich Strg+F6 drücken. Für den vollständigen Rückbau Elite und Launcher beenden. Entferne nur die beiden Dateien aus diesem Paket und spiele deine zuvor gesicherten Dateien wieder ein. Für Path48 ist das die gesicherte Path48-dxgi.dll unter ihrem ursprünglichen Namen dxgi.dll.
