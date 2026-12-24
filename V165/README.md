# EDPT V16.5 – Stationsbeleuchtung und Bildqualität

Elite und bisherigen Worker beenden. LiveAktivieren.cmd starten, danach RayReconstruction.cmd und Elite. Im Cockpit F10 und F11 verwenden. F11 schaltet den Ersatz aus. Zum Rückwechsel nach Beenden von Spiel und Worker ZurueckZuV164.cmd ausführen und den Worker aus V164 starten.

## Bildaufbau

- Das 2560 × 1440 große Tiefen- und Materialgitter filtert vier benachbarte Werte der 4K-Eingabe. Tiefen- und Normalengrenzen verhindern, dass Farben über Objektkanten laufen. Ungültige Dreiecke und Tiefensprünge ab acht Prozent bleiben ausgeschlossen.
- Die Messung des ersten Lichtziels folgt V147. Sie subtrahiert die linearen Werte vor den erkannten Licht-Draws von denen danach. Die Hälfte der positiven Differenz fließt an dynamischen DXR-Treffern und auf Folgepfaden ein. Emission und Lichtdifferenz werden getrennt als RGB9E5 übertragen. Es gibt keine Überblendung zweier fertiger Bilder.
- 16 × 9 Winkelbereiche liefern gemessene Stationsstrahler mit DXR-Sichtbarkeit, eine Näherung für indirektes Licht und Streuung. Die vollständigen Punkt- und Spotlichtlisten von V147 sind noch nicht übertragen.
- Vier versetzte DXR-Durchläufe je dynamischem Frame mit DLSS Quality und Ray Reconstruction auf 3840 × 2160. Der letzte Sichtbarkeitstest läuft separat in 4K. Das Spiel liefert den fernen Himmel, Fehlstellen, die Seitenanzeigen und das HUD. Der 4K-Rückweg nutzt weiterhin Hauptspeicher.

## Prüfen

Live165.log meldet Welt 356 für die GPU-Übergabe, 352 für den CPU-Rückfall und 0 ohne dynamisches Gitter. In edpt_compositor_v75.log bedeutet V165 light=1, dass der Lichtpass erfasst wurde. Die GPU-Zeit umfasst die vier Durchläufe und die Ausgabe, jedoch nicht den gesamten Szenenaufbau.

Das Replay verwendet lokale Stationsdaten aus V140 und getrennt aufgezeichnete Kameraposen. Nur im Test wird Geometrie unter zehn Metern entfernt. Die Vorschau zeigt die Worker-Ausgabe vor dem nativen HUD und der finalen Farbwiedergabe. detail.png zeigt links einen vergrößerten Ausschnitt vor RR und rechts das 4K-Ergebnis. Binaries und Aufnahmen sind nur im lokalen Testpaket enthalten.
