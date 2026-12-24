# EDPT – Pathtracing in Elite Dangerous Odyssey

## V165 – Stationsbeleuchtung und Bildqualität

EDPT erweitert [EDPE](https://github.com/filispeen/EDPE) und baut auf Vorarbeiten von [ED-UP](https://github.com/characterecho-sean/ed-unofficial-patch) auf. Siehe [Quellen und Lizenzen](THIRD_PARTY_NOTICES.md).

V163 zeigte im Spiel erstmals den Piloten zusammen mit beiden animierten Seitenanzeigen. V164 erhöht das dynamische Raster von 1920 × 1080 auf 2560 × 1440, nutzt die Umgebungsbeleuchtung auch für Metalle und überträgt die Eingabe nach Möglichkeit direkt zwischen D3D11 und D3D12. DLSS Ray Reconstruction rekonstruiert das Bild auf 3840 × 2160.

**V165 ist der nächste Live-Test.** Vier versetzte DXR-Durchläufe je dynamischem Frame, gefilterte Tiefen- und Materialwerte sowie die Lichtmessung aus V147 sollen feine Details und Beleuchtung im Stationsinneren verbessern. Die Lichtmessung verwendet nur die Änderung während des Lichtpasses. Der Renderer gruppiert sichtbare Strahler und prüft ihre Sichtbarkeit mit DXR. Der 4K-Rückweg läuft weiterhin über den Hauptspeicher.

33 starre Cockpit-Meshes und die aus sichtbaren Tiefen- und Materialdaten rekonstruierte Geometrie werden gemeinsam mit DXR abgefragt. Außerhalb des Sichtfelds fehlt dynamische Geometrie. An Fehlstellen und beim fernen Himmel bleibt die Spielausgabe sichtbar. Elite zeichnet das HUD und die Seitenanzeigen. Die erreichbare Bildrate und die schwarzen Seitenflächen müssen im Spiel geprüft werden.

[Bedienung und Rückwechsel](V165/README.md) · [Datenfluss und Tests](agentens.md)

Dieses Repository archiviert Quellcode und Testanleitungen. Für den Betrieb sind eine vorbereitete Windows-Umgebung, die eigene Spielinstallation und lokal erfasste Daten erforderlich. Ein frischer Klon enthält kein startfertiges Mod-Paket.

## Versionsübersicht

| Version | Verwendung |
| --- | --- |
| [V165](V165/README.md) | Aktueller Qualitätstest. 24 von 24 Posen im isolierten Stations-Replay auf einer RTX 5090. Live-Prüfung steht aus. |
| [V164](V164/README.md) | Im Spiel mit GPU-Eingang getestet. Rückwechsel über ZurueckZuV164.cmd im lokalen V165-Paket. |
| [V147](V147/) | Externer Renderer als Referenz für Licht, Atmosphäre und Materialien. |

Der frühere Cockpit-Renderer [V150](https://github.com/HaareistNase/EDPT/tree/ef2256fbd6358b6b77bbe3d8ab97f34ac65a863e/V150) ist über die Versionsgeschichte abrufbar.

### V147 für Aufnahmen

Mit aktivem V147-Spielmodul fordert `Aufnahme.cmd` nach acht Sekunden im Vordergrund eine neue Szene an. `Vorschau.cmd` zeigt die letzte Aufnahme in UHD, `Start.cmd` öffnet die interaktive Ansicht. `ImSpiel.cmd` ist für einen angedockten Test mit ruhiger Kamera vorgesehen. Die native Vorschau zeigt höchstens zwölf Sekunden lang ein Standbild mit aktuellem HUD. Esc beendet sie.

Die Rohdaten liegen unter `<Spielordner>\edpt-full-v140\<Aufnahme-ID>`. Unter `results\<Aufnahme-ID>\uhd` enthält `dxr.png` die berechnete Szene und `display.png` die externe HUD-Vorschau. Wiederholte Läufe können diese Dateien überschreiben.

## Prüfstand und Voraussetzungen

Auf der GeForce RTX 5090 liefen beide NGX-Modi. Der isolierte Live-Test beantwortete 24 von 24 aufgezeichneten Kamerapositionen. Der D3D11-Test prüfte die Reihenfolge von DXR und HUD und die Seitentests deckten Blickwinkel bis 55 Grad ab. Diese Ergebnisse belegen keine Bildrate im Spiel.

Benötigt werden Windows x64, eine DXR- und für den Live-Pfad DLSS-fähige GPU, Python mit NumPy, Pillow und Tkinter, Visual Studio 2022 mit C++-Werkzeugen, Windows SDK und DXC. Weitere Voraussetzungen und die ausgeschlossenen Daten stehen in [agentens.md](agentens.md).

## Herkunft und Lizenzen

EDPT basiert auf dem D3D11-Code von [Elite Dangerous Performance Enhanced (EDPE)](https://github.com/filispeen/EDPE). Ein besonderer Verweis gilt [ED Unofficial Patch (ED-UP)](https://github.com/characterecho-sean/ed-unofficial-patch) von characterecho-sean. Beide Projekte werden getrennt mit ihren jeweiligen Lizenztexten dokumentiert.

[Quellen, Lizenztexte und Zuordnung](THIRD_PARTY_NOTICES.md) enthalten auch die Hinweise zu NVIDIA DLSS/NGX, AMD FidelityFX und Dear ImGui. Für die eigenen EDPT-Erweiterungen ist in diesem Archiv keine zusätzliche Veröffentlichungslizenz festgelegt.
