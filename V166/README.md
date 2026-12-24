# EDPT V166B – Beleuchtung aus V147 im Live-Renderer

## Vollbildausgabe V166B

Der Compositor schreibt alle Pixel vor dem nativen HUD. Trefferkennungen dienen der Diagnose. Die sechs Instrumenten-Draws liefern weiterhin Bilddaten. Eine zusätzliche RGB9E5-Ebene im 15360 × 1680 großen Transportpuffer enthält das HDR-Bild vor dem HUD. An Treffern der beiden Instrumentflächen wird dessen projizierte Strahldichte als Emission ausgewertet, auch bei Reflexionen. Die Quelle ist blickabhängig und kann Fremdlicht enthalten. Bei freien Primärstrahlen ohne gültige Tiefe dient sie als Umgebung. Das ist keine unabhängige Rekonstruktion des Himmels.

DLL und Worker verwenden gemeinsam EDPT166B. ZurueckZuV166.cmd wechselt bei beendetem Spiel auf die vorherige DLL. Dazu den alten Worker verwenden. Der D3D11-Test prüft die Farbübertragung synthetisch und die Ausgabe bei unterschiedlichen Trefferkennungen. Das Offline-Replay enthält keine animierten Anzeigen.

## Test im Spiel

1. Elite und den bisherigen Worker beenden. Im lokalen Paket V166B zuerst LiveAktivieren.cmd, danach RayReconstruction.cmd starten. Sobald der Bildkanal bereit ist, Elite starten.
2. Im Cockpit F10 und anschließend F11 drücken. Zum Vergleich mit F11 umschalten. An der Hangarrückwand die Lichtkegel, am Cockpitrahmen schwarze Flecken und an den Konsolen die Reflexionen prüfen. Nach unten und zur Seite schauen, um Pilot, Anzeigen und HUD zu kontrollieren.
3. Für den Rückwechsel Spiel und Worker beenden, ZurueckZuV165.cmd starten und den Worker aus V165 verwenden. Original.cmd stellt die geprüfte Sicherung wieder her.

## Licht und Bildaufbau

V166 liest die Instanzdaten für Punkt- und Spotlichter aus den Shader- und Vertexpuffern des Spiels. Die Verfahren aus V147 bestimmen Position, Farbe, Reichweite, Quellradius, Kegel und Ausrichtung. Die Zuordnung zu 32 × 18 Bildbereichen hält die Lampenlisten lokal. Schattenstrahlen testen die gemeinsame Geometrie aus 33 Cockpit-Meshes und dem dynamischen Tiefengitter.

Der gemessene Lichtzuwachs dient dem Abgleich der Leistung. Nach Abzug der geschätzten direkten Beleuchtung wird der Rest als richtungsabhängige Beleuchtung für zwei Entfernungsbereiche angepasst. Damit entfällt die pauschale Addition des halben Lichtpasses aus V165. Hinzu kommen bis zu 48 Emissionsgruppen, atmosphärische Einzelstreuung, zwölf Strahlen für die Umgebungsverdeckung des dynamischen Gitters und die Beleuchtung auf Folgepfaden. Eine ungültige Materialprobe mit leerer Diffus- und Spiegelkomponente überschreibt das Mesh-Material nicht mehr.

Elite zeichnet weiterhin das HUD und die Seiteninstrumente. Bis zu 16 Gruppen aus der Helligkeitsänderung beim vorherigen HUD-Pass beleuchten nahe Geometrie. Das kann bei schnellen Bewegungen um ein Bild nachlaufen. Der Pilot bleibt Teil der dynamischen Geometrie. Die 10-Meter-Grenze in der Testaufnahme gilt ausschließlich für das Replay.

## Grenzen und Diagnose

V166 überträgt die Beleuchtungsverfahren auf den Live-Pfad. Er unterscheidet sich von V147 durch das 2560 × 1440 große Szenengitter, vier versetzte DXR-Durchläufe, DLSS Quality mit Ray Reconstruction auf 4K, die kalibrierten Cockpit-Materialien und die Live-Sonne. Für die Lichtanpassung werden 320 × 180 Messpunkte verwendet. Das HUD wird mit 480 × 270 Messpunkten erfasst. Verdeckte oder außerhalb des Sichtfelds liegende dynamische Geometrie fehlt. Bei fehlender Geometrie kann der Hintergrund schwarz bleiben.

Live166.log enthält Punkte, Spots, HUD-Lichter und Proben. Die Zahlen hängen vom Ort ab. Welt 356 bezeichnet die GPU-Übergabe des Gitters, 352 den CPU-Rückfall und 0 einen Frame ohne Gitter. Für die Lichtberechnung wird zusätzlich eine CPU-Kopie gelesen. Der 4K-Rückweg läuft weiterhin über den Hauptspeicher. Die GPU-Zeit umfasst nur einen Teil der Gesamtdauer. Im Spielprotokoll edpt_compositor_v75.log auf V166 light=1 und panelDraws=6 achten.

## Lokale Tests

Die Quellversion benötigt dieselben lokalen Abhängigkeiten wie V165 und für den Decodervergleich V147. Zuerst python fixture166.py, dann neural.cmd, incremental.cmd und check.cmd ausführen. Die Fixture nutzt die lokale V140-Aufnahme 16544_37366_4556296. Danach python -B sync.py --test --scene hangar und python -B rollbacktest.py starten. Nach eigenem DLL-Bau den Hash in wechsel.py prüfen. Die lokale Vorschau zeigt das Replay vor dem nativen HUD und der finalen Farbwiedergabe. Die Git-Version enthält keine Aufnahmen, Spielressourcen oder kompilierten Dateien.
