# Path78 im Vergleich mit Path77

Getestet auf einer GeForce RTX 5090 mit 3840 × 2160 Pixeln. Path78 übernimmt Dots Prüfung auf exakt wirkungslose Lichtbeiträge. Die Geometrie, der AS-Aufbau und die Anzahl der Proben für wirksame Lichtbeiträge bleiben unverändert. Der separate Refit-Versuch hat die Bildprüfung nicht bestanden.

## Integrierter A/B-Test

Jede der zwölf aufgezeichneten Szenen lief mit fester und wechselnder Draw-Liste. Für den Wechsel entfiel in fünf von sechs Testframes jeder 23. Draw mit variierendem Startpunkt. Der sechste Frame stellte die vollständige Szene wieder her. Diese Änderungen sind auf die Testdaten beschränkt. Beide Pfade bekamen dieselbe Folge. Der Test erzwang einen vollständigen AS-Aufbau und verwendete eine synthetische Bodenprobe, reduzierten Schattenmodus und Umgebungslicht. Jeder Lauf umfasst 600 Frames in drei ABBA-Zyklen. Nach fünf Aufwärmframes pro Block bleiben je 270 Frames pro Variante. Die Tabelle zeigt die Mediane der paarweisen Einsparungen in ms. Negative Werte bedeuten Mehrkosten.

| Szenen | Kürzere mittlere Framezeit | Framezeit | Strahlzeit | P95 | P99 |
|---|---:|---:|---:|---:|---:|
| Fest | 8 von 12 | 0,047 | 0,038 | 0,004 | 0,237 |
| Wechselnd | 11 von 12 | 0,088 | 0,060 | 0,161 | 0,278 |
| Gesamt | 19 von 24 | 0,077 | 0,053 | 0,138 | 0,237 |

Der erste Versuch mit extern geladenem Shader ergab im Median 0,050 ms Zeitgewinn über 24 Vergleiche. Beide Langserien zusammen umfassen 28.800 Frames. Die Messung gilt für den Replay-Abschnitt ohne vollständige Spielsimulation und Bildausgabe. Eine pauschale FPS-Prognose für Elite lässt sich daraus nicht ableiten.

### Einzelwerte der integrierten Messung

Jede Zelle zeigt die mittlere Framezeit in ms. Die Setnummer entspricht dem nullbasierten Szenenindex über drei Sätze mit je vier Aufnahmen.

| Szene | Fest Path77 | Fest Path78 | Wechselnd Path77 | Wechselnd Path78 |
|---|---:|---:|---:|---:|
| 0 | 8,542 | 8,411 | 10,150 | 9,953 |
| 1 | 10,570 | 10,508 | 11,925 | 11,899 |
| 2 | 11,042 | 10,950 | 12,957 | 12,872 |
| 3 | 7,156 | 7,145 | 9,017 | 8,978 |
| 4 | 6,829 | 6,853 | 7,148 | 7,058 |
| 5 | 9,290 | 9,298 | 10,313 | 10,174 |
| 6 | 17,759 | 17,728 | 19,995 | 19,875 |
| 7 | 19,829 | 19,638 | 21,948 | 21,696 |
| 8 | 14,809 | 14,446 | 16,025 | 15,854 |
| 9 | 23,755 | 23,803 | 24,481 | 24,412 |
| 10 | 15,055 | 14,742 | 16,535 | 16,560 |
| 11 | 12,972 | 13,128 | 15,819 | 15,799 |

## Bildprüfung

Die einzelnen Shader wurden separat und anschließend über die in Path78 integrierte Auswahl getestet. Zwölf Szenen, vier Lichtmodi und zwei Bodenvarianten ergeben 96 Kombinationen. Pro Serie wurden 13 Messpaare je Kombination gegen das jeweilige Referenzbild geprüft. Bei allen 2.496 gemessenen Kandidatenbildern stimmten die gepackten HDR-Pixel exakt überein. Das ist eine Stichprobe. Die Prüfsummen der beiden eingebetteten Shader stimmen mit dem Path77-Original und dem separat getesteten Kandidaten überein.

Die GPU-Tests liefen in 1366 × 768, Full HD, WQHD, 3440 × 1440 und UHD. Zusätzlich wurden Materialversionen, Schreibzugriffe, UV-Zuordnung und manuelle Moduswechsel geprüft. Ein Live-Test in Elite steht aus.

## Warum der Refit entfällt

Für den ersten Satz wurden Positionen in ausgewählten Vertexgruppen verändert, bei gleicher Dreiecksanzahl und Reihenfolge. Der erste Refit verkürzte den GPU-Abschnitt im Median um rund 2,00 ms, wich aber in allen 32 Kombinationen vom passenden Neuaufbau ab. Schon der erste updatefähige Aufbau veränderte bis zu 2.471 Pixel. Der Test endete nach dem ersten Satz. Die DLL enthält keinen Refit.

## Messung im Spiel

Nach manueller Wahl von DX12 mit Strg+F6 startet Strg+F11 einen Vergleich im selben Spiel. Die Dateien EDPT-pipeline78.tsv und EDPT-gpu78.tsv liegen neben der EXE. Beide Varianten verwenden den Materialcache von Path77. Die zwölf HDR-Paare pro Spieltest vergleichen AS-Pfade innerhalb der jeweiligen Variante. Der direkte Pixelvergleich zwischen den Shaderversionen erfolgte im Labor.

    python analyze.py "D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64"

Bei einer Review-Meldung die genannten Ursachen prüfen. Wechselnde Last und Ausreißer können den kleinen gemessenen Unterschied überdecken.
