# EDPT v0.25 · Path72

[EDPT auf GitHub](https://github.com/HaareistNase/EDPT) ist ein experimenteller Renderer für Elite Dangerous Odyssey auf Windows x64. Er erfasst Szenendaten aus DX11, berechnet Beleuchtung mit DX12 und DXR und gibt das HDR-Bild an das Spiel zurück. Elite und seine Spieldaten sind separat erforderlich.

[Installation und Tasten](INSTALLATION.md) · [Messverfahren und Ergebnisse](TESTS.md) · [Build](BUILD.md) · [Quellen und Lizenzen](THIRD_PARTY_NOTICES.md)

[Windows x64 herunterladen](https://github.com/HaareistNase/EDPT/releases/download/v0.25/EDPT-0.25-win64.zip) · [SHA-256](https://github.com/HaareistNase/EDPT/releases/download/v0.25/EDPT-0.25-win64.zip.sha256)

Path72 erreichte bei Gens Depot in der Außenansicht (3840 × 2160, randloses Fenster) 46,90 FPS gegenüber 46,14 FPS mit Path70. Die langsamste der 270 gewerteten Path72-Frametimes lag bei 23,32 ms. Alle zwölf HDR-Vergleiche waren pixelgleich. Das Ziel von 60 FPS bleibt offen.

## Änderungen seit v0.2

- Schaltbares Umgebungslicht und reduzierte Schattenstrahlen sind standardmäßig aktiv. Beide Einstellungen lassen sich unabhängig vergleichen.
- Die Geometrieverarbeitung bündelt Arbeit und nutzt drei Puffersätze. Path70 verbessert die Vollbildausgabe. Karten können vorübergehend zur DX11-Ausgabe wechseln.
- Path72 prüft beim Konvertieren der Geometrie die XYZ-Bitmuster aller Dreiecksecken in ihrer Reihenfolge. Nur bei gleicher Anzahl und vollständig übereinstimmenden Positionen können Positionskopie und Aufbau der Beschleunigungsstrukturen BLAS und TLAS entfallen. Material- und Lichtdaten werden weiter aktualisiert. Der Worker zeichnet den Neuaufbau sofort auf. Nur wenn die aktuelle GPU-Fence bereits erreicht ist und der nicht blockierende Lesezugriff gelingt, darf die Liste ersetzt werden. Bei GPU-Rückstand entfällt der Vergleich. Bei nicht verfügbarem Ergebnis pausiert er 63 Frames, bei Abweichung 31. Gruppen von 4096 Dreiecken melden Änderungen getrennt. Unveränderte Dreiecke sparen Positionsschreibzugriffe im Vergleichsshader. Die AS bleibt gemeinsam, daher erfordert jede Änderung einen vollständigen Neuaufbau. Ohne geeignete Vergleichsfunktion läuft der reguläre Aufbau.
- Die Materialauswertung wählt die benötigten Atlaszugriffe je nach Aufrufer und vereinfacht das Umschlagen der UV-Koordinaten im häufigen Fall. Die Zahl der Strahlen pro Lichtmodus, die Abtastung und die Renderauflösung bleiben gegenüber Path70 erhalten.
- Strg+F11 vergleicht Path70 und Path72 innerhalb einer Sitzung. Damit entfällt der Wechsel des Landepads durch einen Neustart.

## Grenzen

60 FPS in UHD sind das Entwicklungsziel. Die Kosten hängen von Szene, Bewegung und Hardware ab. Die Statusanzeige bestätigt die Ausgabe, nicht die Vollständigkeit der Szene. Carrier-Logos, Landeflächen und Hologramme können fehlen oder schwarz wirken. Planetenhelligkeit kann verzögert reagieren. Fehlende Geometrie kann Schatten beeinflussen. Bei einzelnen Kamerapositionen wurde ein stehendes Bild gemeldet. In diesem Fall mit Strg+F6 zu DX11 zurückkehren. Die Ursache ist noch offen.
