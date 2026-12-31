# Path72 gegenüber Path70

## Spieltest

Für eine weitere Messung in UHD-Vollbild (3840 × 2160) an einer Bodenstation angedockt in die Außenansicht wechseln. In DX12 mit beiden Lichtoptionen aktiv kurz stabilisieren lassen. Einmal Strg+F11 drücken. Während der 600 Frames Kamera, Optionen und Fenster unverändert lassen. Für einen separaten Bewegungstest die Kamera gleichmäßig bewegen und die Last pro Block prüfen.

A ist der integrierte Path70-Pfad, B ist Path72. Drei ABBA-Zyklen mit je vier Blöcken à 50 Frames ergeben nach fünf Aufwärmframes pro Block 270 Messframes je Variante. Zwölf HDR-Paarprüfungen vergleichen die Ausgabe vor HUD und Nachbearbeitung. Sie decken keine zeitlichen Artefakte zwischen den Stichproben ab.

EDPT-pipeline72.tsv und EDPT-gpu72.tsv liegen im Spielverzeichnis. Beide zusammen sichern. Optional mit Python 3 aus dem entpackten Paket auswerten.

    python analyze.py "D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64"

Die GPU-Zeilen werden über qpc zugeordnet. Auf vollständige Blöcke, unveränderte Auflösung und Lichtmodi, 12 Bildpaare ohne Pixeldifferenz und vergleichbare Szenenlast achten. Über 5 % Unterschied bei Draws, Vertices, Lichtquellen oder Texeln pro Zyklus lösen eine Warnung aus. as_reused zeigt die tatsächliche Wiederverwendung. AS- und Strahlzeiten sind Teile des GPU-Ablaufs und dürfen nicht zur gesamten Framezeit addiert werden.

## Path72 im Labor

Alle fünf Auflösungen bestanden den HDR-Transfer, den Positionsvergleich und den Test der alternativen Befehlsliste. Zwei synthetische ABBA-Läufe (UHD und 1366 x 768) bestanden je 600 Frames und 12 Bildvergleiche.

12 archivierte UHD-Ansichten in zwei Lichtmodi, je einmal ABBA. Alle 48 Paare waren im HDR-Puffer bitgleich. Keine AS-Wiederverwendung. Im Median sank die Dauer des gemessenen Rendererabschnitts um 0,19 ms mit reduzierten und 0,33 ms mit vollen Schattenstrahlen. Das sind keine Spiel-Frametimes.

## Bewertung

analyze.py meldet P95- und P99-Anstiege über 5 Prozent und gleichzeitig über 1 ms, zusätzliche Frames über 33,33 oder 50 ms sowie periodische Spitzen. Beim alten Path71-Lauf erkannte der Regressionstest alle 33 Acht-Frame-Abstände innerhalb der Testabschnitte.

## Gens Depot · UHD im randlosen Fenster

Path72 erreichte bei Gens Depot in der Außenansicht (3840 × 2160, randloses Fenster) 46,90 FPS gegenüber 46,14 FPS mit Path70. Die langsamste der 270 gewerteten Path72-Frametimes lag bei 23,32 ms. Alle zwölf HDR-Vergleiche waren pixelgleich. Das Ziel von 60 FPS bleibt offen.

| Messwert | Path70 | Path72 |
|---|---:|---:|
| Mittlere Framezeit | 21,67 ms | 21,32 ms |
| P95 | 22,50 ms | 22,16 ms |
| P99 | 23,15 ms | 22,85 ms |
| Maximum | 24,43 ms | 23,32 ms |
| Frames über 33,33 ms | 0 | 0 |
| AS-Aufbau | 4,095 ms | 4,104 ms |
| Strahlverarbeitung | 6,799 ms | 6,438 ms |

600 gültige Frames, 270 pro Variante nach Aufwärmphase. Path72 lag in allen drei ABBA-Zyklen vorne. Der FPS-Gewinn von 1,64 % in dieser Szene ging mit kürzerer Strahlverarbeitung einher. Die AS wurde in 0 von 270 gewerteten Path72-Frames wiederverwendet. Der frühere Path71-Test fand an einer anderen Station im Vollbild statt. Ein direkter Leistungsvergleich gegenüber Path71 lässt sich daraus nicht ableiten.
