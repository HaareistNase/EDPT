# EDPT V166C – Beleuchtung aus V147 im Live-Renderer

## V166C – Hintergrund und dynamische Oberflächen

Oben links zeigt ein Balken den Bildstatus. Grün bedeutet frische Ausgabe mit übermitteltem Szenengitter, Violett frische Ausgabe ohne Gitter und Orange ein gehaltenes Bild. Ohne Balken ist bei eingeschalteter Anzeige das Spielbild aktiv. Strg+F9 schaltet den Balken bei aktivem Renderer um.

Jede gültige Tiefenprobe mit Material erhält zwei DXR-Dreiecke. Nachbarflächen teilen sich Eckpositionen bei ähnlicher Tiefe. An Konturen bleiben die Flächen getrennt. Damit können Pilot und Schiffe im sichtbaren Ausschnitt Schatten werfen und in Reflexionen erscheinen. Verdeckte Rückseiten, transparente Effekte und Objekte ohne geeignete Pufferdaten sind nicht vollständig rekonstruierbar. Bewegungsvektoren berücksichtigen die Kamera, aber keine unabhängige Objektbewegung.

Freie Sichtstrahlen und sekundäre Strahlen nutzen den richtungsabhängigen HDR-Hintergrund. Außerhalb des Blickfelds greift die Umgebungsprobe. Die Himmelshistorie verwendet Kamerarotation ohne Parallaxe. Im Replay werden zusätzlich eine grüne Fläche und ein blauer Hintergrund an zwei Positionen geprüft. Diese synthetische Probe ersetzt keinen Live-Test.

## Vollbildausgabe

Der Compositor schreibt alle Pixel vor dem nativen HUD. Trefferkennungen dienen der Diagnose. Die sechs Instrumenten-Draws liefern weiterhin Bilddaten. Eine zusätzliche RGB9E5-Ebene im 15360 × 1680 großen Transportpuffer enthält das HDR-Bild vor dem HUD. An Treffern der beiden Instrumentflächen wird dessen projizierte Strahldichte als Emission ausgewertet, auch bei Reflexionen. Die Quelle ist blickabhängig und kann Fremdlicht enthalten. Bei freien Primärstrahlen ohne gültige Tiefe dient sie als Umgebung. Das ist keine unabhängige Rekonstruktion des Himmels.

DLL und Worker verwenden gemeinsam EDPT166B. ZurueckZuV166B.cmd wechselt bei beendetem Spiel auf die vorherige DLL. Dazu den alten Worker verwenden. Der D3D11-Test prüft die Farbübertragung synthetisch und die Ausgabe bei unterschiedlichen Trefferkennungen. Das Offline-Replay enthält keine animierten Anzeigen.

## Test im Spiel

1. Elite und den bisherigen Worker beenden. Im lokalen Paket V166C zuerst LiveAktivieren.cmd, danach RayReconstruction.cmd starten. Sobald der Bildkanal bereit ist, Elite starten.
2. Im Cockpit F10 und anschließend F11 drücken. Zum Vergleich mit F11 umschalten. An der Hangarrückwand die Lichtkegel, am Cockpitrahmen schwarze Flecken und an den Konsolen die Reflexionen prüfen. Nach unten und zur Seite schauen, um Pilot, Anzeigen und HUD zu kontrollieren.
3. Für den Rückwechsel Spiel und Worker beenden, ZurueckZuV165.cmd starten und den Worker aus V165 verwenden. Original.cmd stellt die geprüfte Sicherung wieder her.

## Licht und Bildaufbau

V166 liest die Instanzdaten für Punkt- und Spotlichter aus den Shader- und Vertexpuffern des Spiels. Die Verfahren aus V147 bestimmen Position, Farbe, Reichweite, Quellradius, Kegel und Ausrichtung. Die Zuordnung zu 32 × 18 Bildbereichen hält die Lampenlisten lokal. Schattenstrahlen testen die gemeinsame Geometrie aus 33 Cockpit-Meshes und dem dynamischen Tiefengitter.

Der gemessene Lichtzuwachs dient dem Abgleich der Leistung. Nach Abzug der geschätzten direkten Beleuchtung wird der Rest als richtungsabhängige Beleuchtung für zwei Entfernungsbereiche angepasst. Damit entfällt die pauschale Addition des halben Lichtpasses aus V165. Hinzu kommen bis zu 48 Emissionsgruppen, atmosphärische Einzelstreuung, zwölf Strahlen für die Umgebungsverdeckung des dynamischen Gitters und die Beleuchtung auf Folgepfaden. Eine ungültige Materialprobe mit leerer Diffus- und Spiegelkomponente überschreibt das Mesh-Material nicht mehr.

Elite zeichnet weiterhin das HUD und die Seiteninstrumente. Bis zu 16 Gruppen aus der Helligkeitsänderung beim vorherigen HUD-Pass beleuchten nahe Geometrie. Das kann bei schnellen Bewegungen um ein Bild nachlaufen. Der Pilot bleibt Teil der dynamischen Geometrie. Die 10-Meter-Grenze in der Testaufnahme gilt ausschließlich für das Replay.

## Grenzen und Diagnose

V166 überträgt die Beleuchtungsverfahren auf den Live-Pfad. Er unterscheidet sich von V147 durch das 2560 × 1440 große Szenengitter, vier versetzte DXR-Durchläufe, DLSS Quality mit Ray Reconstruction auf 4K, die kalibrierten Cockpit-Materialien und die Live-Sonne. Für die Lichtanpassung werden 320 × 180 Messpunkte verwendet. Das HUD wird mit 480 × 270 Messpunkten erfasst. Verdeckte oder außerhalb des Sichtfelds liegende dynamische Geometrie fehlt. Bei fehlender Geometrie kann der Hintergrund schwarz bleiben.

Live166.log enthält Punkte, Spots, HUD-Lichter und Proben. Die Zahlen hängen vom Ort ab. Welt 356 bezeichnet die GPU-Übergabe des Gitters, 352 den CPU-Rückfall und 0 einen Frame ohne Gitter. Für die Lichtberechnung wird zusätzlich eine CPU-Kopie gelesen. Der 4K-Rückweg läuft weiterhin über den Hauptspeicher. Die GPU-Zeit umfasst nur einen Teil der Gesamtdauer. Im Spielprotokoll edpt_compositor_v75.log auf V166 light=1 und panelDraws=6 achten.

## V166C – schnellerer Worker

predict166.cmd erzeugt predict166.dll für den Worker. Die DLL berechnet die erwarteten Lichtbeiträge und findet leuchtende Oberflächen. Auflösung, Lichtlisten, Jitter, Schattenstrahlen, vier Durchgänge und Ray Reconstruction bleiben unverändert. Ohne DLL oder mit EDPT_REFERENCE_LIGHTS=1 wird der Python-Pfad verwendet. Für einen direkten Vergleich nach check.cmd den Befehl python -B compare166.py ausführen. Beim Replay werden die 4K-Ausgaben mit Gitter vor dem nativen HUD als FrameSHA protokolliert.

Live166.log enthält Mittelwerte pro Berichtsintervall. Licht ist die CPU-Aufbereitung. Renderaufruf enthält die GPU-Zeit und die Rückgabe des Bildes. Worker umfasst beides sowie die Vorbereitung der Kamera. Der Zeitbedarf des Spiels vor der Anfrage und nach der Antwort kommt hinzu.

## Lokale Tests

Die Quellversion benötigt dieselben lokalen Abhängigkeiten wie V165 und für den Decodervergleich V147. Zuerst python fixture166.py, dann neural.cmd, incremental.cmd und check.cmd ausführen. Die Fixture nutzt die lokale V140-Aufnahme 16544_37366_4556296. Danach python -B sync.py --test --scene hangar und python -B rollbacktest.py starten. Nach eigenem DLL-Bau den Hash in wechsel.py prüfen. Die lokale Vorschau zeigt das Replay vor dem nativen HUD und der finalen Farbwiedergabe. Die Git-Version enthält keine Aufnahmen, Spielressourcen oder kompilierten Dateien.

Der Worker bindet dxgi.lib direkt aus dem Windows SDK ein. Die Proxy-Importbibliothek heißt edpt_proxy166c.lib. Vor der Auslieferung im Paketordner python -B sync.py --check --scene hangar ausführen. Der Worker muss ohne EDPT166.testbin starten.
