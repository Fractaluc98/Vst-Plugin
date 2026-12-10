# GEOMETRY ENGINE – Forschungsgrundlage und Stand

Stand 10.12.2026. Modul: **KOSMOS → GEOMETRIE**. Kern: `src/core/StarGeometry.h`, Tests: `tests/stargeometry_test.cpp`.
Oberfläche: `src/GeometryView.h`.

## 1. Quellen und Urheber

- **Methode/Idee:** Áureo Puerta Carreño, venezolanischer klassischer Gitarrist und Komponist, „The Secret Pattern of Music“ (Video zeigt „a discovery by Áureo Puerta Carreño, 2017“).
  - Laut einem Porträt bei FIU Caplin News entdeckte er die Methode, als er Tonleitern auf Kästchenpapier schrieb und bemerkte, dass jede Skala ein geometrisches Muster bildet.
- **Grundlage dieser Umsetzung:** das Video „The Flower of Life is hidden in the chromatic scale“ (Kanal thesecretpatternofmusic). Lucas hat eine Bildschirmaufnahme bereitgestellt.
- **Etablierte Theorie zum Vergleich:**
  - Tonnetz (Euler 1739, Riemann)
  - neo-Riemannsche Transformationen (Cohn)
  - Stimmführungs-Geometrie (Tymoczko, *A Geometry of Music*, 2011)
  - Intervallzyklen und Umkehrung (Mengenlehre der Tonklassen)
- **Keine Daten, Grafiken oder Texte** aus dem Video oder von Carreño übernommen. Konstruktion, Formeln und Code sind eigene Herleitung aus dem gezeigten Bildablauf.

## 2. Konstruktion (eigene Herleitung, mit Tests bewiesen)

**Raster und Wicklung:**
- Sechseck-Raster mit Spitzen links und rechts, axiale Koordinaten (q, r).
- Die chromatische Tonleiter wird **aufsteigend aufgewickelt**, eine Note pro Sechseck.
- **Umlauf k** ist der Umriss eines sechszackigen Sterns:
  - 12 Ecken `k·d[e]` (e = 0…11, im Wechsel innere Ecke und Zacke, 30°-Schritte ab „unten“ gegen den Uhrzeigersinn)
  - zwischen zwei Ecken jeweils k Schritte
- Zelle von Umlauf k, Kante e, Position j: **p = k·d[e] + j·(d[e+1] − d[e])**, **Ton = (e·k + j) mod 12**.
- **Umlauf 1** (wie im Video): C, D♭, D, E♭, E, F, G♭, G, A♭, A, B♭, B rund um das Zentrum.
- Umlauf k hat 12·k Zellen. **24 Umläufe = 12·(1+…+24) = 3600 Zellen**; jeder der 12 Töne kommt genau **300-mal** vor (geprüft).
- Die Wicklung ist lückenlos (jede Zelle grenzt an die vorige) und steigt immer um einen Halbton (geprüft).
- **Lage einer Zelle:** In jedem 30°-Sektor gilt p = a·d[e] + b·d[e+1]. Die Determinante ist immer ±1, damit ist die Zerlegung ganzzahlig und eindeutig, und der Ton ist e·a + (e+1)·b. Das Muster ist also **stückweise linear**: in jedem der 12 Sektoren ein eigenes regelmäßiges Gitter.

## 3. Was daraus folgt

| Aussage | Status |
|---|---|
| Auf dem Strahl vom Zentrum in Richtung e steigt der Ton je Umlauf um **genau e Halbtöne** → die **12 Mutter-Sequenzen**: Unisono (0), chromatisch (±1), Ganzton (±2), vermindert (±3), übermäßig (±4), Quarten (5), Tritonus (6), Quinten (7) | bewiesen (Formel), getestet |
| Alle Ecken von Umlauf 12 und 24 sind C | bewiesen, getestet |
| **Blume des Lebens:** 19 Kreise mit Radius 12 Umläufe (Zentrum, 6 × R, 6 × 2R, 6 × √3·R); **alle Mittelpunkte sind C** | bewiesen, getestet |
| **Dur-Dreiklänge auf dem Quinten-Strahl:** Grundton x liegt bei Zelle i = 7x mod 12; der Akkord sind die Zellen i, i+4, i+1 | eigene Herleitung, getestet |
| **Moll-Dreiklänge auf dem Quarten-Strahl:** i = 5x mod 12; Zellen i, i+3, i−1 | eigene Herleitung, getestet |
| **Spiegelachse** (senkrecht, Unisono–Tritonus): jede Zelle geht auf die Zelle mit dem Ton −x. Das ist die **Umkehrung um C**: Quinten ↔ Quarten, aufwärts ↔ abwärts, **Dur ↔ Moll** (C-Dur → f-Moll; entspricht „negativer Harmonie“) | bewiesen, getestet |
| Drehung um 60° verschiebt jede Richtung um 2 (also das Intervall des Strahls um 2 Halbtöne) | getestet |
| „Alle Gesetze der Harmonie sind in der Blume des Lebens enthalten“ (Aussage im Video) | **Interpretation**, kein musikalisches Gesetz. Belegt ist nur, dass die Intervallzyklen und Dreiklänge geometrisch abbildbar sind; das gilt für jede Anordnung, in der die Intervalle geordnet liegen (auch Tonnetz, Quintenzirkel) |
| Philosophisch-spirituelle Deutungen der Blume des Lebens | nicht Teil der Engine |

**Torus (noch nicht umgesetzt):** Tonklassen sind zyklisch (mod 12). In jedem Sektor ist das Gitter linear in zwei Richtungen (e, e+1). Fasst man Zellen mit gleichem Ton zusammen, entsteht ein Torus, wie beim Tonnetz (Quinten × große Terzen). Geplant für Paket 2.

**Skalen und Intervallzyklen:**
- Ganzton-Strahl = Ganztonleiter
- vermindert = verminderter Septakkord (3er-Zyklus)
- übermäßig = übermäßiger Dreiklang (4er-Zyklus)
- Quinten/Quarten = Quintenzirkel

Diatonische Skalen liegen als 7 aufeinanderfolgende Zellen des Quinten-Strahls (eigene Ergänzung, nicht im Video).

## 4. Was in der ersten Testversion wirklich drin ist

| Funktion | Status |
|---|---|
| Blume des Lebens, 19 Kreise, mathematisch exakt, Mittelpunkte auf C | ✅ |
| Chromatisches Sechseck-Raster (3600 Zellen), Sternform, Notennamen ab Zoomstufe | ✅ |
| Ansicht Stern / Blume / Beides, Zoom (Mausrad), Verschieben (Ziehen), Drehen (Shift+Ziehen), Zurücksetzen | ✅ |
| Zelle anklicken = Ton hören + Startpunkt; Info-Zeile mit Ton, Umlauf und Platz 1–3600 | ✅ |
| 12 Mutter-Sequenzen als Linien ab der gewählten Zelle (bis 3 gleichzeitig), transponierbar (Startton), deterministisch | ✅ |
| Linien kombinieren: nacheinander (Frage/Antwort), gleichzeitig (mehrstimmig), verzahnt (Arpeggio) | ✅ |
| Rhythmus: gerade, Psy-Rollen K-B-B-B (Eins frei für die Kick), punktiert 3-3-2; Tempo, Töne je Linie, Notenlänge, Oktave | ✅ |
| Spiegeln (Umkehrung), Spiegelachse sichtbar | ✅ |
| Dur/Moll: 12 Dur auf dem Quinten-Strahl, 12 Moll auf dem Quarten-Strahl, als Dreieck sichtbar und hörbar | ✅ |
| In Tonart einrasten (optional) | ✅ |
| Melodie-Engine interpretiert die Phrase (Akkordfolge, Profil) | ✅ einfache Verbindung |
| Taste halten spielt die Phrase in Schleife (Taste = Grundton), Vorhören, Ziehen in die DAW | ✅ |
| Würfeln: reproduzierbare Variation aus Seed | ✅ |
| Positionen sperren, Linien verschieben/drehen als Transformation, Torus, Akkordfolgen aus Nachbarschaften, DIALOG/Motiv-Gedächtnis/Smart-Voicing-Anbindung | ❌ Paket 2 |

## 5. Technik

- Alles neu und abschaltbar; „Taste halten spielt“ steht standardmäßig auf **aus**. Die Parameter sind hinten angehängt (`gs…`).
- Die Phrase wird im GUI-Thread berechnet und über `psy::Exchange` als fester Puffer (512 Noten) an den Audio-Thread gegeben. Im Audio-Thread gibt es keine Speicheranforderung, keine Sperre und keine zusätzliche Latenz.
- Ganzzahlige Geometrie, Zufall nur über einen eigenen Ganzzahl-Generator mit Seed. Damit ist alles gleich auf Windows und Mac.
- REGDUMP ist identisch; die MIDI-Tests sind bestanden (Phrase ton- und zeitgenau, Transposition per Taste, kein Nachklingen, Export, Melodie-Engine).
