# EDPT – Pathtracing in Elite Dangerous Odyssey

## V165 – Stationsbeleuchtung und Bildqualität

EDPT erweitert [EDPE](https://github.com/filispeen/EDPE) und baut auf Vorarbeiten von [ED-UP](https://github.com/characterecho-sean/ed-unofficial-patch) auf. Siehe [Quellen und Lizenzen](THIRD_PARTY_NOTICES.md).

V163 zeigte im Spiel erstmals den Piloten zusammen mit beiden animierten Seitenanzeigen. V164 erhöht das dynamische Raster von 1920 × 1080 auf 2560 × 1440, nutzt die Umgebungsbeleuchtung auch für Metalle und überträgt die Eingabe nach Möglichkeit direkt zwischen D3D11 und D3D12. DLSS Ray Reconstruction rekonstruiert das Bild auf 3840 × 2160.

**V165 ist der nächste Live-Test.** Vier versetzte DXR-Durchläufe je dynamischem Frame, gefilterte Tiefen- und Materialwerte sowie die Lichtmessung aus V147 sollen feine Details und Beleuchtung im Stationsinneren verbessern. Die Lichtmessung verwendet nur die Änderung während des Lichtpasses. Der Renderer gruppiert sichtbare Strahler und prüft ihre Sichtbarkeit mit DXR. Der 4K-Rückweg läuft weiterhin über den Hauptspeicher.

33 starre Cockpit-Meshes und die aus sichtbaren Tiefen- und Materialdaten rekonstruierte Geometrie werden gemeinsam mit DXR abgefragt. Außerhalb des Sichtfelds fehlt dynamische Geometrie. An Fehlstellen und beim fernen Himmel bleibt die Spielausgabe sichtbar. Elite zeichnet das HUD und die Seitenanzeigen. Die erreichbare Bildrate und die schwarzen Seitenflächen müssen im Spiel geprüft werden.

[Bedienung und Rückwechsel](V165/README.md) · [Datenfluss und Tests](agentens.md)

Dieses Repository archiviert Quellcode und Testanleitungen. Für den Betrieb sind eine vorbereitete Windows-Umgebung, die eigene Spielinstallation und lokal erfasste Daten erforderlich. Ein frischer Klon enthält kein startfertiges Mod-Paket.

## Frühere Versionen V150 und V147

| | V150 – Live-Cockpit | V147 – Szenenaufnahme |
| --- | --- | --- |
| Geometrie | 33 bekannte starre Cockpit-Meshes des Testschiffs | Tiefenmesh der sichtbaren Szene und zugeordnete Geometrie |
| Ausgabe | 2560 × 1440, DLSS Ray Reconstruction auf 3840 × 2160 | Einzelbild bis 3840 × 2160, optional kurze native Vorschau |
| Außenwelt | Elite zeichnet Station, Himmel und Himmelskörper | HDR-Hintergrund aus dem Spiel vor dem ersten HUD-Draw |
| HUD | Elite zeichnet HUD und Hologramme nach dem Cockpit | Nativ im Spiel oder geschätzte Übertragung der aufgezeichneten HUD-Pässe für die externe Vorschau |
| Teststand | GPU, Compositor und Kamerawiedergabe geprüft | Sonne links und beleuchteter Planet rechts im Spielbild bestätigt. Die externe HUD-Korrektur wurde danach offline geprüft |

### V150 auf dem eingerichteten Testrechner

1. Elite vollständig beenden. Im Laufzeitordner `E:\KI\EDPT\DOT\V150` die Datei `LiveAktivieren.cmd` starten. Sie wechselt die lokale Spiel-DLL nach Prüfung der Hashwerte und der vorhandenen Sicherung.
2. `RayReconstruction.cmd` starten und auf „Bildkanal aktiv“ warten. `Kombi.cmd` und `Start.cmd` verwenden ebenfalls Ray Reconstruction mit integrierter Skalierung. `DLSS.cmd` startet Super Resolution ohne Ray Reconstruction.
3. Elite starten, angedockt im Cockpit einmal **F10** für die Kamera und anschließend **F11** für den Ersatz drücken. Im Konsolenfenster auf „ERSATZ AKTIV“ und ansteigende Bildzähler achten.
4. Zum Beenden zuerst **F11**, dann **F10** und im Konsolenfenster **Strg+C** drücken. Nach dem Beenden von Elite stellt `ZurueckZuV147.cmd` den Himmelstest wieder her. `ZurueckZuV144.cmd` führt zum älteren Spielmodul. `Original.cmd` verwendet die lokale V7.12-Sicherung.

Nur einen Worker gleichzeitig starten. Bei unerwarteten Prüfsummen den Wechsel abbrechen. Die [Bedienhinweise für V150](V150/README.txt) beschreiben den lokalen Aufbau.

### Was V150 bereits leistet

Die erkannten Cockpit-Draws einschließlich der Displayflächen werden bei aktiver Zuordnung unterdrückt. DXR-Treffer bestimmen die sichtbaren Flächen. Der Shader übernimmt Materialparameter aus der V147-Aufnahme, wenn Position, Tiefe und Normale passen. Für andere Flächen nutzt er die Mesh-Texturen. Die Beleuchtung kombiniert die aktuelle Sonnenrichtung mit gespeicherten Lichtprofilen und verfolgten Lichtpfaden.

Das Verfahren ist auf die bekannte Geometrie begrenzt. Bei einer fehlenden Zuordnung oder längerem Ausfall des Workers kann Elite das Originalcockpit wieder zeichnen. Seitliche Materialübergänge, die Animation kleiner Displays und die Abdeckung aller Draws müssen im Spiel geprüft werden. Der Sonnenradius für andere Systeme ist eine Schätzung.

### V147 für Aufnahmen

Mit aktivem V147-Spielmodul fordert `Aufnahme.cmd` nach acht Sekunden im Vordergrund eine neue Szene an. `Vorschau.cmd` zeigt die letzte Aufnahme in UHD, `Start.cmd` öffnet die interaktive Ansicht. `ImSpiel.cmd` ist für einen angedockten Test mit ruhiger Kamera vorgesehen. Die native Vorschau zeigt höchstens zwölf Sekunden lang ein Standbild mit aktuellem HUD. Esc beendet sie.

Die Rohdaten liegen unter `<Spielordner>\edpt-full-v140\<Aufnahme-ID>`. Unter `results\<Aufnahme-ID>\uhd` enthält `dxr.png` die berechnete Szene und `display.png` die externe HUD-Vorschau. Wiederholte Läufe können diese Dateien überschreiben.

## Prüfstand und Voraussetzungen

Auf der GeForce RTX 5090 liefen beide NGX-Modi. Der isolierte Live-Test beantwortete 24 von 24 aufgezeichneten Kamerapositionen. Der D3D11-Test prüfte die Reihenfolge von DXR und HUD und die Seitentests deckten Blickwinkel bis 55 Grad ab. Diese Ergebnisse belegen keine Bildrate im Spiel.

Benötigt werden Windows x64, eine DXR- und für den Live-Pfad DLSS-fähige GPU, Python mit NumPy, Pillow und Tkinter, Visual Studio 2022 mit C++-Werkzeugen, Windows SDK und DXC. Weitere Voraussetzungen und die ausgeschlossenen Daten stehen in [agentens.md](agentens.md).

## Herkunft und Lizenzen

EDPT basiert auf dem D3D11-Code von [Elite Dangerous Performance Enhanced (EDPE)](https://github.com/filispeen/EDPE). Ein besonderer Verweis gilt [ED Unofficial Patch (ED-UP)](https://github.com/characterecho-sean/ed-unofficial-patch) von characterecho-sean. Beide Projekte werden getrennt mit ihren jeweiligen Lizenztexten dokumentiert.

[Quellen, Lizenztexte und Zuordnung](THIRD_PARTY_NOTICES.md) enthalten auch die Hinweise zu NVIDIA DLSS/NGX, AMD FidelityFX und Dear ImGui. Für die eigenen EDPT-Erweiterungen ist in diesem Archiv keine zusätzliche Veröffentlichungslizenz festgelegt.
