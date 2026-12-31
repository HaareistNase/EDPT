# EDPT v0.3

## Installation von EDPT v0.3 (Path78)

Du brauchst Elite Dangerous Odyssey auf einem Windows-PC (64 Bit), eine Grafikkarte mit DXR und Shader Model 6.5 sowie einen aktuellen Grafiktreiber.

1. Lade [EDPT-0.3-win64.zip](https://github.com/HaareistNase/EDPT/releases/download/v0.3/EDPT-0.3-win64.zip) und die [SHA-256-Prüfsumme](https://github.com/HaareistNase/EDPT/releases/download/v0.3/EDPT-0.3-win64.zip.sha256) herunter. Die automatisch erzeugten GitHub-Archive „Source code“ enthalten nur den Quellcode.
2. Prüfe im Downloadordner mit PowerShell `Get-FileHash .\EDPT-0.3-win64.zip -Algorithm SHA256`. Vergleiche den Wert mit der Prüfsummendatei. Entpacke das ZIP bei Übereinstimmung.
3. Beende Elite und den Launcher. Öffne in der Steam-Bibliothek per Rechtsklick auf Elite Dangerous **Verwalten → Lokale Dateien durchsuchen**. Wechsle dort zu `Products\elite-dangerous-odyssey-64`. Bei anderen Installationen suche den Odyssey-Ordner mit `EliteDangerous64.exe`.
4. Sichere eine vorhandene `dxgi.dll` außerhalb des Spielordners. Kläre zuerst, zu welchem Mod sie gehört. Mehrere DXGI-Mods können denselben Dateinamen belegen.
5. Kopiere **nur `dxgi.dll` direkt neben `EliteDangerous64.exe`**. Der Launcher-Ordner und Windows-Systemverzeichnisse sind dafür ungeeignet.

Beispiel für eine Steam-Bibliothek auf Laufwerk D

```text
D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll
```

SHA-256 der entpackten `dxgi.dll`

```text
8f1bc845a18d06a1e29078e2ed6e805baa558f947511367c1b8104a9f207b081
```

**Erster Start** — Starte Odyssey wie gewohnt. Das Spiel beginnt in DX11. Drücke im aktiven Spielfenster **Strg+F6** für EDPT. Mit **Strg+F9** schaltest du die Statusanzeige um. Für einen direkten Vergleich lass die Kamera am Landepad stehen und drücke erneut **Strg+F6**. Der Wechsel zurück zu DX11 erfolgt ausschließlich manuell.

**Deinstallation** — Schließe Spiel und Launcher, entferne die EDPT-Datei `dxgi.dll` aus dem oben genannten Ordner und lege gegebenenfalls deine Sicherung unter ihrem ursprünglichen Namen zurück.

## Bedienung im aktiven Spielfenster

| Taste | Funktion |
|---|---|
| Strg+F6 | DX11 und DX12 umschalten |
| Strg+F8 | Reduzierte Schattenstrahlen umschalten, anfangs an |
| Strg+F9 | Statusanzeige ein- oder ausblenden |
| Strg+F10 | Umgebungslicht umschalten, anfangs an |
| Strg+F11 | In DX12 Path77 mit Path78 vergleichen, in DX11 die Referenz messen |
| Strg+F7 | Optionale Effektaufnahme in EDPT-effects.tsv |
| Strg+Umschalt+F7 | Waffenaufnahme in EDPT-weapons.tsv |


Die Leistungsmessung mit Strg+F11 schreibt `EDPT-pipeline78.tsv` und `EDPT-gpu78.tsv` im Spielordner. Einzelheiten stehen in [TESTS.md](TESTS.md).
