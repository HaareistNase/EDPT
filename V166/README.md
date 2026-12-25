# EDPT V185 - Deckender Zielmarker

Bisherigen Worker beenden und V185/RR-1x.cmd starten. Vier Bounces, 2560 x 1440 intern, 3840 x 2160 Ausgabe. Keine neue Spiel-DLL. Rueckweg ueber V184/RR-1x.cmd.

V184 mischte die HDR-Farbe vor RR abhaengig vom Hintergrund ein. V185 erkennt schmale orange Linien im HDR-Puffer auf dem Himmel oder entfernten Gittertreffern. Ein Bit pro Sample in einem uint bei [60*A,64*A) markiert erkannte Striche. Die 4K-Ausgabe ersetzt dort nach RR alle drei Farbkanaele. Es gibt keinen eigenen Alpha-Kanal fuer Zielmarker. Schwache Teile koennen fehlen und schmale orange Leuchten koennen miterfasst werden. Die gelben Stationszeichen behalten den V184-Pfad.

Nach check.cmd mit EDPT_MARKER185=1 und EDPT_WORLD_PASSES=1 den Hangarreplay ueber sync.py --test --scene hangar ausfuehren. Der Testclient prueft zwei Helligkeiten einer synthetischen Linie auf RGB 235/179/11 nach dem GPU-Rueckweg. 16 Weltframes bestanden mit der Lampenaufzeichnung 0/1 aus V179. Der echte Zielring bleibt live zu pruefen.

Live184.log enthaelt 116 aktive Intervalle mit zwei Bounces. Median Worker im All 32,6 ms, in Stationsnaehe 38,25 ms, angedockt 40,8 ms. Kein direkter Vergleich mit vier Bounces in diesem Log.

## Archiv V184 - Pfadtiefe, Sichtbarkeit und Lichtproben

Worker beenden und V184/RR-1x-2B.cmd fuer maximal zwei Bounces starten. RR-1x.cmd behaelt vier. Keine neue Spiel-DLL. Live184.log trennt Samples und Bounces. Rueckweg ueber V183/RR-1x.cmd.

V183 live RR-1x im Median 34,5 ms Worker im All, 38,15 ms in Stationsnaehe und 45,75 ms angedockt. Drei RR-2x-Intervalle meldeten Matrixfehler. Die Lampenrangfolge ueberschrieb die Sortierung der Lichtproben. V184 trennt beide. compare166.py prueft auch den Mehrfachdurchgang mit Budget. Hangarreplays mit RR-1x bei zwei Bounces und RR-2x bei vier Bounces bestanden mit je 16 Weltframes.

Gepaarter Shadervergleich auf 16 Hangarframes der V183-Basis mit rotierender Reihenfolge. Median der DXR-Zeitverhaeltnisse bei zwei statt vier Bounces 0,880. Vier statt zwoelf AO-Strahlen bei unveraendertem Folge-Zufallsstrom 1,000. Daher bleiben alle zwoelf erhalten. Kuerzere Pfade koennen indirektes Licht und mehrfache Reflexionen verlieren. Keine Prognose fuer die gesamte Framezeit.

Lokale Sichtbarkeitsstrahlen starten entlang der geometrischen Normale. Primaere entfernte Gittertreffer uebernehmen helle orange und gelbe Emissionsueberschuesse aus dem HDR-Puffer vor dem HUD. Experimentell, auch warme Lampen koennen heller werden. Bereits verdeckte oder fehlende Zeichen lassen sich daraus nicht wiederherstellen. Zielring, Stationsnummern und Sockelschatten live pruefen.

## Archiv V183 - Volumetrische Spots und Kachelauswahl

V182-Worker beenden, V183/RR-1x.cmd starten. Die Spiel-DLL bleibt gleich. Zurueck mit V182/RR-1x.cmd. RR-1x-Voll.cmd hebt die Begrenzung auf. Live183.log nennt KachelIDs, Medium (Streuung aktiv, wenn mehr als 5 Prozent der Tiefenproben zwischen 20 und 1800 m liegen) und Fernspots (ausgewaehlte Kandidaten, keine Garantie fuer sichtbare Kegel).

Nach den Nahlichtern erhalten bis zu 32 entfernte Spots im gemeinsamen Hangarbudget von 256 Vorrang. Die Streuung begrenzt das Abtastintervall auf den Schnitt mit dem Lichtkegel ausserhalb des regularisierten Lampenkerns. Enge Stationsspots erhalten als gestalterische Annahme bis zu dreifache Streuung. Die Geometrie prueft weiter die Sichtbarkeit. Separate Spieleffekte ohne erfasste Lichtquelle werden nicht rekonstruiert. Die drei markierten Kegel muessen live geprueft werden.

V182 live, 130 aktive RR-1x-Intervalle im Hangarprofil, Median Worker 44,7 ms, DXR 29,28 ms, Gitter 6,915 ms, NGX 3,46 ms. V183 verwirft Kacheln ausserhalb des Spotsektors. Beispiel mit V179-Lichtern 0/1 von 48220 auf 43516 Eintraege. EDPT_REF183=1 deaktiviert diese Optimierung. 16 identische 4K-Bilder gegen diese Referenz und 16 identische Freiflug-Bilder gegen V182 mit V178-Lichtern 0/1. compare166.py testet die Ebenen gegen Punkte innerhalb von Lichtkegeln. Im gepaarten DXR-Test bei gleichen Listen lag der neue Shader im Median der Verhaeltnisse 0,74 Prozent ueber V182. Kein belegter Gesamtgewinn. Ziel 8 ms offen.

## Archiv V182 - Lichtbudget und gemeinsames Weltgitter

Alten Worker beenden und V182/RR-1x.cmd starten. F10 und F11 wie bisher. Die Spiel-DLL bleibt gleich. RayReconstruction.cmd verwendet standardmaessig vier Durchgaenge. Fuer den Vergleich RR-1x-Voll.cmd ohne Lichtlimit oder RR-1x-Gitter.cmd mit Limit und experimentell geteilten Vertices verwenden. Rueckweg ueber V181/RR-1x.cmd. predict166.dll und lights166.py zusammen aktualisieren (Export predict182).

Live182.log zeigt RohPS vor der Begrenzung sowie Punkte und Spots nach Auswahl. Nur im Profil hangar (angedockt) gilt die gemeinsame Grenze von 256 fuer direkte Beleuchtung und Streuung. Sonne, HUD und Emission bleiben separat. Die CPU kalibriert weiter alle Hauptansichtslichter. Die native Vorhersage summiert den geometrischen Beitrag pro Kachel und Lampe. Die Auswahl priorisiert Quellen innerhalb von 10 m, dann den kalibrierten Beitrag mit einem kleinen Distanzterm. Beide GPU-Listen behalten Reihenfolge und Adressen der Lampen fuer identische Streuungs-Seeds. Der Grenzrang kann sich bei Bewegung aendern. Auf neue Highlight-Spruenge achten.

Das alternative Gitter teilt Ecken nur bei vier kompatiblen Tiefen mit derselben Summenreihenfolge. An Kanten bleiben eigene Vertices. Speicher bleibt fuer den schlimmsten Fall reserviert. Im abwechselnden Hangartest mit je acht Bildern sank der Median der Gitterzeit von 6,54 auf 5,97 ms. Gitter plus DXR stieg von 54,74 auf 55,78 ms. Daher optional.

V181 live hatte 43 aktive Intervalle mit vier Durchgaengen, keine RR-1x- oder Freiflugmessung. Im Hangar 157,2 ms Worker im Median. V180 RR-1x space hatte im Median 32 Punkte und 6 Spots. Der 4K-Hangarreplay mit V179-Lichtern 0/1 ergab 16 identische Bildpruefsummen gegen V181, auch beim alternativen Gitter. Auch mit den Freifluglichtern 0/1 aus V178 stimmten 16 von 16 Bildern im direkten Vergleich mit V181 ueberein. Separate Laeufe unter wechselnder Last ergaben 66,56 ms Worker ohne und 68,46 ms mit Limit. Kein belegter Zeitgewinn. 8 ms bleiben offen. compare166.py prueft die beiden Indexlisten und die Kalibrierung.

## Archiv V181 - DXR-Gitter und Schattenstrahlen

V180-Worker beenden und V181/RR-1x.cmd starten. Die DLL im Spiel bleibt gleich. Live181.log protokolliert die Zeiten. Zurueck mit V180/RR-1x.cmd. Die Trennung von Hauptansicht und Nebenansichten bleibt aktiv.

Das Weltgitter markiert fehlende Tiefenwerte mit NaN in der X-Koordinate als inaktive DXR-Dreiecke. Die Primitive behalten ihre Indizes. Die Szene besteht ausschliesslich aus Dreiecken. Bei kuenftiger prozeduraler Geometrie RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES pruefen. Lokale Schatten und Kontaktstrahlen beenden die Suche bei einem undurchsichtigen Treffer. Fuer transparente Panels bleibt die geordnete Auswertung aktiv. RR-1x verteilt Strahlen auf 128 Pixel breite Streifen. Die Zuordnung ist auf 320 x 180 Gruppen der Groesse 8 x 8 ausgelegt. Bei anderen Renderaufloesungen anpassen.

Live V180 RR-1x im Median 42,2 ms im Hangar, 33,9 ms in der Station und 32,4 ms im All. Der gepaarte Shadervergleich im Hangar mit wechselnder Ausfuehrungsreihenfolge ergab rund 3,1 Prozent weniger DXR-Zeit. Separate 4K-Replays bei wechselnder GPU-Last ergaben im Hangar 66,31 auf 62,59 ms Worker und im All 43,46 auf 42,39 ms. Keine Live-Prognose. Beide Szenen lieferten 16 identische Bildpruefsummen je Version. Fuer den Abgleich python -B compare181.py referenz.txt kandidat.txt mit den beiden vollstaendigen sync.py --test Ausgaben verwenden. Das 8-ms-Ziel ist offen.

## Archiv V180 - RR-1x mit tiefenabhaengigen Lichtlisten

Von V179 aus nur den Worker beenden und V180/RR-1x.cmd starten. Die DLL im Spiel bleibt gleich. Live180.log enthaelt die Zeiten und die Zahl verworfener Nebenansichten. Die ausfuehrlichen Lichtaufnahmen und GPU-Auslesungen von V178 sind im normalen Betrieb abgeschaltet. V179 bleibt fuer Diagnosen verfuegbar. Fuer den Rueckweg wieder den V179-Worker starten.

Hauptansicht und Nebenansichten bleiben getrennt. Die CPU verarbeitet 16 Lampenkandidaten gleichzeitig, fasst aufeinanderfolgende Punktlichtgruppen mit identischen Kameradaten zusammen und berechnet die Listen parallel zur Kalibrierung. Neun Tiefenbereiche je Kachel schliessen Lampen ausserhalb der Reichweite aus. Die Reihenfolge bleibt gleich. Bei Platzmangel und fuer die Atmosphaere gilt die volle Liste. predict166.dll, single172.bin und lights166.py nur gemeinsam wechseln. Die CPU liest die GPU-Diagnose nicht mehr zurueck. Das Entfernen der Messwerte im Shader selbst wurde wegen abweichender Vergleichsbilder verworfen.

V179 live im Hangar bei RR-1x mit 37 aktiven Intervallen und 42,2 ms Worker im Median, davon 27,33 ms DXR. Der letzte direkte Replay-Vergleich bei paralleler GPU-Last ergab 105,59 ms gegen 101,78 ms Worker. Diese Werte sind keine Live-Prognose. Die 16 4K-Pruefsummen waren identisch. compare166.py prueft die neun Bereiche und die unveraenderten Ausgangsdaten. Das Ziel von 8 ms bleibt offen.

## Archiv V179 - Lichtlisten der Hauptansicht

Von V178 aus nur den Worker beenden und V179/RayReconstruction.cmd (vier Durchgaenge) oder V179/RR-1x.cmd starten. Spiel-DLL unveraendert. Live179.log zaehlt Lichtbatches der Hauptansicht und verworfene Nebenansichten. Die Diagnoseformate und Dateinamen Licht178.bin, Licht178.csv und GPU178.csv bleiben im jeweiligen Versionsordner erhalten.

Im All enthielten 96 V178-Aufnahmen 342 Lichtbatches mit 3840 x 2160 und 169 mit 256 x 256. Die Nebenansichten hatten wechselnde Blickrichtungen. Ihre Lichtpositionen wurden bisher in deren eigenen Kameraraum transformiert und dort wie Lichtquellen der Hauptkamera behandelt. lights166.decode prueft jetzt die Zielabmessungen in VS b2 vor Transformation, Kalibrierung, Kachellisten und Schattierung. Die feste Groesse gilt fuer die aktuelle 4K-Ausgabe, unabhaengig von der internen RR-Aufloesung. Bei anderen Ausgabeformaten muss sie mit dem Hauptziel abgeglichen werden. Kein zeitlicher Glanzfilter.

Kontrollversuch im Entwicklungsordner mit den lokalen V178-Aufnahmen und python -B sync.py --test --scene space --lamps178 74 75 bei vier Durchgaengen. Im identischen Replay sank der Median der acht Glanzverhaeltnisse A/B fuer Punktlichter im Rippenausschnitt von 464,66 auf 1,001. Das ist keine Messung der gesamten Bildhelligkeit. In allen 96 Aufnahmen bleiben 30 nahe Lichter der Hauptansicht. Die Spielaufnahme fuer V179 steht noch aus.

## Archiv V178 - Diagnose der Glanzlichter

V165 war im Hangar ruhig. V166C flackerte bereits. V177 lief in allen 29 aktiven Intervallen mit vier Durchgaengen. Die Lichtzahlen wechselten zum Teil periodisch. Die Glanzhistorie von V177 bei 64 bzw. 80 Bytes je internem Pixel kollidierte mit der RR-Ausgabe im Bereich [64,82). Das erklaert keinen Fehler vor V177. V178 entfernt diesen Filter und misst ab Offset 96. Messung und Protokollierung kosten Zeit.

Spiel-DLL wie in V177. Nur alten Worker beenden, V178/RayReconstruction.cmd starten und wie gewohnt F10 und F11 verwenden. Fuer die ersten 96 Weltbilder im Hangar moeglichst ruhig auf die markierten Rippen blicken. Die Diagnose verwendet bei vier Durchgaengen die ungefilterte Lampenkalibrierung. Rueckweg per Worker-Wechsel.

Licht178.bin wird beim ersten Weltbild jedes Live-Starts neu angelegt. Es enthaelt maximal 96 lokale Lichtlisten mit Kameraprojektion, keine Bilddateien. GPU178.csv und Licht178.csv verwenden Laufschluessel und Anfragenummer. python -B analyse178.py wertet die letzte Aufnahme aus. GPU-Zeilen enthalten nach Schluessel, Anfrage, Durchgaengen und letzter Sample-Nummer je neun Mittelwerte fuer den Bildausschnitt der Rippen, das untere Bild und die Gesamtansicht. Gemessen werden Glanz aus Punkten, Spots, Instrumenten und Emissionsgruppen, Basis inkl. Sonne, indirektes Licht, diffuser Stationsanteil, HDR vor und nach RR. Die Messpunkte liegen auf einem festen 320 x 180 Raster. Die Bereiche verfolgen keine Objekte. Nach RR wird vor HUD-Komposition gemessen.

Im Entwicklungsordner mit verify-Testdaten die lokale Lichtdatei bereitstellen. python -B sync.py --test --scene hangar --lamps178 0 1 wechselt zwischen den beiden gespeicherten Listen. Fuer kontrollierte Einzelvergleiche dieselbe Replay-Sequenz zweimal mit 0 0 und 1 1 ausfuehren. Zahlen sind nullbasierte Bildindizes. Die Geometrie im Replay bleibt die Testszene. Testdaten landen separat in TestLicht178.bin. Keine lokalen Aufnahmen ins Git aufnehmen.

## Archiv V177 - Lokale Glanzlichter im Cockpit

Im Hangar war V165 laut Live-Test ruhig, die Beleuchtung aber deutlich schlechter. V166C flackerte bereits. V177 verwendet deshalb die Beleuchtung von V176 und testet einen zeitlichen Filter im GPU-Shader. Die genaue Ursache ist noch offen.

Von V165 aus Elite und Worker beenden. Im Ordner V177 zuerst LiveAktivieren.cmd starten, danach RR-1x.cmd, Elite, F10 und F11. Bei aktiver V177-DLL zum direkten Vergleich nur den Worker beenden und GlanzRoh.cmd starten. Beide Varianten verwenden RR-1x. Glanztest.cmd deaktiviert den lokalen Glanz im Nahbereich zur Diagnose. Live177.log unterscheidet Stabil, Roh und Test. Zurueck zu V165 bei geschlossenem Spiel mit ZurueckZuV165.cmd und dem V165-Worker.

Der Filter trennt den direkten Glanz aus Punktlichtern, Spots, Instrumenten und Emissionsgruppen vom diffusen Anteil. Zwei Bereiche im GPU-Ausgabepuffer speichern Farbe, Tiefe, Normale und Material-ID. Die Kamera projiziert nahe Treffer ins vorige Bild. Bei passender Oberflaeche und ruhigem Blick bleiben 84 Prozent des letzten gefilterten Glanzes erhalten. Ab sechs internen Pixeln Bewegung entfaellt die Historie. Wechsel von Material, Tiefe und Normale verwerfen unpassende Werte. Der D3D11-Test prueft einen synthetischen Sprung von 10 auf 0 und die drei Ablehnungsfaelle. Direkte Sonne, indirekte Pfade und HUD-Ausgabe werden nicht zeitlich gefiltert durch diesen Schritt. Echte Lichtwechsel koennen nachleuchten. Objektbewegung ohne Kamerabewegung wird nur ueber den Oberflaechenvergleich erkannt.

## Archiv V176 - Sichtbarkeit von Glanzlichtern

V175 flackert laut Live-Test weiterhin. Alle 20 aktiven Logintervalle liefen im Profil station space. Das Log identifiziert keine einzelne Lichtquelle. Bei nahen Sonnenreflexen im Integrationsbereich wird die Sichtbarkeit jetzt pro Richtung der Sonnenscheibe getestet. Das kann bis zu 12 weitere Schattenstrahlen je betroffenem Pixel kosten. GPU-Test mit teilweiser Verdeckung und Weltraum-Replay bestanden. Live-Ergebnis offen.

Worker beenden, V176/RR-1x.cmd starten, F10 und F11 wie gewohnt. V172-DLL behalten. Log Live176.log. Falls es weiter flackert, Worker beenden und Glanztest.cmd im gleichen Blickwinkel nutzen. Nur dieser Vergleich deaktiviert den nahen Glanzanteil aus lit166 fuer Lampen, Emissionsgruppen und Instrumente. Sonne, indirekte Pfade und HUD-Anzeige bleiben aktiv. Danach wieder RR-1x.cmd verwenden. Rueckweg ueber V175/RR-1x.cmd.

## Archiv V175 - RR-1x und Glanzlichter

V172-DLL behalten. Alten Worker beenden, V175/RR-1x.cmd starten und wie gewohnt F10 und F11 verwenden. Zurueck mit dem V174-Worker. Logdatei Live175.log. Shader, predict166.dll und Python-Dateien gemeinsam wechseln.

Die native Lichtvorbereitung reduziert temporaere Kopien. Eine zweite Kachelliste spart entfernte Lichttests bei nahen Treffern. Der Volumenpass nutzt die volle Liste. RR-1x reicht das Gitter ohne CPU-Zwischenwartezeit auf derselben GPU-Queue ein und verwendet statische Indizes erneut.

RR-1x integriert den Sonnenglanz im Nahbereich an 12 Stellen der Sonnenscheibe. Die Sichtbarkeit bleibt stochastisch. Schwankende Spot-Kalibrierung wird nur im nahen Glanzanteil um maximal 15 Prozent korrigiert. Bei Emissionsgruppen schaetzt der Shader aus Lichtleistung und Quellhelligkeit eine begrenzte Winkelvarianz fuer die GGX-Verteilung. Schmale Reflexe koennen breiter werden. Aufloesung, Strahlzahl und HUD bleiben unveraendert.

V174 live im Median bei RR-1x mit 52 Hangar- und 44 Stationsintervallen jeweils 57,15 und 33,05 ms Worker. Im Hangar-Replay sank die Lichtvorbereitung von 11,92 auf 6,31 ms. Der finale V175-Lauf brauchte 50,79 ms Worker unter wechselnder GPU-Last. Das ist keine Live-Prognose. Paket und D3D11-Tests separat pruefen. Die 16 Replay-Bilder sind nach der Glanzanpassung nicht mehr bitgleich mit V174. Live offen bleiben die Reflexe auf den Rippen rechts oberhalb von GO TO HANGAR in Gens Depot bei Stillstand und langsamer Drehung sowie die Bildzeiten im gleichen Blickwinkel. Zielwert 8 ms noch offen.

## Archiv V174 - Sternreflexionen im freien All

V172-DLL weiterverwenden. Vorherigen Worker beenden und RR-1x.cmd aus V174 starten. Rückwechsel durch Start des V173-Workers. Im Log bezeichnet „station space / live“ das gemeinsame Außenprofil mit aktivem Weltraumlicht.

Bei indirekten Strahlen prüft sky166C helle Himmelstreffer gegen vier benachbarte Himmelswerte. Isolierte Spitzen werden im All auf einen Spitzenkanal von 0,012 begrenzt. Der Radius beträgt zwei oder vier interne Pixel je nach Rauheit. Primärsicht und direktes Sonnenlicht bleiben separat. Auch kleine helle Objekte können sich dadurch schwächer spiegeln. Die Filterung gilt für alle RR-Stufen. verify/test.cpp prüft den Shader an einem künstlichen Einzelstern, einer ausgedehnten Quelle und im Hangar. Der Weltraum-Replay prüft den Ablauf mit gespeicherten Testdaten. Ein Live-Vergleich beim Drehen vor einem Sternfeld steht aus.

## Archiv V173 - RR-1x und Lichtstabilität

Die DLL von V172 bleibt installiert. Den bisherigen Worker beenden und RR-1x.cmd aus V173 starten. Zum Rückwechsel den Worker aus V172 verwenden. Bei einer älteren Spiel-DLL zunächst bei geschlossenem Spiel LiveAktivieren.cmd aus V173 ausführen.

RR-1x berechnet die Lichtproben, Normalgleichungen, Emissionsgruppen und HUD-Farbdifferenzen in predict166.dll. Die gemeinsame Helligkeitskalibrierung pro Lampentyp hält bei höchstens 100 gültigen Messpunkten den letzten verlässlichen Wert. Ansonsten nähert sie sich dem Messwert mit begrenzter Schrittweite. Die Intensitäten einzelner Lampen bleiben dynamisch. Bei Profil- oder Sitzungswechseln und Lücken in der Bildfolge beginnt die Schätzung neu. Live173.log zeigt unter Gain für P (Punkte) und S (Spots) jeweils Anzahl, Rohwert und verwendeten Faktor. Die Werte sind Momentaufnahmen. Der Effekt auf die gemeldeten Blitze ist im Spiel zu prüfen.

Im Livebetrieb ermittelt der 4K-Ausgabepass für RR-1x nur die vom Zähler gelesenen Trefferkennungen an jedem 31. Pixel. Die RGB-Ausgabe bleibt vollflächig. Der normale Prüflauf behält alle Kennungen für die Bewegungsprüfung. RR-2x und der Standardmodus behalten die bisherige Lichtberechnung.

Direkter Hangar-Vergleich V172 zu V173 mit RR-1x und allen Kennungen, 16 identische FrameSHA-Werte. Median Licht 26,0 auf 11,2 ms, Worker 66,7 auf 54,3 ms, DXR jeweils 32,3 ms. Kein Live-FPS-Test. compare166.py prüft drei Blickwinkel mit synthetischem HUD und den Ausfall der Kalibrierung.

## Archiv V172 - F11 und Lichtspitzen

Elite und Worker schließen. LiveAktivieren.cmd aus V172 installiert EDPT172.testbin. Danach RR-1x.cmd starten. F10 aktiviert die Kamera, F11 schaltet die Bildausgabe ein und aus. ZurueckZuV171.cmd stellt die vorherige DLL bei geschlossenem Spiel wieder her.

Die alte Einzelaufnahme der Geometrie liegt auf Umschalt+F11. Strg+F11 bleibt der separaten Diagnose vorbehalten. F11 allein startet keine dieser Aufnahmen. Beim Abschalten bleiben die geteilten Ressourcen bis zum letzten D3D11-Fence-Signal erhalten. Im Compositor-Log auf V172 OFF retired und den Gerätestatus achten. Der Zusammenhang zwischen fehlgeschlagenen Pufferlesevorgängen und Absturz ist noch im Spiel zu prüfen.

Nur RR-1x lädt single172.bin. Der Shader begrenzt extreme indirekte Lichtbeiträge im Nahbereich vor der Rekonstruktion. Das kann einzelne Reflexe abdunkeln. Direktlicht, HUD und sichtbare Lichtquellen bleiben separat. RR-2x und der Standardmodus verwenden weiterhin neural.bin. Zum Test in derselben Station bei ruhender Kamera auf Blitze achten, F11 aus und wieder ein schalten. Live172.log dokumentiert den Modus.

## Archiv V171 - DXR-Durchgänge im Vergleich

Die Spiel-DLL von V169 und V170 bleibt aktiv. Vor dem Wechsel den alten Worker schließen. RayReconstruction.cmd verwendet standardmäßig vier Durchgänge. RR-2x.cmd und RR-1x.cmd setzen EDPT_WORLD_PASSES auf 2 oder 1 für den jeweiligen Worker. Das betrifft nur Weltbilder. Live171.log protokolliert die Einstellung als Samples. Die Ausgabe bleibt bei 3840 × 2160 mit RR aus 2560 × 1440. Weniger Durchgänge können Rauschen und Flimmern erhöhen.

Das Weltgitter nutzt PREFER_FAST_TRACE. Nur die letzte NGX-Ausgabe wird aus der 4K-Textur zurück in den GPU-Puffer kopiert. Alle 16 4K-Prüfsummen des Hangar-Replays stimmen bei vier Durchgängen mit V170 überein. Worker-Mediane im direkten Test waren 123,6 ms bei V170 und 122,5 / 74,8 / 52,8 ms bei V171 mit 4 / 2 / 1 Durchgängen. Der Unterschied bei vier Durchgängen liegt im Schwankungsbereich. Live-Test ausstehend.

## Archiv V170 - Parallele Lichtberechnung

V170 nutzt die Spiel-DLL von V169. Bei aktiver V169 den Worker beenden und RayReconstruction.cmd aus V170 starten. Bei älterer DLL zuerst mit geschlossenem Spiel LiveAktivieren.cmd aus V170 ausführen. Für V169 genügt der Wechsel zurück zum alten Worker.

predict166.dll verteilt 576 Kacheln und 64 Bildabschnitte über den Windows-Threadpool. EDPT_THREADS begrenzt die Parallelität pro nativem Aufruf auf 1 bis 32, standardmäßig bis zur Zahl logischer Prozessoren. Mehrere Aufrufe können sich überlappen. Python berechnet die Geometrie einmal und lässt Punktlichter und Spots parallel vorhersagen. Die Belichtungsanpassung bleibt sequenziell. Live170.log enthält die Messwerte.

Im Hangar-Replay sank der Median der Lichtberechnung von 23,5 auf 19,9 ms. Alle 16 FrameSHA-Werte stimmen mit V169 überein. Der Worker brauchte insgesamt 200,9 ms, davon 179,6 ms GPU. Die GPU-Zeit schwankt zwischen Läufen. Das Ziel von 8 ms bleibt offen.

## Archiv V169 - CPU und Lichtberechnung

V169 braucht die neue EDPT169.testbin. Bei geschlossenem Spiel und beendetem Worker LiveAktivieren.cmd im Paket V169 ausfuehren, RayReconstruction.cmd starten und im Cockpit F10 und F11 verwenden. Zurueck mit ZurueckZuV168.cmd bei geschlossenem Spiel und danach dem Worker V168.

Die Kamera liest Modelldaten und Vertexpuffer bei passender Ausrichtung mit SSE4.1-Streaming-Loads. Emitter und HUD-Licht laufen parallel zur Lichtanpassung. Alle Leser beenden ihre Arbeit vor Freigabe des Frames. Live169.log meldet den Weltmodus der jeweiligen Anfrage. Die vier Durchgaenge und die Shader bleiben erhalten.

Hangar-Replay mit RR von 2560 x 1440 auf 3840 x 2160, 16 identische FrameSHA-Werte in Reihenfolge gegen V168. Median Licht 41,2 auf 23,5 ms, Worker 240,6 auf 235,4 ms. Die GPU-Zeit variierte von 197,3 auf 210,6 ms. Kein Live-Benchmark. F10 im Spiel anhand perf76 und hook78 separat nachmessen. Ziel 8 ms bleibt offen.

## Archiv V168 – Schatten und GPU-Messung

V168 verwendet die unveränderte Spiel-DLL und den Bildkanal von V167. Beim Wechsel von V167 nur den Worker austauschen. Bei V166C zuerst LiveAktivieren.cmd aus dem V168-Paket ausführen. Zum Vergleich mit V167 den Worker schließen und RayReconstruction.cmd im Paket V167 starten.

Bei Schattenstrahlen reicht ein undurchsichtiger Treffer aus. Trifft die schnelle Abfrage zuerst auf eine transparente Instrumentenfläche, ermittelt der bisherige Pfad die Durchlässigkeit in Tiefenreihenfolge. Die Abstandsgewichtung der Umgebungsverdeckung bleibt erhalten.

Live168.log trennt Gitteraufbau, DXR, NGX und Ausgabe in Millisekunden. DXR und NGX enthalten jeweils vier Durchgänge. Ausgabe erfasst das Packen und die Zähler vor der Texturkopie. Der Gitteraufbau überschneidet sich mit der CPU-Lichtberechnung. Die GPU-Zeit enthält DXR, NGX und Ausgabe. Freigabe und Worker sind keine Messungen der Zeit zwischen zwei präsentierten Bildern.

Im Stations-Replay ergaben sich bei abwechselnden Tests 246 und 252 ms GPU-Zeit für V167 gegenüber 182 und 183 ms für den geänderten Schattenpfad. Die Messwerte schwanken. Die finale Fassung mit detaillierten Zeitstempeln erreichte 197 ms. Alle 16 Gitterbilder waren bytegleich zur Referenz. Das Ziel von 8 ms ist offen.

## GPU-Transport und parallele Verarbeitung

Die fertige 3840 × 2160 große RGBA8-Textur bleibt im Live-Betrieb auf der GPU. D3D12 kopiert sie in eine gemeinsam genutzte Textur. D3D11 wartet per Fence auf die passende Bildnummer, kopiert in die lokale Textur und bestätigt die Übernahme vor der nächsten Verwendung. Der IPC-Bereich für das Bild schrumpft von 33.177.600 auf 64 Byte Metadaten. Bei Fehlern gibt es keinen stillen 4K-Transport über die CPU.

Während die GPU das Tiefengitter und die Beschleunigungsstrukturen erstellt, berechnet der Worker die Lichtdaten desselben Frames. Nach einem erfolgreich geprüften Bild kann die Spiel-CPU bereits weiterarbeiten, sobald Ausgabe und Fence in der GPU-Warteschlange stehen. Die Trefferprüfung läuft dann nach. Bei einer fehlgeschlagenen Prüfung kann ein bereits eingereihtes Bild sichtbar werden. Die nächste Übergabe wartet wieder auf die Prüfung.

Die Zeit Freigabe in Live168.log misst die Wartezeit bis zur Freigabe der Spiel-CPU ab Ankunft der Anfrage im Worker. Sie sagt nichts über den Zeitpunkt der Bildanzeige aus. Die GPU liefert weiterhin Zähler und Zeitstempel. Das Eingangsgitter für die Lichtanpassung und zwei Stichprobenfelder mit 480 × 270 HUD-Werten werden zur CPU gelesen. Der bisherige doppelte 4K-Readback für die HUD-Messung entfällt.

Die 16 Gitterbilder des lokalen 24-Posen-Replays stimmen nach der D3D11-Kopie bytegenau mit V166C überein. Nur der Prüfclient liest diese Bilder für den Vergleich zurück. Die 259.200 Werte des separaten HUD-Tests stimmen mit dem Testmuster überein. Ein FPS-Gewinn im Spiel ist noch offen.

## V166C – Hintergrund und dynamische Oberflächen

Oben links zeigt ein Balken den Bildstatus. Grün bedeutet frische Ausgabe mit übermitteltem Szenengitter, Violett frische Ausgabe ohne Gitter und Orange ein gehaltenes Bild. Ohne Balken ist bei eingeschalteter Anzeige das Spielbild aktiv. Strg+F9 schaltet den Balken bei aktivem Renderer um.

Jede gültige Tiefenprobe mit Material erhält zwei DXR-Dreiecke. Nachbarflächen teilen sich Eckpositionen bei ähnlicher Tiefe. An Konturen bleiben die Flächen getrennt. Damit können Pilot und Schiffe im sichtbaren Ausschnitt Schatten werfen und in Reflexionen erscheinen. Verdeckte Rückseiten, transparente Effekte und Objekte ohne geeignete Pufferdaten sind nicht vollständig rekonstruierbar. Bewegungsvektoren berücksichtigen die Kamera, aber keine unabhängige Objektbewegung.

Freie Sichtstrahlen und sekundäre Strahlen nutzen den richtungsabhängigen HDR-Hintergrund. Außerhalb des Blickfelds greift die Umgebungsprobe. Die Himmelshistorie verwendet Kamerarotation ohne Parallaxe. Im Replay werden zusätzlich eine grüne Fläche und ein blauer Hintergrund an zwei Positionen geprüft. Diese synthetische Probe ersetzt keinen Live-Test.

## Vollbildausgabe

Der Compositor schreibt alle Pixel vor dem nativen HUD. Trefferkennungen dienen der Diagnose. Die sechs Instrumenten-Draws liefern weiterhin Bilddaten. Eine zusätzliche RGB9E5-Ebene im 15360 × 1680 großen Transportpuffer enthält das HDR-Bild vor dem HUD. An Treffern der beiden Instrumentflächen wird dessen projizierte Strahldichte als Emission ausgewertet, auch bei Reflexionen. Die Quelle ist blickabhängig und kann Fremdlicht enthalten. Bei freien Primärstrahlen ohne gültige Tiefe dient sie als Umgebung. Das ist keine unabhängige Rekonstruktion des Himmels.

DLL und Worker verwenden gemeinsam EDPT167. ZurueckZuV166C.cmd wechselt bei beendetem Spiel auf die vorherige DLL. Dazu den alten Worker verwenden. Der D3D11-Test prüft die Farbübertragung synthetisch und die Ausgabe bei unterschiedlichen Trefferkennungen. Das Offline-Replay enthält keine animierten Anzeigen.

## Test im Spiel

1. Elite und den bisherigen Worker beenden. Im lokalen Paket V168 zuerst LiveAktivieren.cmd, danach RayReconstruction.cmd starten. Sobald der Bildkanal bereit ist, Elite starten.
2. Im Cockpit F10 und anschließend F11 drücken. Zum Vergleich mit F11 umschalten. An der Hangarrückwand die Lichtkegel, am Cockpitrahmen schwarze Flecken und an den Konsolen die Reflexionen prüfen. Nach unten und zur Seite schauen, um Pilot, Anzeigen und HUD zu kontrollieren.
3. Für den Rückwechsel Spiel und Worker beenden, ZurueckZuV166C.cmd starten und den Worker aus V166C verwenden. Original.cmd stellt die geprüfte Sicherung wieder her.

## Licht und Bildaufbau

V166 liest die Instanzdaten für Punkt- und Spotlichter aus den Shader- und Vertexpuffern des Spiels. Die Verfahren aus V147 bestimmen Position, Farbe, Reichweite, Quellradius, Kegel und Ausrichtung. Die Zuordnung zu 32 × 18 Bildbereichen hält die Lampenlisten lokal. Schattenstrahlen testen die gemeinsame Geometrie aus 33 Cockpit-Meshes und dem dynamischen Tiefengitter.

Der gemessene Lichtzuwachs dient dem Abgleich der Leistung. Nach Abzug der geschätzten direkten Beleuchtung wird der Rest als richtungsabhängige Beleuchtung für zwei Entfernungsbereiche angepasst. Damit entfällt die pauschale Addition des halben Lichtpasses aus V165. Hinzu kommen bis zu 48 Emissionsgruppen, atmosphärische Einzelstreuung, zwölf Strahlen für die Umgebungsverdeckung des dynamischen Gitters und die Beleuchtung auf Folgepfaden. Eine ungültige Materialprobe mit leerer Diffus- und Spiegelkomponente überschreibt das Mesh-Material nicht mehr.

Elite zeichnet weiterhin das HUD und die Seiteninstrumente. Bis zu 16 Gruppen aus der Helligkeitsänderung beim vorherigen HUD-Pass beleuchten nahe Geometrie. Das kann bei schnellen Bewegungen um ein Bild nachlaufen. Der Pilot bleibt Teil der dynamischen Geometrie. Die 10-Meter-Grenze in der Testaufnahme gilt ausschließlich für das Replay.

## Grenzen und Diagnose

V166 überträgt die Beleuchtungsverfahren auf den Live-Pfad. Er unterscheidet sich von V147 durch das 2560 × 1440 große Szenengitter, vier versetzte DXR-Durchläufe, DLSS Quality mit Ray Reconstruction auf 4K, die kalibrierten Cockpit-Materialien und die Live-Sonne. Für die Lichtanpassung werden 320 × 180 Messpunkte verwendet. Das HUD wird mit 480 × 270 Messpunkten erfasst. Verdeckte oder außerhalb des Sichtfelds liegende dynamische Geometrie fehlt. Bei fehlender Geometrie kann der Hintergrund schwarz bleiben.

Live168.log enthält Punkte, Spots, HUD-Lichter und Proben. Die Zahlen hängen vom Ort ab. Welt 356 bezeichnet die GPU-Übergabe des Gitters, 352 den CPU-Rückfall und 0 einen Frame ohne Gitter. Für die Lichtberechnung wird zusätzlich eine CPU-Kopie gelesen. Der 4K-Rückweg bleibt auf der GPU. Die GPU-Zeit umfasst nur einen Teil der Gesamtdauer. Im Spielprotokoll edpt_compositor_v75.log auf V166 light=1 und panelDraws=6 achten.

## V166C – schnellerer Worker

predict166.cmd erzeugt predict166.dll für den Worker. Die DLL berechnet die erwarteten Lichtbeiträge und findet leuchtende Oberflächen. Auflösung, Lichtlisten, Jitter, Schattenstrahlen, vier Durchgänge und Ray Reconstruction bleiben unverändert. Ohne DLL oder mit EDPT_REFERENCE_LIGHTS=1 wird der Python-Pfad verwendet. Für einen direkten Vergleich nach check.cmd den Befehl python -B compare166.py ausführen. Beim Replay werden die 4K-Ausgaben mit Gitter vor dem nativen HUD als FrameSHA protokolliert.

Live168.log enthält Mittelwerte pro Berichtsintervall. Licht ist die CPU-Aufbereitung. Renderaufruf enthält die GPU-Zeit und die Rückgabe des Bildes. Worker umfasst beides sowie die Vorbereitung der Kamera. Der Zeitbedarf des Spiels vor der Anfrage und nach der Antwort kommt hinzu.

## Lokale Tests

Die Quellversion benötigt dieselben lokalen Abhängigkeiten wie V165 und für den Decodervergleich V147. Zuerst python fixture166.py, dann predict166.cmd, neural.cmd, incremental.cmd und check.cmd ausführen. Die Fixture nutzt die lokale V140-Aufnahme 16544_37366_4556296. Danach python -B sync.py --test --scene hangar und python -B rollbacktest.py starten. neural.cmd baut zusätzlich count167.bin für die GPU-Zähler. Nach eigenem DLL-Bau den Hash in wechsel.py prüfen. Die lokale Vorschau zeigt das Replay vor dem nativen HUD und der finalen Farbwiedergabe. Die Git-Version enthält keine Aufnahmen, Spielressourcen oder kompilierten Dateien.

Der Worker bindet dxgi.lib direkt aus dem Windows SDK ein. Die Proxy-Importbibliothek heißt edpt_proxy166c.lib. Vor der Auslieferung im Paketordner python -B sync.py --check --scene hangar ausführen. Der Worker muss ohne EDPT166.testbin starten.
