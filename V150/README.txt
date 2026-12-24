EDPT V15.0 – Live-Cockpit, lokaler Teststand

Bei beendetem Spiel LiveAktivieren.cmd ausführen. RayReconstruction.cmd starten und
auf „Bildkanal aktiv“ warten. Elite starten, im angedockten Cockpit F10 einmal
für die Kamera und F11 einmal für den DXR-Ersatz drücken. Die Konsole zeigt
ERSATZ AKTIV, angewendete Frames und unterdrückte Draws in Live150.log.
F11 erneut schaltet zum Originalcockpit zurück. Vor dem Beenden des Workers
den Ersatz mit F11 deaktivieren. Danach F10 und Strg+C im Konsolenfenster.
Bei geschlossenem Elite stellt ZurueckZuV147.cmd den Himmelstest wieder her.

RayReconstruction.cmd, Kombi.cmd und Start.cmd verwenden DLSS Ray Reconstruction
mit integrierter Skalierung von 2560 × 1440 auf UHD. DLSS.cmd startet stattdessen
Super Resolution ohne RR. Nur einen Worker starten. V147 ImSpiel.cmd und
Aufnahme.cmd benötigen wieder das V147-Spielmodul.

Der Live-Pfad verwendet die 33 bekannten starren Cockpit-Meshes dieses Schiffs
aus dem lokalen Geometriearchiv. Echte DXR-Treffer bestimmen die Abdeckung.
Materialdaten der Aufnahme 18364_22187_1804484 werden anhand lokaler Position,
Tiefe und Flächenausrichtung zugeordnet. Andere Flächen verwenden Mesh-Texturen.
Beleuchtung nutzt die Live-Sonnenrichtung, gespeicherte Lichtprofile und
Pfadverfolgung. Die Sternengröße außerhalb des Referenzsystems ist geschätzt.
Die Außenwelt und das HUD zeichnet das Spiel. Die kleinen Displays nutzen
gespeicherte Texturdaten. Ihre Live-Animation ist nicht garantiert.
Bei fehlender Zuordnung oder längerem Ausfall des Workers greift der Rückfall
auf das Spiel. Die 33 Meshes decken keine beliebigen Schiffe oder alle späteren
Effekte ab. Der Live-Pfad benötigt die bestehenden lokalen DOT-Archive.
