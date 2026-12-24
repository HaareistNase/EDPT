# EDPT – Übergabe für die Weiterentwicklung

[Projektübersicht und Bedienung](readme.md) · [Quellen und Lizenzen](THIRD_PARTY_NOTICES.md)

## Aktueller Stand

V150 ist der nächste Live-Test. Der letzte bestätigte aktive Stand beim Erstellen des Archivs war das V147-Himmelstestmodul. Das Paket V150 wurde separat unter `E:\KI\EDPT\DOT\V150` abgelegt. Vor dem ersten Test den tatsächlichen DLL-Hash prüfen. Die Live-Aktivierung und die Rückkehr zu V147 wurden bislang nur an Dateikopien getestet.

- V110 als früheren Cockpit-Renderer und V144/V146 als funktionierende Standbild-Kombination erhalten. V145 war instabil. Diese älteren Pakete bleiben lokal.
- Der Nutzer möchte echte DXR-Treffer, Originalmaterialien und natives HUD. Keine Überblendung des fertigen Spielbilds oder erfundene Details.
- V147 ist die Referenz für Material-, Sonnen- und Himmelsdaten. V150 nutzt einen eigenen Live-Pfad. Keine gleichzeitige Aktivierung beider Module.
- Der erste In-Game-Test steht aus. Die Messwerte aus dem Replay gelten für den isolierten Test. Keine Aussage über die Bildrate des Spiels daraus ableiten.

## Nächster Test

1. Vor dem Wechsel Elite beenden. Im vorbereiteten V150-Laufzeitpaket `LiveAktivieren.cmd` und dann `RayReconstruction.cmd` starten. Bei abweichenden Hashwerten Ursache klären. Die Sicherung `dxgi.dll.EDPT712.bak` gehört zu V7.12.
2. Im angedockten Testschiff F10 und F11 verwenden. `Live150.log` auf beantwortete Anfragen, angewendete Bilder und unterdrückte Draws prüfen. Bei vollständigem Satz sind 198 Aufrufe für die 33 bekannten Meshes zu erwarten.
3. Mittlere Konsole, dunkle Bereiche darunter, Gitter, Bodenmarkierungen, seitliche Displays und HUD prüfen. Kopfbewegungen bis 55 Grad, Wechsel von Station zu Weltraum und Richtung zum Stern vergleichen. Insbesondere auf Doppelkonturen, alte Flächen und Geisterbilder achten.
4. Bei Problemen F11 ausschalten. Log, Module, Kamera und Szene dokumentieren. Elite beenden und mit `ZurueckZuV147.cmd` zurückwechseln. Keine Prüfsummenprüfung umgehen.

## V150 – Datenfluss und Tests

| Dateien | Aufgabe |
| --- | --- |
| `src/edpt_live_camera_v74.h`, `src/edpt_compositor_v74.h`, `src/sync100.h` | Kameradaten, Zuordnung der starren Meshes, Unterdrückung und Ausgabe vor dem HUD |
| `sync.py`, `run.py`, `worker.py`, `sunshine.py` | Bildkanal, Geometriearchiv, Beleuchtungsprofile und Sonnenrichtung |
| `atlas.py` | Erstellt `material150.bin` aus der Aufnahme `18364_22187_1804484` und dem zugehörigen V147-Bericht |
| `neural.cpp`, `neural.h`, `neural.hlsl`, `lighting.hlsli` | DXR-Pfade, Bewegung, Tiefe, Normalen, Rauheit, diffuse und spekulare Materialdaten für NGX |
| `wechsel.py` | Prüft Spielprozess, Zielmodul, aktiven Stand und Sicherung vor dem Wechsel |

Der Materialatlas enthält pro Pixel Material, Farbe, Reflexionsparameter und Tiefe. Der Shader projiziert lokale Strahltreffer in die Referenzkamera und prüft Position, Normalen und Tiefe. Fehlende Zuordnungen verwenden die archivierten Texturen. Die Sonne misst in der Referenzaufnahme rund 4,15 Grad Winkelradius. Live wird der Radius aus der Referenz und der aktuellen Beleuchtungsstärke geschätzt.

Die folgenden Befehle setzen die lokale Entwicklungsumgebung und Testdaten voraus. Builds können neue Binärdateien mit anderen Hashwerten erzeugen. Das Spiel vor einem Modulwechsel schließen.

```powershell
Set-Location V150
.\check.cmd
python -B test_ai.py
python -B test_ai.py sr
python -B paneltest.py
python -B sync.py --test --scene space
```

Der Compositor-Test prüfte die Deckung der Panel-Flächen und die HUD-Reihenfolge. Der IPC-Test mit `verify/poses.bin` beantwortete 24 von 24 Posen. RR und SR initialisierten auf der RTX 5090 mit 2560 × 1440 Eingabe und 3840 × 2160 Ausgabe. `check.cmd` baut auch den Replay-Client.

## V147 – Aufnahme und Referenz

Die Aufnahme `18364_22187_1804484` enthält den vom Nutzer bestätigten Himmel mit Sonne und Planet. Das externe HUD verlor ursprünglich die Abdunklung unter den Instrumenten. Der korrigierte Pfad in `channels.py` schätzt Lichtdurchlass und Emission in Draw-Reihenfolge. Das zugrunde liegende DXR-Bild blieb beim 4K-Vergleich pixelgleich. Der native Pfad verwendet die Spiel-Draws.

- `src/full120.h` liest den HDR-Hintergrund vor dem ersten HUD-Draw. `sky.raw` enthält nur den Bereich mit umgekehrter Tiefe von 0 bis unter 2,5 × 10⁻⁷. Die Tiefenformate 20 und 40 sowie Farbformat 26 werden unterstützt.
- `0.raw` bis `4.raw` speichern Rauheit/Normalen, diffuse Farbe, spekulare Farbe, Emission und Tiefe. `energy0.diff` enthält Lichtdifferenzen. `hud*.delta` und `holo*.delta` enthalten nur geänderte Pixel. Alte Aufnahmen ohne `sky.raw` liefern keinen vollständigen Himmel.
- `catalog.py`, `localmesh.py` und `placement.py` rekonstruieren die Szene. `scene.py` übergibt die Daten an `scene.cpp` und `scene.hlsl`. `sun.py` passt eine Kugel an die Tiefenwerte des Sterns an. `native.py` und `src/native144.h` übergeben ein UHD-Standbild vor dem HUD.
- `fixture.cmd` und `test.cmd` sind isolierte D3D11-Tests. `compare147.py`, `solarcheck.py`, `hdrcheck.py` und `hudtest.py` benötigen konkrete lokale Aufnahmen. `hdrcheck.py` rekonstruiert für ältere Datensätze nur bekannte HDR-Pixel. Schwarze Lücken dort sind kein Vollbildtest.

## Quellarchiv und lokale Abhängigkeiten

Das GitHub-Repository enthält die EDPT-Änderungen und die für V147 und V150 verwendeten Komponenten. Es ist kein vollständiger Spiegel des Arbeitsrechners. Für die Weiterentwicklung die lokalen Originalverzeichnisse erhalten.

1. Als Basis dient [EDPE e8702e4](https://github.com/filispeen/EDPE/tree/e8702e40c3f505cb09f6f29fa1f650aa2172634d). Der lokale Folgecommit `f861e6cf2a97b30db4049f3c2b7937d4cd7e7809` ergänzte den Census und die Streamline-Bedingung. Das Archiv enthält die geänderten Dateien und `streamline-guard.patch`. Je Zielstand die EDPT-Dateien aus dessen `src` über eine eigene EDPE-Arbeitskopie legen. Unveränderte Header, die DEF-Datei und das EDPE-Buildsystem kommen aus der Basis. Die Versionsordner getrennt halten.
2. Für den DLL-Bau werden EDPE-Objekte, EDPE_CORE, EDPE_IMGUI, Windows SDK und die externen ImGui- und FidelityFX-Bibliotheken benötigt. Die lokalen Skripte `V150/incremental.cmd`, `V147/capture.cmd` und `objects97.rsp` setzen bestehende Builds unter `E:\KI\EDPT\EDPE\build`, `V110build` bzw. `V121build` voraus. Vor einem Neuaufbau Pfade prüfen und das modifizierte D3D11-Proxy-Objekt mitbauen.
3. `V147/build.cmd` baut die DXR-Worker. `V150/neural.cmd` benötigt das separat installierte NVIDIA DLSS SDK unter `NVIDIA_DLSS` neben V150. Die zugehörigen NGX-Laufzeit-DLLs werden lokal benötigt. Nach einem eigenen Build die Hashwerte in `wechsel.py` mit den geprüften Artefakten abgleichen.
4. `EDPT_DOT` verweist standardmäßig auf `E:\KI\EDPT\DOT`. Die Python-Hilfen unter `geometry` und `scene` gehören in die entsprechende DOT-Struktur. `run.py` benötigt unter anderem `geometry/simulation`, den benachbarten SHARED-Texturcache, ältere Routing- und Tangentenarchive sowie pro Profil die lokalen fill-, lights- und probe-Dateien. `EDPT91_REFS` legt den Ordner der Referenzbilder für die Kalibrierung fest.
5. Die Git-Auswahl schließt Spiel-DLLs, SDKs, Aufnahmen, Kamera-Replays, Mesh- und Texturarchive, Lichtprofile, Buildprodukte und Protokolle aus. Die Original-Lizenztexte bleiben unter `licenses` erhalten. Vor jedem Push die vorgemerkten Dateien kontrollieren.
