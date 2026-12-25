# V202 – automatischer GPU-Vergleich auf Basis von V200

Die Spiel-DLL ist unverändert. V201 bleibt separat verfügbar. 4K-Mesh.cmd startet ohne Messung. 4K-Profil.cmd führt einmalig ab dem 80. aktiven Weltframe alle zwölf Weltframes eine Messrunde aus. Während der 14 Messrunden kann das Bild kurz stocken. Nur im stationären Hangar messen. Der normale Renderpfad läuft danach weiter. Die Diagnose ist optional.

Pro Runde werden auf demselben Gitter sieben DXR-Dispatches mit gleichen Eingaben gemessen. Referenz und sechs Ausschlüsse rotieren vorwärts und rückwärts. Die normale Ausgabe wird anschließend vollständig neu berechnet. Nur diese Ausgabe geht an DLSS. Der Referenzshader ist binär identisch mit V200.
Effekte202.csv enthält GPU-Zeitstempel in Millisekunden je Dispatch, Effekte202.txt die gepaarten Differenzen. Die Datei wird beim nächsten Profilstart ersetzt. Bei Bedarf erzeugt python -B effekte202.py Effekte202.csv den Bericht erneut. Live202.log und Timing202.csv enthalten während des Profils auch die Zusatzarbeit.
mediumOff entfernt die volumetrische Streuung und Abschwächung. aoOff entfernt Welt-AO und Kontaktverdeckung im Cockpit bei fortgeschriebenem Zufallszustand. shadowOff überspringt nur die Sichtbarkeitsstrahlen der Punkt- und Spotlichter. diffuseOff und reflectionOff lassen Pfade mit entsprechendem ersten Bounce entfallen. pathOff überspringt den gesamten indirekten Pfad. Die Kosten überschneiden sich. Die Werte sind keine FPS-Prognose.
Hangar202.csv verwendet die vorhandenen Hangar-Testdaten. Stresslicht202.csv kombiniert diese Geometrie mit einem anderen gespeicherten Lichtpaket aus V179 (Index 90, 171 Punkt- und 85 Spotlichter nach Auswahl). Das ist ein künstlicher Lastfall. In beiden Offline-Läufen begann die Messung nach zwei aktiven Weltframes.

Für den Bau diese Dateien in eine Arbeitskopie von V166 übernehmen und neural.cmd starten. V202 nutzt den Bildkanal und die DLL von V200.
