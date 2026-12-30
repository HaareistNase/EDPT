# EDPT v0.2 · Path52

Experimenteller DX12-Renderer für Elite Dangerous Odyssey unter Windows x64. EDPT nutzt DXR für Sichtbarkeit und Schatten. Das Spiel liefert Geometrie, Materialdaten und Teile der Beleuchtung. Elite zeichnet das HUD und übernimmt die abschließende Bildverarbeitung.

## Installation und Änderungen

Path52 rendert in nativer Auflösung. Der Renderer behält feste Materialbindungen zwischen Zeichenaufrufen bei. Die laufende Protokollierung, HDR-Stichproben und GPU-Zeitmessungen entfallen. DLSS Quality und Ray Reconstruction sind in diesem Renderpfad inaktiv.

[EDPT-0.2-win64.zip laden](https://github.com/HaareistNase/EDPT/releases/download/v0.2/EDPT-0.2-win64.zip) · [SHA-256](https://github.com/HaareistNase/EDPT/releases/download/v0.2/EDPT-0.2-win64.zip.sha256)

Elite und Launcher beenden. Im ZIP ist **dxgi.dll** die einzige Datei für das Spiel. Sichere eine vorhandene dxgi.dll außerhalb des Spielordners und kopiere die neue Datei direkt neben **EliteDangerous64.exe**.

Beispiel für den vollständigen Zielpfad bei Steam

    D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll

Bei einer anderen Bibliothek Elite in Steam über **Verwalten → Lokale Dateien durchsuchen** öffnen und von dort nach `Products\elite-dangerous-odyssey-64` wechseln. Keine Windows-Systemdateien ersetzen.

Im Cockpit mit **Strg+F6** von der Originalausgabe zu DX12 und wieder zurück wechseln. **Strg+F9** blendet den grünen Statusbalken ein oder aus. **Strg+F7** entfällt.

Beim Update von v0.1 wird nur dxgi.dll ersetzt. Eine zuvor von EDPT mitgelieferte nvngx_dlss.dll kann außerhalb des Spielordners gesichert werden. Fremde DLLs unverändert lassen.

Die HDR-Übergabe und die Wiederherstellung der Materialbindungen wurden in fünf Auflösungen geprüft. Ein FPS-Gewinn im Spiel ist noch nicht gemessen.

[Installation und Rückbau](INSTALLATION.md) · [Build und Tests](BUILD.md) · [Lizenzen](THIRD_PARTY_NOTICES.md)

## Bekannte Grenzen

Der grüne Balken bestätigt die DX12-Ausgabe für das aktuelle Bild. Er sagt nichts über die Vollständigkeit einzelner Materialien aus. Bei Carrier-Logos, Landefeldern und Hologrammen können Flächen fehlen oder schwarz erscheinen. Planeten können ihre Helligkeit spät wechseln. Ausgeblendete Geometrie kann für Schatten fehlen.

Unabhängiges Testprojekt. Spiel und Spieldaten sind separat erforderlich.
