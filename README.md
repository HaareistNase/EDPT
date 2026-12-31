# EDPT v0.3 · Licht und Schatten für Elite Dangerous Odyssey

**EDPT ist ein experimenteller Hybridrenderer für Windows x64.** Er nutzt die Szene, die Elite gerade für deine Kamera vorbereitet, und berechnet die Beleuchtung vieler Oberflächen auf der Grafikkarte neu. Dazu kombiniert er die DirectX-11-Ausgabe des Spiels mit DirectX 12 und hardwarebeschleunigtem Raytracing (DXR). Du kannst im laufenden Spiel mit **Strg+F6** zwischen der normalen Darstellung und EDPT wechseln.

## Installation von EDPT v0.3 (Path78)

Du brauchst Elite Dangerous Odyssey auf einem Windows-PC (64 Bit), eine Grafikkarte mit DXR und Shader Model 6.5 sowie einen aktuellen Grafiktreiber.

1. Lade [EDPT-0.3-win64.zip](https://github.com/HaareistNase/EDPT/releases/download/v0.3/EDPT-0.3-win64.zip) und die [SHA-256-Prüfsumme](https://github.com/HaareistNase/EDPT/releases/download/v0.3/EDPT-0.3-win64.zip.sha256) herunter. Die automatisch erzeugten GitHub-Archive „Source code“ enthalten nur den Quellcode.
2. Prüfe im Downloadordner mit PowerShell `Get-FileHash .\EDPT-0.3-win64.zip -Algorithm SHA256`. Vergleiche den Wert mit der Prüfsummendatei. Entpacke das ZIP bei Übereinstimmung.
3. Beende Elite und den Launcher. Öffne in der Steam-Bibliothek per Rechtsklick auf Elite Dangerous **Verwalten → Lokale Dateien durchsuchen**. Wechsle dort zu `Products\elite-dangerous-odyssey-64`. Bei anderen Installationen suche den Odyssey-Ordner mit `EliteDangerous64.exe`.
4. Sichere eine vorhandene `dxgi.dll` außerhalb des Spielordners. Kläre zuerst, zu welchem Mod sie gehört. Mehrere DXGI-Mods können denselben Dateinamen belegen.
5. Kopiere **nur `dxgi.dll` direkt neben `EliteDangerous64.exe`**. Der Launcher-Ordner und Windows-Systemverzeichnisse sind dafür ungeeignet.

Beispiel für eine Steam-Bibliothek auf Laufwerk D

```text
D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\dxgi.dll
```

SHA-256 der entpackten `dxgi.dll`

```text
8f1bc845a18d06a1e29078e2ed6e805baa558f947511367c1b8104a9f207b081
```

**Erster Start** — Starte Odyssey wie gewohnt. Das Spiel beginnt in DX11. Drücke im aktiven Spielfenster **Strg+F6** für EDPT. Mit **Strg+F9** schaltest du die Statusanzeige um. Für einen direkten Vergleich lass die Kamera am Landepad stehen und drücke erneut **Strg+F6**. Der Wechsel zurück zu DX11 erfolgt ausschließlich manuell.

**Deinstallation** — Schließe Spiel und Launcher, entferne die EDPT-Datei `dxgi.dll` aus dem oben genannten Ordner und lege gegebenenfalls deine Sicherung unter ihrem ursprünglichen Namen zurück.

## Was sieht man davon?

Stell dir vor, du stehst auf einem Landepad. Über dem Schiff hängt eine lange Leuchte. Zwischen der Leuchte und dem Boden verläuft ein Stahlträger. EDPT prüft von einem Punkt auf dem Boden aus, welche Teile der Leuchte der Träger verdeckt. Wenn nur ein Teil sichtbar ist, bekommt die Stelle entsprechend weniger Licht. Auf rauem Beton verteilt sich das Licht anders als auf einer lackierten Metallplatte. Blickst du aus einem anderen Winkel darauf, verändert sich der Glanz.

Ob das im Spiel gelingt, hängt davon ab, ob EDPT den Träger, die Leuchte und das Material der Fläche tatsächlich erfasst hat. Fehlt der Träger, kann Licht durchscheinen. Fehlt die Materialzuordnung, kann eine Fläche fast schwarz bleiben. Das erklärt auch, warum zwei Stationen mit ähnlicher Architektur unterschiedlich aussehen können.

## Was passiert bei jedem Bild?

1. **Die Szene erfassen.** Beim Start lädt das Spiel die lokale `dxgi.dll`. Sie beobachtet die DirectX-11-Zeichenbefehle und erkennt unterstützte Renderdurchgänge an ihren Shadern und gebundenen Ressourcen. So erhält EDPT unter anderem Dreiecke, Texturen, Materialparameter und Lichtdaten. Das Spiel liefert außerdem Zwischenbilder, in denen beispielsweise Oberflächenrichtungen, Glanz und Eigenleuchten stehen.
2. **Geometrie und Material zusammenführen.** EDPT rekonstruiert Dreieckspositionen relativ zur Kamera. Es ordnet den Dreiecken Texturkoordinaten und Materialdaten zu. Dazu gehören Grundfarbe, Rauheit, Reflexionsstärke und unterstützte Auflagen wie aufgemalte Markierungen. Eine große gemeinsame Textur, der Materialatlas, macht diese Daten für die Strahlberechnung zugänglich.
3. **Treffer suchen.** DirectX 12 baut eine räumliche Suchstruktur aus den erfassten Dreiecken auf. Damit kann die GPU große Teile der Szene bei einer Strahlanfrage überspringen. Für einen Bildpunkt mit einer zu berechnenden Oberfläche verfolgt EDPT einen Strahl von der Kamera in die Szene. An schwierigen Kanten versucht es bei Bedarf weitere, leicht versetzte Richtungen. Aus dem Treffer bestimmt es die Stelle auf der Oberfläche und liest das passende Material.
4. **Direktes Licht berechnen.** Der Shader wertet Sonnenlicht und unterstützte lokale Lichtquellen aus. Er berücksichtigt Abstand, Ausrichtung, Blickwinkel und Material. Für die Sonne sowie geeignete Spot- und Flächenleuchten prüft er mit Schattenstrahlen, ob Geometrie im Weg liegt. Lange Leuchten können an mehreren Stellen abgetastet werden. Eigenleuchtende Flächen wie Anzeigen behalten einen eigenen Helligkeitsbeitrag.
5. **Umgebungslicht ergänzen.** EDPT liest räumlich verteilte Lichtproben aus und mischt benachbarte Werte. Dadurch können auch Flächen im Schatten Licht und Farbe aus ihrer Umgebung erhalten. Auf Planeten schätzt EDPT zusätzlich aus sichtbaren Geländestichproben eine mittlere Bodenfarbe und Bodenrichtung. Daraus berechnet es, wie viel Sonnenlicht der Boden auf andere Flächen zurückwerfen könnte. Rauheit und Blickwinkel beeinflussen auch den Glanzanteil.
6. **Das Bild zusammensetzen.** EDPT verwendet für Himmel und erkannte Planetenbereiche die entsprechenden Bildschichten von Elite. Es kann Beiträge von Scheinwerfern, Lichtkegeln und Linseneffekten übernehmen. Das neu beleuchtete HDR-Zwischenbild geht über gemeinsam genutzte GPU-Ressourcen an die Ausgabekette des Spiels zurück. Cockpitanzeigen, Menüs und die abschließende Bildverarbeitung bleiben mit Elite verbunden. HDR bezeichnet hier das interne Helligkeitsformat. Ein HDR-Monitor ist dafür nicht erforderlich.

## Wie weit reicht das Raytracing?

EDPT kombiniert echte Strahltests für Oberflächen und Schatten mit vereinfachten Verfahren für indirektes Licht. **Es berechnet keine vollständigen Lichtwege mit beliebig vielen Reflexionen.** Der Glanzanteil kann die Umgebung oder den Boden farblich andeuten. Ein detailgetreues Spiegelbild eines vorbeifliegenden Schiffs entsteht dadurch nicht.

Elite bestimmt weiterhin, welche Objekte es zum Zeichnen einreicht. EDPT kennt nur den erfassten Teil der Szene. Ausgeblendete Objekte außerhalb des Sichtfelds können deshalb als Schattenwerfer fehlen. Auch transparente Flächen, Hologramme, Logos und einzelne Landepad-Markierungen können unvollständig erscheinen. Die Helligkeit eines Planeten kann verzögert reagieren.

## Was lässt sich einstellen?

- **Strg+F6** wechselt zwischen der normalen DX11-Darstellung und EDPT. Das Spiel startet in DX11. Nach dem Wechsel zu EDPT gibt es keinen automatischen Rücksprung bei einem Fehler.
- **Strg+F8** schaltet die reduzierte Schattenabtastung. Sie ist anfangs aktiv. Bei der Sonne nutzt sie im Grundmuster abhängig vom Bildpunkt zwei oder drei Proben statt fünf. Auch lange Leuchten werden sparsamer abgetastet. Beim Vergleich lohnt sich ein Blick auf schmale Schatten und weiche Übergänge.
- **Strg+F10** schaltet das Umgebungslicht samt Bodenanteil und zugehörigem Glanz. Es ist anfangs aktiv. Vergleiche die sonnenabgewandte Seite eines Gebäudes oder die Unterseite deines Schiffs.
- **Strg+F9** blendet die Statusbalken oben links ein oder aus. Grün bestätigt eine gültige EDPT-Ausgabe, Orange die reduzierte Schattenabtastung und Cyan das Umgebungslicht. Die Anzeige prüft die Vollständigkeit einzelner Objekte nicht.

## Warum schwankt die Leistung?

Viele sichtbare Dreiecke verteuern den Aufbau der Suchstruktur. Viele große, sich überlagernde Lichtquellen erhöhen die Zahl der Sichtprüfungen. In einer Station können beide Kosten gleichzeitig hoch sein. Eine höhere Auflösung erhöht zusätzlich die Zahl der zu beleuchtenden Bildpunkte.

EDPT verwendet unveränderte Materialdaten erneut, wenn Texturansicht, Inhalt und Lage im Atlas übereinstimmen. Bei unsicherer Änderungserkennung berechnet es die Daten neu. Für die Geometrie gelten strengere Bedingungen. Erst wenn die Anzahl und alle geprüften Positionswerte in gleicher Reihenfolge exakt übereinstimmen, darf die vorhandene Suchstruktur wiederverwendet werden. Schon kleine Änderungen an der Kamera oder an einem Objekt können einen kompletten Neuaufbau auslösen.

**60 FPS in UHD sind ein Entwicklungsziel.** Die tatsächliche Bildrate hängt von Szene und Hardware ab. EDPT aktiviert weder DLSS noch Ray Reconstruction oder Frame Generation. Die Labortests mit einer GeForce RTX 5090 decken bestimmte aufgezeichnete Szenen ab. Die praktische Spielleistung auf deinem System kann davon abweichen.

## Bekannte Einschränkungen und Hilfe

Bei einzelnen Kamerapositionen, beim Öffnen von Karten oder bei einer unvollständigen Bildfolge kann das Bild stehen bleiben. EDPT hält dann die Ausgabe zurück. **Drücke Strg+F6 im aktiven Spielfenster**, um manuell zur normalen Darstellung zurückzukehren. Falls der Start von EDPT fehlgeschlagen ist, kannst du nach dem Zurückschalten einen neuen Versuch starten. Bei Problemen bereits vor dem Hauptmenü hilft der Rückbau in der Installationsanleitung.

EDPT ist ein unabhängiges experimentelles Projekt. Elite Dangerous Odyssey und die Spieldaten sind separat erforderlich. Das Paket enthält den Renderer, die Dokumentation und die zugehörigen Lizenzhinweise.


## Dokumentation und Quellen

[Bedienung und Messungen](https://github.com/HaareistNase/EDPT/blob/v0.3/INSTALLATION.md) · [Testbericht](https://github.com/HaareistNase/EDPT/blob/v0.3/TESTS.md) · [Selbst bauen](https://github.com/HaareistNase/EDPT/blob/v0.3/BUILD.md) · [Quellcode](https://github.com/HaareistNase/EDPT/tree/v0.3)

Die DXGI- und D3D11-Integration basiert auf [EDPE von filispeen](https://github.com/filispeen/EDPE). Weitere Komponenten, Änderungen und Lizenzen stehen in den [Quellen und Lizenzhinweisen](https://github.com/HaareistNase/EDPT/blob/v0.3/THIRD_PARTY_NOTICES.md).
