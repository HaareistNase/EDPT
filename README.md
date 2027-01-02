# EDPT v0.63 · Licht und Schatten für Elite Dangerous Odyssey

**EDPT ist ein experimenteller Hybridrenderer für Windows x64.** Er nutzt die Szene, die Elite gerade für deine Kamera vorbereitet, und berechnet die Beleuchtung vieler Oberflächen auf der Grafikkarte neu. Dazu kombiniert er die DirectX-11-Ausgabe des Spiels mit DirectX 12 und hardwarebeschleunigtem Raytracing (DXR). Du kannst im laufenden Spiel mit **Strg+F6** zwischen der normalen Darstellung und EDPT wechseln.

## NVIDIA-Optionen und gespeicherte Rendererwahl

- Strg+F5 bietet DLAA, DLSS Super Resolution, Ray Reconstruction, Frame Generation und Reflex auf unterstützter Hardware. Zum Einstieg empfehlen wir DLAA und Reflex. Bei unseren Tests blieb die Kamera ruhig. DLSS und Ray Reconstruction zeigten teils sichtbare Qualitätsverluste.
- **Frame Generation ist experimentell.** Beim letzten 4K-Test in Elite kamen 0 von 160 Zwischenbildern zur Ausgabe. Verspätete Ergebnisse werden verworfen. Für den Test den randlosen Fenstermodus nutzen und VSync ausschalten.
- Menü und Strg+F6 speichern die Rendererwahl. Ohne gespeicherte Wahl startet DX11. Karten und FSS ändern die Auswahl nicht.
- Strg+F11 protokolliert Reflex und die Frame-Ausgabe in EDPT-fg063.tsv. Eine dünne dunkle Linie über dem Horizont ist noch offen.

Bei beendetem Spiel die vier DLLs aus der ZIP neben EliteDangerous64.exe installieren. Vorhandene Dateien vorher außerhalb des Spielordners sichern.

## Installation von EDPT v0.63

Du brauchst Elite Dangerous Odyssey auf Windows x64, eine Grafikkarte mit DXR und Shader Model 6.5 sowie einen passenden Treiber. Verwende den [Windows-Download](https://github.com/HaareistNase/EDPT/releases/download/v0.63/EDPT-0.63-win64.zip). Die automatisch erzeugten Quellarchive enthalten keine fertige DLL.

1. Beende Elite und den Launcher. Lade die ZIP und die [Prüfsumme](https://github.com/HaareistNase/EDPT/releases/download/v0.63/EDPT-0.63-win64.zip.sha256) herunter. Vergleiche in PowerShell im Downloadordner `Get-FileHash .\EDPT-0.63-win64.zip -Algorithm SHA256` mit der Prüfsumme. Entpacke die ZIP bei Übereinstimmung.
2. Öffne in Steam die lokalen Dateien von Elite Dangerous und darin `Products\elite-dangerous-odyssey-64`. Bei anderen Bibliotheken oder Launchern suche den Ordner mit **EliteDangerous64.exe**.
3. Sichere vorhandene gleichnamige DLLs außerhalb des Spielordners. Verwende nur eine DXGI-Erweiterung gleichzeitig. Kopiere **dxgi.dll**, **nvngx_dlss.dll**, **nvngx_dlssd.dll** und **nvngx_dlssg.dll** neben **EliteDangerous64.exe**. Beispiel für eine Steam-Bibliothek auf D

   `D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll`

4. Starte Odyssey und öffne mit **Strg+F5** die Grafikoptionen. Wähle **Pathtracing** und drücke **Enter**, um EDPT zu aktivieren. Der Eintrag **Statusbalken** zeigt auf Wunsch den Betriebszustand oben links an.
5. Für Updates wiederhole die Schritte mit den neuen DLLs. Zur Deinstallation beende Spiel und Launcher, entferne die vier installierten DLLs und stelle gesicherte Originale wieder her. Berichte kannst du separat löschen. Ändere keine Windows-Systemdateien.

## Was sieht man davon?

Stell dir vor, du stehst auf einem Landepad. Über dem Schiff hängt eine lange Leuchte. Zwischen der Leuchte und dem Boden verläuft ein Stahlträger. EDPT prüft von einem Punkt auf dem Boden aus, welche Teile der Leuchte der Träger verdeckt. Wenn nur ein Teil sichtbar ist, bekommt die Stelle entsprechend weniger Licht. Auf rauem Beton verteilt sich das Licht anders als auf einer lackierten Metallplatte. Blickst du aus einem anderen Winkel darauf, verändert sich der Glanz.

Ob das im Spiel gelingt, hängt davon ab, ob EDPT den Träger, die Leuchte und das Material der Fläche tatsächlich erfasst hat. Fehlt der Träger, kann Licht durchscheinen. Fehlt die Materialzuordnung, kann eine Fläche fast schwarz bleiben. Das erklärt auch, warum zwei Stationen mit ähnlicher Architektur unterschiedlich aussehen können.

## Was passiert bei jedem Bild?

1. **Die Szene erfassen.** Beim Start lädt das Spiel die lokale `dxgi.dll`. Sie beobachtet die DirectX-11-Zeichenbefehle und erkennt unterstützte Renderdurchgänge an ihren Shadern und gebundenen Ressourcen. So erhält EDPT unter anderem Dreiecke, Texturen, Materialparameter und Lichtdaten. Das Spiel liefert außerdem Zwischenbilder, in denen beispielsweise Oberflächenrichtungen, Glanz und Eigenleuchten stehen.
2. **Geometrie und Material zusammenführen.** EDPT rekonstruiert Dreieckspositionen relativ zur Kamera. Es ordnet den Dreiecken Texturkoordinaten und Materialdaten zu. Dazu gehören Grundfarbe, Rauheit, Reflexionsstärke und unterstützte Auflagen wie aufgemalte Markierungen. Eine große gemeinsame Textur, der Materialatlas, macht diese Daten für die Strahlberechnung zugänglich.
3. **Treffer suchen.** DirectX 12 baut eine räumliche Suchstruktur aus den erfassten Dreiecken auf. Damit kann die GPU große Teile der Szene bei einer Strahlanfrage überspringen. Für einen Bildpunkt mit einer zu berechnenden Oberfläche verfolgt EDPT einen Strahl von der Kamera in die Szene. An schwierigen Kanten versucht es bei Bedarf weitere, leicht versetzte Richtungen. Aus dem Treffer bestimmt es die Stelle auf der Oberfläche und liest das passende Material.
4. **Direktes Licht berechnen.** Der Shader wertet Sonnenlicht und unterstützte lokale Lichtquellen aus. Er berücksichtigt Abstand, Ausrichtung, Blickwinkel und Material. Für die Sonne sowie geeignete Spot- und Flächenleuchten prüft er mit Schattenstrahlen, ob Geometrie im Weg liegt. Lange Leuchten können an mehreren Stellen abgetastet werden. Eigenleuchtende Flächen wie Anzeigen behalten einen eigenen Helligkeitsbeitrag.
5. **Umgebungslicht ergänzen.** Im Schiff übernimmt EDPT jetzt auch das farbige Umgebungslicht des Spiels, etwa auf Carrieraufbauten im Licht eines roten Sterns. Bei erfasstem Gelände bleibt die bisherige Bodenbeleuchtung aktiv. EDPT liest räumlich verteilte Lichtproben aus und mischt benachbarte Werte. Dadurch können auch Flächen im Schatten Licht und Farbe aus ihrer Umgebung erhalten. Auf Planeten schätzt EDPT zusätzlich aus sichtbaren Geländestichproben eine mittlere Bodenfarbe und Bodenrichtung. Daraus berechnet es, wie viel Sonnenlicht der Boden auf andere Flächen zurückwerfen könnte. Rauheit und Blickwinkel beeinflussen auch den Glanzanteil.
6. **Das Bild zusammensetzen.** EDPT verwendet für Himmel und erkannte Planetenbereiche die entsprechenden Bildschichten von Elite. Es kann Beiträge von Scheinwerfern, Lichtkegeln und Linseneffekten übernehmen. Das neu beleuchtete HDR-Zwischenbild geht über gemeinsam genutzte GPU-Ressourcen an die Ausgabekette des Spiels zurück. Cockpitanzeigen, Menüs und die abschließende Bildverarbeitung bleiben mit Elite verbunden. HDR bezeichnet hier das interne Helligkeitsformat. Ein HDR-Monitor ist dafür nicht erforderlich.

## Wie weit reicht das Raytracing?

EDPT kombiniert echte Strahltests für Oberflächen und Schatten mit vereinfachten Verfahren für indirektes Licht. **Es berechnet keine vollständigen Lichtwege mit beliebig vielen Reflexionen.** Der Glanzanteil kann die Umgebung oder den Boden farblich andeuten. Ein detailgetreues Spiegelbild eines vorbeifliegenden Schiffs entsteht dadurch nicht.

Elite bestimmt weiterhin, welche Objekte es zum Zeichnen einreicht. EDPT kennt nur den erfassten Teil der Szene. Ausgeblendete Objekte außerhalb des Sichtfelds können deshalb als Schattenwerfer fehlen. Auch transparente Flächen, Hologramme, Logos und einzelne Landepad-Markierungen können unvollständig erscheinen. Die Helligkeit eines Planeten kann verzögert reagieren.

## Was lässt sich einstellen?

![EDPT-Grafikmenü](HUD.png)

## Bedienung und gespeicherte Einstellungen

**Strg+F5** öffnet und schließt das Menü. Wähle mit **↑ / ↓** eine Zeile und ändere den Wert mit **← / →** oder **Enter**. Das Menü pausiert Elite nicht. Das Spiel kann dieselben Tasten ebenfalls auswerten. Bei Fokusverlust schließt sich das Menü.

**Strg+F6** funktioniert auch bei geschlossenem Menü. Ohne gespeicherte Wahl startet DX11. Die Einstellungen einschließlich der Rendererwahl (DX12=0 oder 1) speichert EDPT unter `%LOCALAPPDATA%\EDPT.ini` im Abschnitt `[Display]`. Bestehende Werte bleiben gültig. Für Ambient Occlusion bedeutet `CockpitAO=0` aus, `1` nur Cockpit und `2` Fullscreen. Ohne Schreibzugriff bleiben Änderungen nur für die Sitzung erhalten. Um die Standardwerte wiederherzustellen, beende das Spiel und lösche die EDPT.ini.

- **Strg+F6** wechselt zwischen der normalen DX11-Darstellung und EDPT. Das Spiel startet in DX11. Nach dem Wechsel zu EDPT gibt es keinen automatischen Rücksprung bei einem Fehler. Für den FSS-Scanner und erkannte Galaxie-, System- und Orrery-Karten verwendet EDPT vorübergehend DX11, auch aus den Carrier-Diensten. Beim Schließen gilt wieder die vorherige Auswahl. Beim Öffnen des linken oder rechten Cockpitmenüs bleibt DX12 aktiv, wenn du EDPT gewählt hast.
- **Ambient Occlusion** zeigt bei aktiven Statusbalken einen goldenen Balken für den Cockpit-Pass und zwei für Fullscreen.
- **Schattenstrahlen** bietet volle oder reduzierte Schattenabtastung. Sie ist anfangs aktiv. Zu Fuß übernimmt EDPT in diesem Modus für bestimmte Strahler die Beleuchtung von Elite. Das stabilisiert das Licht an den Hangarfenstern beim Blick nach oben und unten. Bei der Sonne nutzt sie im Grundmuster abhängig vom Bildpunkt zwei oder drei Proben statt fünf. Auch lange Leuchten werden sparsamer abgetastet. Beim Vergleich lohnt sich ein Blick auf schmale Schatten und weiche Übergänge.
- **Umgebungslicht** steuert die Umgebungsbeleuchtung samt Bodenanteil und zugehörigem Glanz. Es ist anfangs aktiv. Vergleiche die sonnenabgewandte Seite eines Gebäudes oder die Unterseite deines Schiffs.
- **Statusbalken** blendet die Anzeige oben links ein oder aus. Standardmäßig sind sie aus. Violett zeigt angewandte Kantenglättung. Grün bestätigt eine gültige EDPT-Ausgabe, Orange die reduzierte Schattenabtastung und Cyan das Umgebungslicht. Die Anzeige prüft die Vollständigkeit einzelner Objekte nicht.

- **Strg+F11** schreibt einen Fehlerbericht und startet bei aktiver EDPT-Ausgabe eine kurze GPU-Zeitmessung.

## Warum schwankt die Leistung?

Viele sichtbare Dreiecke verteuern den Aufbau der Suchstruktur. Viele große, sich überlagernde Lichtquellen erhöhen die Zahl der Sichtprüfungen. In einer Station können beide Kosten gleichzeitig hoch sein. Eine höhere Auflösung erhöht zusätzlich die Zahl der zu beleuchtenden Bildpunkte.

EDPT verwendet unveränderte Materialdaten erneut, wenn Texturansicht, Inhalt und Lage im Atlas übereinstimmen. Bei unsicherer Änderungserkennung berechnet es die Daten neu. Für die Geometrie gelten strengere Bedingungen. Erst wenn die Anzahl und alle geprüften Positionswerte in gleicher Reihenfolge exakt übereinstimmen, darf die vorhandene Suchstruktur wiederverwendet werden. Schon kleine Änderungen an der Kamera oder an einem Objekt können einen kompletten Neuaufbau auslösen.

**60 FPS in UHD sind ein Entwicklungsziel.** Die tatsächliche Bildrate hängt von Szene und Hardware ab. EDPT aktiviert weder DLSS noch Ray Reconstruction oder Frame Generation. Die Labortests mit einer GeForce RTX 5090 decken bestimmte aufgezeichnete Szenen ab. Die praktische Spielleistung auf deinem System kann davon abweichen.

## Geometriekapazität

Beim Start der DX12-Sitzung prüft EDPT das lokale Grafikspeicherbudget. Bei mindestens 16 GiB Budget und mindestens 10 GiB verbleibendem Spielraum erhöht EDPT die Kapazität von 16.777.216 auf 33.554.432 Vertices. Andernfalls bleibt die bisherige Grenze bestehen. Der Bericht mit Strg+F11 zeigt die gewählte Grenze unter `capacity`.

## Bekannte Einschränkungen und Hilfe

Bei einzelnen Kamerapositionen oder bei einer unvollständigen Bildfolge kann das Bild stehen bleiben. EDPT hält dann die Ausgabe zurück. **Drücke Strg+F6 im aktiven Spielfenster**, um manuell zur normalen Darstellung zurückzukehren. Falls der Start von EDPT fehlgeschlagen ist, kannst du nach dem Zurückschalten einen neuen Versuch starten. Bei Problemen bereits vor dem Hauptmenü hilft der Rückbau in der Installationsanleitung.

EDPT ist ein unabhängiges experimentelles Projekt. Elite Dangerous Odyssey und die Spieldaten sind separat erforderlich. Das Paket enthält den Renderer, die Dokumentation und die zugehörigen Lizenzhinweise.

## Fehler melden mit Strg+F11

Drücke **Strg+F11** einmal, während der Fehler sichtbar ist und das Spiel den Fokus hat. Halten erzeugt keine Serie. Suche neben EliteDangerous64.exe nach `EDPT-bug-JJJJMMTT-HHMMSS-mmm.log` (UTC). Falls dort kein Schreiben möglich ist, prüfe `%TEMP%`. Ohne Schreibrechte an beiden Orten entsteht keine Datei.

Bei aktiver EDPT-Ausgabe misst die Diagnose zusätzlich 160 Bilder. Die GPU-Zeiten stehen neben der Spiel-EXE in `EDPT-main061.tsv`, `EDPT-ao060.tsv` und `EDPT-fg063.tsv`. Die Messung kann ohne Schreibrechte oder bei einem vorzeitigen Spielende fehlen. Die Dateien bleiben lokal. Es gibt keinen automatischen Upload und keinen automatischen Crashdump. Die alte Testbezeichnung in der Kopfzeile des Fehlerberichts ist kein Versionsnachweis. Die Tastenerkennung bleibt aktiv. Bei einem stehenden Bild kann die Taste funktionieren, solange das Spiel die Bildausgabe noch aufruft. Nach einem Prozessabsturz oder bei vollständig blockiertem Renderthread ist kein nachträglicher Bericht möglich.

Der Bericht enthält je nach Verfügbarkeit Ausgabeformat, Auflösung, GPU-Kennung, Speicherbudget, Rendererwahl, Schalter und Gerätefehler. Bei aktiver DX12-Sitzung kommen Geometrie, Lichtquellen und Verarbeitungsstand hinzu. `state` bedeutet 0 wartend, 1 Geometrie, 2 beleuchtet, 3 Overlay oder 4 verworfen. `post` zeigt den Fortschritt der Nachbearbeitung. `reject` ist bei einem verworfenen Bild relevant. `aa` bezeichnet die Auswahl und `aaApplied` die tatsächliche Anwendung.

Prüfe den Inhalt vor der Weitergabe. Füge bei einem [GitHub-Issue](https://github.com/HaareistNase/EDPT/issues) den Bericht, GPU-Modell, Treiberversion, Spielversion, Fenstermodus und Schritte zum Nachstellen bei. Hilfreich sind Screenshots aus derselben Kameraposition und der Hinweis, ob Strg+F6 die Ausgabe wiederherstellt.

## Quellen und Entwicklung

Die DXGI- und D3D11-Integration basiert auf [EDPE von filispeen](https://github.com/filispeen/EDPE). EDPT ergänzt die Szenenerfassung, DXR-Beleuchtung und Bildausgabe. Siehe [Komponenten und Lizenzen](https://github.com/HaareistNase/EDPT/blob/v0.63/THIRD_PARTY_NOTICES.md) und [Build und Tests](https://github.com/HaareistNase/EDPT/blob/v0.63/BUILD.md).
