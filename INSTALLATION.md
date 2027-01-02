## Installation von EDPT v0.60

Du brauchst Elite Dangerous Odyssey auf Windows x64, eine Grafikkarte mit DXR und Shader Model 6.5 sowie einen passenden Treiber. Verwende den [Windows-Download](https://github.com/HaareistNase/EDPT/releases/download/v0.60/EDPT-0.60-win64.zip). Die automatisch erzeugten Quellarchive enthalten keine fertige DLL.

1. Beende Elite und den Launcher. Lade die ZIP und die [Prüfsumme](https://github.com/HaareistNase/EDPT/releases/download/v0.60/EDPT-0.60-win64.zip.sha256) herunter. Vergleiche in PowerShell im Downloadordner `Get-FileHash .\EDPT-0.60-win64.zip -Algorithm SHA256` mit der Prüfsumme. Entpacke die ZIP bei Übereinstimmung.
2. Öffne in Steam die lokalen Dateien von Elite Dangerous und darin `Products\elite-dangerous-odyssey-64`. Bei anderen Bibliotheken oder Launchern suche den Ordner mit **EliteDangerous64.exe**.
3. Sichere eine vorhandene `dxgi.dll` außerhalb des Spielordners. Verwende nur eine DXGI-Erweiterung gleichzeitig. Kopiere ausschließlich die neue **dxgi.dll** neben **EliteDangerous64.exe**. Beispiel für eine Steam-Bibliothek auf D

   `D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll`

4. Starte Odyssey und öffne mit **Strg+F5** die Grafikoptionen. Wähle **Pathtracing** und drücke **Enter**, um EDPT zu aktivieren. Der Eintrag **Statusbalken** zeigt auf Wunsch den Betriebszustand oben links an.
5. Für Updates wiederhole die Schritte mit der neuen DLL. Zur Deinstallation beende Spiel und Launcher, entferne die EDPT-DLL und stelle gegebenenfalls die vorherige DLL wieder her. Berichte kannst du separat löschen. Ändere keine Windows-Systemdateien.

## Bedienung und gespeicherte Einstellungen

**Strg+F5** öffnet und schließt das Menü. Wähle mit **↑ / ↓** eine Zeile und ändere den Wert mit **← / →** oder **Enter**. Das Menü pausiert Elite nicht. Das Spiel kann dieselben Tasten ebenfalls auswerten. Bei Fokusverlust schließt sich das Menü.

**Strg+F6** funktioniert auch bei geschlossenem Menü. EDPT startet wie bisher mit DX11. Die übrigen fünf Einstellungen speichert EDPT unter `%LOCALAPPDATA%\EDPT.ini` im Abschnitt `[Display]`. Bestehende Werte bleiben gültig. Für Ambient Occlusion bedeutet `CockpitAO=0` aus, `1` nur Cockpit und `2` Fullscreen. Ohne Schreibzugriff bleiben Änderungen nur für die Sitzung erhalten. Um die Standardwerte wiederherzustellen, beende das Spiel und lösche die EDPT.ini.

## Fehler melden mit Strg+F11

Drücke **Strg+F11** einmal, während der Fehler sichtbar ist und das Spiel den Fokus hat. Halten erzeugt keine Serie. Suche neben EliteDangerous64.exe nach `EDPT-bug-JJJJMMTT-HHMMSS-mmm.log` (UTC). Falls dort kein Schreiben möglich ist, prüfe `%TEMP%`. Ohne Schreibrechte an beiden Orten entsteht keine Datei.

Bei aktiver EDPT-Ausgabe misst die Diagnose zusätzlich 160 Bilder. Zu Fuß vergleicht sie im Hintergrund Lichtvarianten mit der regulären Darstellung. Die Bildrate kann dabei vorübergehend sinken. Bleib ungefähr 15 Sekunden stehen. Die Messwerte landen neben der Spiel-EXE in `EDPT-light060.tsv` und `EDPT-ao060.tsv`. Die Messung kann ohne Schreibrechte oder bei einem vorzeitigen Spielende fehlen. Die Dateien bleiben lokal. Es gibt keinen automatischen Upload und keinen automatischen Crashdump. Die alte Testbezeichnung in der Kopfzeile des Fehlerberichts ist kein Versionsnachweis. Die Tastenerkennung bleibt aktiv. Bei einem stehenden Bild kann die Taste funktionieren, solange das Spiel die Bildausgabe noch aufruft. Nach einem Prozessabsturz oder bei vollständig blockiertem Renderthread ist kein nachträglicher Bericht möglich.

Der Bericht enthält je nach Verfügbarkeit Ausgabeformat, Auflösung, GPU-Kennung, Speicherbudget, Rendererwahl, Schalter und Gerätefehler. Bei aktiver DX12-Sitzung kommen Geometrie, Lichtquellen und Verarbeitungsstand hinzu. `state` bedeutet 0 wartend, 1 Geometrie, 2 beleuchtet, 3 Overlay oder 4 verworfen. `post` zeigt den Fortschritt der Nachbearbeitung. `reject` ist bei einem verworfenen Bild relevant. `aa` bezeichnet die Auswahl und `aaApplied` die tatsächliche Anwendung.

Prüfe den Inhalt vor der Weitergabe. Füge bei einem [GitHub-Issue](https://github.com/HaareistNase/EDPT/issues) den Bericht, GPU-Modell, Treiberversion, Spielversion, Fenstermodus und Schritte zum Nachstellen bei. Hilfreich sind Screenshots aus derselben Kameraposition und der Hinweis, ob Strg+F6 die Ausgabe wiederherstellt.
