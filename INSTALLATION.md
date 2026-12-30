# EDPT v0.2 installieren und testen

Erforderlich sind Windows x64, Elite Dangerous Odyssey und eine DXR-fähige GPU. Fenster oder randloses Fenster verwenden. Zum Vergleich mit 1,0× Spielauflösung starten und andere Upscaler deaktivieren.

## Installation

[EDPT-0.2-win64.zip laden](https://github.com/HaareistNase/EDPT/releases/download/v0.2/EDPT-0.2-win64.zip) · [SHA-256](https://github.com/HaareistNase/EDPT/releases/download/v0.2/EDPT-0.2-win64.zip.sha256)

Elite und Launcher beenden. Im ZIP ist **dxgi.dll** die einzige Datei für das Spiel. Sichere eine vorhandene dxgi.dll außerhalb des Spielordners und kopiere die neue Datei direkt neben **EliteDangerous64.exe**.

Beispiel für den vollständigen Zielpfad bei Steam

    D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll

Bei einer anderen Bibliothek Elite in Steam über **Verwalten → Lokale Dateien durchsuchen** öffnen und von dort nach `Products\elite-dangerous-odyssey-64` wechseln. Keine Windows-Systemdateien ersetzen.

Im Cockpit mit **Strg+F6** von der Originalausgabe zu DX12 und wieder zurück wechseln. **Strg+F9** blendet den grünen Statusbalken ein oder aus. **Strg+F7** entfällt.

## Update und Kontrolle

- Das ZIP aus den Release-Assets verwenden. Das automatisch erzeugte Quellcodearchiv enthält keine gebaute DLL.
- Bei v0.1 nur dxgi.dll ersetzen. EDPT benötigt weder nvngx_dlss.dll noch nvngx_dlssd.dll. Nur Dateien aus älteren EDPT-Paketen bei Bedarf separat sichern. Keine anderen Grafikmods überschreiben oder mit einem weiteren DXGI-Proxy mischen.
- Die Prüfsumme des Downloads lässt sich im Downloadordner per PowerShell mit `Get-FileHash .\EDPT-0.2-win64.zip -Algorithm SHA256` mit der .sha256-Datei vergleichen.
- Der grüne Balken oben links bestätigt ein geprüftes DX12-Bild. Alte edpe.log und EDPT-DLSS.log können noch vorhanden sein. Path52 schreibt dort keine laufenden Messwerte.
- Für einen FPS-Vergleich dieselbe Szene mit gleicher Kamera, Auflösung und denselben Grafikeinstellungen verwenden. Nach jedem Wechsel kurz warten.

## Rückbau

Elite und Launcher beenden. Die EDPT-dxgi.dll aus dem oben genannten Odyssey-Ordner entfernen und gegebenenfalls die gesicherte ursprüngliche Datei unter ihrem alten Namen zurückkopieren. Für den Rückweg zu v0.1 auch die zugehörige gesicherte nvngx_dlss.dll wiederherstellen.
