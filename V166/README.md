# EDPT V204

V204 verwendet die unveränderte DLL aus V203. Bei aktivierter V203 den alten Worker beenden und 4K-Mesh.cmd aus V204 starten. Bei älteren Installationen Elite zuerst schließen und LiveAktivieren.cmd ausführen. Im Cockpit F10 und F11 verwenden. Für den Rückwechsel zu V203 genügt der bisherige Worker. Der normale Start deaktiviert das Effektprofil. 4K-Profil.cmd ist nur für Diagnosen.

## Rendering

4K-Gitter und Materialdaten, 2560 × 1440 Strahlverfolgung, DLSS Ray Reconstruction auf 3840 × 2160. Die neuen Optionen gelten im GPU-Lichtpfad. Die Kamera und die aktuelle Geometrie bleiben für den sichtbaren Treffer maßgeblich.

- DI nutzt ein zeitliches Reservoir für primäre Welttreffer mit mehr als sechs Kandidaten. Der vorherige Gewinner wird bei passender Tiefe und Normale als eigener Kandidat neu ausgewertet. Sechs geschichtete Stichproben decken die übrige Liste ab. Eine aktuelle Sichtprüfung entscheidet. Die vorhandene erfasste Stationsbeleuchtung behält Vorrang. Das ist eine eigene Variante ohne räumliche Wiederverwendung dieser Punkt- und Spotlichter.
- CB wechselt 8×8-Gruppen für indirektes Licht der Außenwelt ab vier Metern ab. Maximal ein Bild alte Werte einschließlich Reflexionsdistanz sind zugelassen. Bei Kamerabewegung, geänderter Beleuchtung oder unpassender Oberfläche werden die Pfade neu verfolgt.
- SLICES erstellt neun Tiefenlisten auf der GPU für Kacheln bis 256 Lichter. Größere Listen werden vollständig durchlaufen.
- ASYNC startet unabhängige Punkt- und Spotlichtvorhersagen parallel zu weiteren CPU-Arbeiten. Die Reihenfolge der Belichtungsanpassung und die Synchronisation der aktuellen Bildübergabe bleiben erhalten.
- BUDGET erlaubt bis zu vier Bounces im Cockpit und zwei bei primären Welttreffern jenseits von zehn Metern. Sekundäre Cockpittreffer mit langen Listen verwenden zwei gewichtete Lichtauswahlen. Die direkte Cockpitbeleuchtung behält ihre vollständigen Sichttests.

## Messung

Ergebnisse204.csv enthält Millisekunden als Median der letzten 19 von 24 Frames. Die feste Testgeometrie mit 1.501.178 Zellen und das separate Lichtpaket aus V179 mit 2.700 Quellen bilden einen Belastungstest. Die Messung liefert keine Live-FPS. Die Läufe erfolgten nacheinander und unterliegen Schwankungen.

Im normalen Replay sank die Worker-Zeit von 66,05 auf 44,26 ms. Beim Vergleich mit exakter Geometrieprüfung und geleertem Lichtcache sank sie von 68,55 auf 49,13 ms. Eine Wiederholung der Kombination ergab 55,62 ms. Die exakten Trefferkennungen im letzten Bild stimmten bei beiden Prüfungen mit V203 überein. Bei den schnellen, aus der jitternden Primäransicht abgeleiteten Kennungen gab es Abweichungen. Die Farben unterscheiden sich. Flimmern und Lichtlecks sind im Spiel zu prüfen. Der Bewegungstest erkannte das Testobjekt auf beiden Seiten korrekt.

Die Testwerkzeuge liegen im Entwicklungsordner. bench204.cmd kompiliert den festen Client. benchmark204.py benötigt die lokalen Testdaten unter verify, lamps204.bin mit dem archivierten Lichtpaket sowie eine Kopie der V203-Runtime unter reference mit dem messfähigen sync.py und eigenen verify-Daten. compare204.py vergleicht jeweils das letzte Bild. cpu204.py prüft die Lichtpakete separat.
