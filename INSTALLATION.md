## Installation von EDPT v0.59

Du brauchst Elite Dangerous Odyssey auf Windows x64, eine Grafikkarte mit DXR und Shader Model 6.5 sowie einen passenden Treiber. Verwende den [Windows-Download](https://github.com/HaareistNase/EDPT/releases/download/v0.59/EDPT-0.59-win64.zip). Die automatisch erzeugten Quellarchive enthalten keine fertige DLL.

1. Beende Elite und den Launcher. Lade die ZIP und die [Prüfsumme](https://github.com/HaareistNase/EDPT/releases/download/v0.59/EDPT-0.59-win64.zip.sha256) herunter. Vergleiche in PowerShell im Downloadordner `Get-FileHash .\EDPT-0.59-win64.zip -Algorithm SHA256` mit der Prüfsumme. Entpacke die ZIP bei Übereinstimmung.
2. Öffne in Steam die lokalen Dateien von Elite Dangerous und darin `Products\elite-dangerous-odyssey-64`. Bei anderen Bibliotheken oder Launchern suche den Ordner mit **EliteDangerous64.exe**.
3. Sichere eine vorhandene `dxgi.dll` außerhalb des Spielordners. Verwende nur eine DXGI-Erweiterung gleichzeitig. Kopiere ausschließlich die neue **dxgi.dll** neben **EliteDangerous64.exe**. Beispiel für eine Steam-Bibliothek auf D

   `D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll`

4. Starte Odyssey wie gewohnt. Drücke im aktiven Spielfenster **Strg+F6**. Beim ersten Start läuft EDPT mit Kantenglättung, reduzierter Schattenabtastung und Umgebungslicht. Die Statusbalken sind ausgeblendet. Mit **Strg+F9** kannst du die Ausgabe prüfen.
5. Für Updates wiederhole die Schritte mit der neuen DLL. Zur Deinstallation beende Spiel und Launcher, entferne die EDPT-DLL und stelle gegebenenfalls die vorherige DLL wieder her. Berichte kannst du separat löschen. Ändere keine Windows-Systemdateien.

## Gespeicherte Schalter in v0.59

Strg+F5 (Kantenglättung), Strg+F7 (Cockpit-Selbstverschattung), Strg+F8 (reduzierte Schattenabtastung), Strg+F9 (Statusbalken) und Strg+F10 (Umgebungslicht) gelten auch nach dem Neustart. Beim Umschalten schreibt EDPT die fünf Werte in `%LOCALAPPDATA%\EDPT.ini` im Abschnitt `[Display]`. Für die Standardwerte beende das Spiel und lösche diese Datei. Ohne Schreibzugriff bleiben Änderungen nur für die Sitzung erhalten. Ohne gespeicherte Auswahl ist die Cockpit-Selbstverschattung aus und das Umgebungslicht an. EDPT startet weiterhin mit DX11.

## Fehler melden mit Strg+F11

Drücke **Strg+F11** einmal, während der Fehler sichtbar ist und das Spiel den Fokus hat. Halten erzeugt keine Serie. Suche neben EliteDangerous64.exe nach `EDPT-bug-JJJJMMTT-HHMMSS-mmm.log` (UTC). Falls dort kein Schreiben möglich ist, prüfe `%TEMP%`. Ohne Schreibrechte an beiden Orten entsteht keine Datei.

Bei aktiver EDPT-Ausgabe erfasst EDPT zusätzlich GPU-Zeiten für 600 Bilder und hängt sie an `EDPT-adaptive059.tsv` neben der Spiel-EXE an. Lass das Spiel dafür einige Sekunden weiterlaufen. Die Messung kann ohne Schreibrechte oder bei einem vorzeitigen Spielende fehlen. Die Dateien bleiben lokal. Es gibt keinen automatischen Upload und keinen automatischen Crashdump. Die alte Testbezeichnung in der Kopfzeile des Fehlerberichts ist kein Versionsnachweis. Die Tastenerkennung bleibt aktiv. Bei einem stehenden Bild kann die Taste funktionieren, solange das Spiel die Bildausgabe noch aufruft. Nach einem Prozessabsturz oder bei vollständig blockiertem Renderthread ist kein nachträglicher Bericht möglich.

Der Bericht enthält je nach Verfügbarkeit Ausgabeformat, Auflösung, GPU-Kennung, Speicherbudget, Rendererwahl, Schalter und Gerätefehler. Bei aktiver DX12-Sitzung kommen Geometrie, Lichtquellen und Verarbeitungsstand hinzu. `state` bedeutet 0 wartend, 1 Geometrie, 2 beleuchtet, 3 Overlay oder 4 verworfen. `post` zeigt den Fortschritt der Nachbearbeitung. `reject` ist bei einem verworfenen Bild relevant. `aa` bezeichnet die Auswahl und `aaApplied` die tatsächliche Anwendung.

Prüfe den Inhalt vor der Weitergabe. Füge bei einem [GitHub-Issue](https://github.com/HaareistNase/EDPT/issues) den Bericht, GPU-Modell, Treiberversion, Spielversion, Fenstermodus und Schritte zum Nachstellen bei. Hilfreich sind Screenshots aus derselben Kameraposition und der Hinweis, ob Strg+F6 die Ausgabe wiederherstellt.
