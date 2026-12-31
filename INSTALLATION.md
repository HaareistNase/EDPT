# EDPT v0.25 installieren

Vorausgesetzt werden Windows x64, Elite Dangerous Odyssey, ein aktueller Grafiktreiber und eine DXR-fähige GPU mit Shader Model 6.5. Für Vergleichsmessungen 1,0× Auflösung und keine weiteren Upscaler verwenden. EDPT aktiviert weder DLSS noch Ray Reconstruction.

1. [Windows x64 herunterladen](https://github.com/HaareistNase/EDPT/releases/download/v0.25/EDPT-0.25-win64.zip) · [SHA-256](https://github.com/HaareistNase/EDPT/releases/download/v0.25/EDPT-0.25-win64.zip.sha256). Das Release-ZIP enthält die DLL. Die automatisch erzeugten Quellarchive enthalten keine gebaute DLL.
2. Mit PowerShell `Get-FileHash .\EDPT-0.25-win64.zip -Algorithm SHA256` mit der .sha256-Datei vergleichen. Bei Übereinstimmung entpacken und SHA-256 der DLL prüfen. Erwartet wird 905A8A2B85DA14F87A1113CA33CA7D9D2C7A825633DC0AFC70B60B542703D40C.
3. Elite und Launcher beenden. In Steam über Elite Dangerous → Verwalten → Lokale Dateien durchsuchen den Spielordner öffnen. In Products\elite-dangerous-odyssey-64 muss EliteDangerous64.exe liegen. Bei abweichendem Installationsort ist die EXE maßgeblich.
4. Eine vorhandene dxgi.dll außerhalb des Spielordners sichern. Keine zwei DXGI-Proxys kombinieren. Nur dxgi.dll neben EliteDangerous64.exe kopieren. Keine Windows-Systemdateien ändern. Beispiel für Steam auf D

       D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll

5. Odyssey starten. Die Ausgabe beginnt in DX11. Im Spiel Strg+F6 drücken. Bei eingeblendeter Anzeige bestätigt Grün oben links die aktive DX12-Ausgabe. Orange steht für reduzierte Schattenstrahlen, Cyan für Umgebungslicht. Für den Betrieb sind keine zusätzlichen EDPT-DLLs, Python oder Shaderdateien erforderlich.

## Bedienung im aktiven Spielfenster

| Taste | Funktion |
|---|---|
| Strg+F6 | DX11 und DX12 umschalten |
| Strg+F8 | Reduzierte Schattenstrahlen umschalten, anfangs an |
| Strg+F9 | Statusanzeige ein- oder ausblenden |
| Strg+F10 | Umgebungslicht umschalten, anfangs an |
| Strg+F11 | In DX12 den A/B-Test starten, in DX11 die Referenz messen |
| Strg+F7 | Optionale Effektaufnahme in EDPT-effects.tsv |
| Strg+Umschalt+F7 | Waffenaufnahme in EDPT-weapons.tsv |

## Update und Rückbau

Beim Update die bisherige EDPT-DLL sichern und ersetzen. Bei Startproblemen zuerst Pfad, Namen und weitere Grafikmods prüfen. Zum Rückbau Spiel und Launcher schließen, ausschließlich die installierte EDPT-dxgi.dll entfernen und die gesicherte Originaldatei unter ihrem vorherigen Namen wiederherstellen. Messdateien können separat archiviert werden.
