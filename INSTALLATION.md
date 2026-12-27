# EDPT .001 installieren

## 1. Vor dem Download

Du brauchst Elite Dangerous Odyssey für Windows (64 Bit), eine DXR-fähige RTX-Grafikkarte für Ray Reconstruction und eine Ausgabe in 3840 × 2160 Pixeln. Stelle die Auflösung in Odyssey ein, solange das Spiel noch unverändert läuft. Beende danach das Spiel und den Launcher.

## 2. Die richtige Datei wählen

Öffne https://github.com/HaareistNase/EDPT/releases/tag/v0.001 und klicke unter **Assets** auf **EDPT-0.001-win64.zip**. Die beiden Downloads mit dem Namen „Source code“ sind für Entwickler.

Öffne den Download-Ordner. Klicke mit der rechten Maustaste auf die ZIP-Datei und wähle **Alle extrahieren**. Öffne den entpackten Ordner.

## 3. Den Spielordner finden

- **Steam** — Bibliothek öffnen, mit der rechten Maustaste auf Elite Dangerous klicken, **Verwalten → Lokale Dateien durchsuchen** wählen. Dann **Products** und darin **elite-dangerous-odyssey-64** öffnen.
- **Andere Installation** — Suche im Installationsordner nach **EliteDangerous64.exe**. Verwende den Ordner der Odyssey-Version.

Die richtige Datei heißt **EliteDangerous64.exe**. Falls du nur den Launcher siehst, bist du noch im falschen Ordner. Kopiere keine DLL in einen Windows-Systemordner. Wenn Endungen fehlen, aktiviere im Explorer unter **Ansicht → Anzeigen → Dateinamenerweiterungen**.

## 4. Sichern und kopieren

Gibt es dort schon eine **dxgi.dll** oder **nvngx_dlssd.dll**? Lege einen Sicherungsordner außerhalb des Spiels an und verschiebe die vorhandenen gleichnamigen Dateien dorthin. Andere Grafikmods können denselben Dateinamen verwenden. Teste EDPT zunächst einzeln.

Kopiere die beiden DLLs aus dem entpackten Archiv direkt in den Ordner der Spiel-EXE. So sollen die drei Dateien nebeneinander liegen.

    Products
    └── elite-dangerous-odyssey-64
        ├── EliteDangerous64.exe    (bereits vorhanden)
        ├── dxgi.dll                (aus dem ZIP)
        └── nvngx_dlssd.dll         (aus dem ZIP)

Achte auf das zweite **d** in **dlssd**. Die frühere Testversion mit **nvngx_dlss.dll** und **EDPT.ini** wird nicht mehr benötigt. Falls du diese Dateien selbst für EDPT installiert hast, kannst du sie in den Sicherungsordner legen. Fremde Dateien bleiben unangetastet.

## 5. Prüfen

Starte das Spiel wie gewohnt und wähle Odyssey. Warte, bis du im Cockpit sitzt. Drücke bei aktivem Spielfenster **Strg + F6** zum Vergleich. Erneutes Drücken schaltet zurück.

Öffne **EDPT-RR.log** neben der EXE und prüfe das Änderungsdatum. Der folgende Eintrag bestätigt, dass Ray Reconstruction in dieser Sitzung gestartet ist.

    Ray Reconstruction active 3840x2160 -> 3840x2160

Beide Auflösungen sind gleich. Es gibt keinen Schalter für Upscaling. Ohne verfügbare Rekonstruktion bleibt der Renderer bei nativem 4K.

## Wenn etwas schiefgeht

- **Kein Unterschied** — Prüfe die Auflösung, die gewählte Spielversion und den Zielordner. Die DLLs dürfen nicht in einem zusätzlichen Unterordner liegen. Vergleiche im Cockpit, da Ladebildschirme und einzelne Szenen im Originalrenderer bleiben können.
- **Kein aktuelles Protokoll** — Kontrolliere den Dateinamen und ob das Spiel in diesem Ordner schreiben kann. Ein altes Protokoll bestätigt keinen aktuellen Start.
- **Fehlende MSVCP140.dll oder VCRUNTIME140.dll** — Installiere das Microsoft Visual C++ Redistributable x64 von https://aka.ms/vs/17/release/vc_redist.x64.exe und versuche es erneut.
- **Absturz oder schwarzes Bild** — Beende das Spiel, führe die Deinstallation unten aus und prüfe zuerst, ob das unveränderte Spiel startet.

## Deinstallation

Beende Spiel und Launcher. Entferne nur die beiden von dir installierten EDPT-Dateien **dxgi.dll** und **nvngx_dlssd.dll**. Das von EDPT erzeugte Protokoll **EDPT-RR.log** kannst du ebenfalls löschen. Kopiere deine gesicherten Originaldateien zurück. Starte Odyssey erneut.
