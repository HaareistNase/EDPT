# EDPT V16.4 – höhere Außenauflösung

Elite und den bisherigen Worker beenden. LiveAktivieren.cmd starten, dann RayReconstruction.cmd und Elite. Im Cockpit F10 und F11 verwenden. Angedockt mit Blick auf eine Station beginnen. F11 schaltet den Ersatz aus.

Live164.log zeigt den Transportweg. Welt 356 bedeutet GPU-Übergabe, 352 den CPU-Rückfall und 0 kein dynamisches Gitter. DXR-Gitterpixel ist eine Schätzung aus jedem 31. Pixel und enthält auch den Piloten. Die GPU-Zeit erfasst nur einen Teil des Bildaufbaus.

Der Worker verwendet das G-Buffer-Raster 2560 × 1440 aus dem letzten passenden Pufferstand vor dem Zielwechsel, 33 statische Cockpit-BLAS und eine dynamische BLAS. Dreiecke mit Tiefensprüngen ab 8 Prozent und Entfernungen über 100 km entlang der Blickachse werden verworfen. Die native Szene bleibt an Fehlstellen, bei fernem Himmel und für das spätere HUD sichtbar. Verdeckte oder außerhalb des Blickfelds liegende Außenflächen sind nicht verfügbar. Bewegungsvektoren berücksichtigen die Kamera, keine Objektbewegungen. Die Beleuchtung der Außenflächen ist vorläufig.

Der isolierte Test verwendet ältere Stationsdaten aus V121 und getrennt aufgezeichnete Kameraposen. Für diese Aufnahme wurden Tiefen unter 10 m entfernt, um das damals mitgezeichnete Cockpit auszuschließen. Diese Nahgrenze gilt nur im Test. Das Vorschau-PNG zeigt die Ausgabe vor HUD und Tonemapping des Spiels.

Für die Rückkehr Elite und Worker beenden, ZurueckZuV152.cmd starten und den Worker aus V152 verwenden. V152 verwendet das Modul aus V150. Die Versionsordner beibehalten.

V16.4 lässt die Originalanimationen der beiden Seiteninstrumente auf den markierten Displayflächen sichtbar. Die vorangehenden sechs Draws mit 408 Indizes bleiben erhalten. Bei einem vollständigen Durchlauf sind 192 unterdrückte Draws zu erwarten. Das Spielprotokoll edpt_compositor_v75.log enthält zusätzlich die Anzahl der Erfassungsversuche und Display-Draws.

V16.4 protokolliert Stichproben der DXR-Außenflächen vor der HDR-Ausgabe. Schwarz zählt RGB 0, Dunkel zählt maximal 8 von 255. Fehlende Materialdaten führen zum Ausschluss der betroffenen Dreiecke.

Die Eingabe umfasst 2560 × 1440 Punkte mit je 24 Byte. Die gemeinsame GPU-Textur transportiert sechs 32-Bit-Wörter je Punkt. Ein einzelnes zurückgelesenes Texel synchronisiert den Transfer. Der 4K-Rückweg läuft weiterhin über den Hauptspeicher. Die Beleuchtung nutzt die Umgebungsprobe auch für spiegelnde Materialien und lokale Lichtquellen für nahe Gittertreffer.

Für den Rückweg bei geschlossenem Spiel und beendetem Worker ZurueckZuV163.cmd ausführen und den Worker aus V163 starten. Original.cmd stellt das gesicherte Original wieder her.
