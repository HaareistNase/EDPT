# EDPT v0.1 · Path49

**Experimenteller DX12-Renderer für Elite Dangerous Odyssey unter Windows x64.** EDPT erfasst die vom Spiel eingereichte Geometrie, berechnet Beleuchtung mit DXR und gibt das HDR-Bild an Elite zurück. Elite zeichnet die nachfolgenden Projektionen, Anzeigen, Menüs und die originale Bloom- und Tonemapping-Kette.

[Windows-Paket laden](https://github.com/HaareistNase/EDPT/releases/download/v0.1/EDPT-0.1-win64.zip) · [Installation und Rückbau](INSTALLATION.md) · [Build und Tests](BUILD.md) · [Lizenzen](THIRD_PARTY_NOTICES.md)

## Schnellstart

Nach der Installation im Cockpit **Strg+F6** drücken. Der grüne Balken links oben zeigt eine bestätigte DX12-Ausgabe. **Strg+F7** schaltet anschließend NVIDIA DLSS Super Resolution im Modus Quality ein oder aus.

| Taste | Funktion |
|---|---|
| Strg+F6 | Originales DX11 ↔ EDPT DX12 |
| Strg+F7 | Native Auflösung ↔ DLSS Quality im DX12-Pfad |
| Strg+F9 | Grünen Kontrollbalken ein- und ausblenden |

Das Spiel startet in DX11. DLSS ist beim Start aus. Die Auflösung wird über die Grafikoptionen des Spiels gewechselt. Ein Größenwechsel baut die Renderziele neu auf und verwirft die zeitliche Historie. DLSS verwendet die von NGX empfohlene interne Auflösung. Der HUD-Durchgang folgt auf die Rekonstruktion. Die grüne Anzeige allein bestätigt nur DX12. Der DLSS-Status steht in EDPT-DLSS.log.

## Stand der Testversion

- Path48 wurde im Spiel mit HUD, Cockpitdisplays und Stationsmenüs getestet.
- Path49 erweitert die Übergabe für Landepad-Projektionen und für erkannte Planetenoberflächen ohne Wolkenpass. Dazu kommen variable Auflösung und optionales DLSS Quality.
- Die GPU-Tests prüfen die HDR-Übertragung und die NGX-Ausführung separat. Ein vollständiger Flugtest dieser Version steht aus.
- Schwarze Flächen auf Carrier-Landepads, unvollständige Hologramme, späte Helligkeitswechsel bei Planeten und zeitweise übersprungene Frames bleiben Prüfpunkte. Bei schnellen Bewegungen können temporale Artefakte auftreten. Bewegungsvektoren stehen nur für eindeutig wiedererkannte Geometrie zur Verfügung.
- Erfasst wird die von Elite eingereichte Geometrie. Unsichtbare oder vom Spiel ausgeblendete Objekte können bei Beleuchtung und Schatten fehlen. Der DX12-Pfad benötigt viel Grafikspeicher.

Unabhängiges Testprojekt. Spiel und Spieldaten sind separat erforderlich.
