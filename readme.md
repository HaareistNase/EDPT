# EDPT – Pathtracing in Elite Dangerous Odyssey

## V168 – Schatten und GPU-Messung

EDPT erweitert [EDPE](https://github.com/filispeen/EDPE) und baut auf Vorarbeiten von [ED-UP](https://github.com/characterecho-sean/ed-unofficial-patch) auf. Siehe [Quellen und Lizenzen](THIRD_PARTY_NOTICES.md).

**V168 ist der aktuelle Live-Test.** Der Worker nutzt die Spiel-DLL von V167 und beendet Schattenabfragen bei festgestellter Verdeckung frühzeitig. Der Renderer liest die Punkt- und Spotlichter des Spiels, berechnet ihre Abschattung mit DXR und passt die indirekte Beleuchtung an die verbleibende gemessene Lichtenergie an. Die Lichtmessung ersetzt die pauschale Aufhellung aus V165. Für nahe Flächen wird der Lichtbeitrag des zuletzt gezeichneten HUD berücksichtigt.

Die Verfahren aus V147 laufen mit dem dynamischen Tiefengitter, vier versetzten DXR-Durchläufen und DLSS Ray Reconstruction von 2560 × 1440 auf 3840 × 2160. Die 4K-Ausgabe bleibt als gemeinsame D3D12/D3D11-Textur auf der GPU. Die Lichtanpassung verarbeitet Eingangsdaten auf der CPU parallel zum GPU-Aufbau des Szenengitters. Bildqualität hat hier Vorrang vor Bildrate.

33 starre Cockpit-Meshes und die aus sichtbaren Tiefen- und Materialdaten rekonstruierte Geometrie werden gemeinsam mit DXR abgefragt. Außerhalb des Sichtfelds fehlt dynamische Geometrie. V168 schreibt das gesamte Bild vor dem nativen HUD. Die Instrumente nutzen projizierte HDR-Emission und freie Strahlen ohne Tiefe den Hintergrund aus dem Spiel. Die Animation ist im Spiel zu prüfen. Die erreichbare Bildrate und die schwarzen Seitenflächen müssen im Spiel geprüft werden.

[Bedienung und Rückwechsel](V166/README.md) · [Datenfluss und Tests](agentens.md)

Dieses Repository archiviert Quellcode und Testanleitungen. Für den Betrieb sind eine vorbereitete Windows-Umgebung, die eigene Spielinstallation und lokal erfasste Daten erforderlich. Ein frischer Klon enthält kein startfertiges Mod-Paket.

## Versionsübersicht

| Version | Verwendung |
| --- | --- |
| [V166](V166/README.md) | 457 Punktlichter und 98 Spots in der Testaufnahme gegen V147 geprüft. 24 von 24 Replay-Posen auf einer RTX 5090. Live-Prüfung steht aus. |
| [V165](V165/README.md) | Letzter im Spiel getesteter Stand. Rückwechsel über ZurueckZuV165.cmd im lokalen V166-Paket. |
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
