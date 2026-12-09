# Intelligent Melody Engine – Analyse und technischer Vorschlag

Stand 09.12.2026. Nur Analyse und Plan, noch kein Code. Umsetzung erst nach Freigabe.

## 1. Was es schon gibt

| Bestand | Wo | Was es kann | Bezug zur Melody Engine |
|---|---|---|---|
| Modul **Dialog**, Modus „Gegenstimme live“ | `Dialog.h` `counterNote`, `runDialog` | Zu der gehaltenen Taste läuft auf einem Raster eine zweite Stimme, bewertet nach Skala, Schrittgröße und Gegenbewegung | Kleine Vorstufe der Echtzeit-Interpretation, aber rastergetaktet statt anschlaggesteuert |
| Modul **Dialog**, Modus „Antwort“ | `Dialog.h` `respond` | Erkennt eine Phrase nach einer Pause und antwortet mit 13 Antwortarten (Umkehrung, Krebs, Fraktal-DNA …) | Vorstufe der Phrase Intelligence, aber erst nach der Phrase, nicht während des Spiels |
| „Eigene Noten hören“ (`dlgThru`, `voicesThru` …) | Prozessor, Ausgabe | Originalnoten durchlassen oder unterdrücken | Entspricht ORIGINAL bzw. dem Unterdrücken bei INTERPRETATION |
| Akkordfolge | `getProgression`, `progRootAtBeat` | Grundton der Akkordfolge an jeder Song-Position, auch wenn das Akkord-Modul nicht aktiv ist (so arbeitet „Bass folgt der Akkordfolge“) | Harmonischer Kontext inkl. nächstem Akkord, ohne die Akkordseite zu verändern |
| Bewertung | `ChordScore.h`, `Theory.h`, `Scales.h` | Skalenpassung, Spannung, Stimmführung, Funktion | Bausteine für die Notenbewertung |
| Modul-Exklusivität | Parameter `module` (Generator, Kosmos, Dialog, Stimmen, Akkorde) | Immer nur ein Modul aktiv | Die Engine muss sich da einreihen |
| Sicherheit | `seqNoteOn`, `allNotesOff`, Panic/Flush | Notenlängen und Note-Off in der Ausgabe | Wird wiederverwendet |

**Fazit:** Rund ein Drittel der Idee existiert schon als Dialog. Die Melody Engine sollte diese Theorie wiederverwenden, den Dialog aber **nicht verändern** (Regel 2 und 4 der Vorgabe).

## 2. Empfohlene Architektur

- **Eigenes Modul „Melodie“**, hinten in der Modul-Liste angehängt. Eigene Seite, eigene Parameter mit Präfix `me`. Standard aus. Alte Projekte bleiben unverändert.
- **Kern plattformunabhängig** in `src/core/MelodyEngine.h`, ohne JUCE, voll testbar wie die anderen Kerne:
  - `Context`: Grundton, Skala, Akkord jetzt, nächster Akkord, Beat-Position, Takt.
  - `Gesture`: letzte Anschläge (Intervalle, Richtung, Tempo, Velocity, Wiederholungen), fester Ringpuffer von 32 Noten.
  - `Memory`: Motive der letzten Phrasen (feste Größe, keine Speicheranforderung im Audio-Thread).
  - `rate(candidate)`: gewichtete Summe aus Harmonic Fit, Scale Fit, Voice Leading, Contour, Rhythmic Fit, Tension, Motif Consistency, Novelty.
  - `pick`: kontrollierte Auswahl mit Seed (wie in `ChordScore::pick`).
- **Prozessor**: nur eine neue Funktion `runMelodyEngine` plus eine reine Lese-Hilfe `progChordAtBeat` (Akkordtöne statt nur Grundton). Keine bestehende Funktion wird geändert.
- **Note-Off-Verwaltung**: feste Tabelle Eingangsnote → erzeugte Noten. Note-Off der Taste beendet genau ihre erzeugten Noten. Verzierungen haben feste Längen. Moduswechsel, Stop und Panic beenden alles.

## 3. Was technisch geht – und was nicht

1. **Echtzeit heißt: Entscheidung beim Anschlag.** Die Engine kennt nur, was schon gespielt wurde, nicht die nächste Taste. „Vorausschauen“ ist nur auf die **Akkordfolge** möglich, die ist bekannt.
2. **Look-ahead als Option**: Die Ausgabe kann bewusst um ein Raster (z. B. 1/16) verzögert werden. Dann sieht die Engine eine Note mehr Kontext. Das kostet hörbare Verzögerung, daher abschaltbar, Standard aus.
3. **Zwei Ebenen ohne eigenen Thread**: Die Analyse ist klein (32 Noten). Sie läuft im Audio-Thread mit festen Puffern, ohne Speicheranforderung. Ein zweiter Thread brächte Synchronisationsrisiko ohne Nutzen. Messung der CPU-Zeit ist Teil der Tests.
4. **Bereits gespielte Noten werden nie geändert.** Die Phrasenebene beeinflusst nur die Gewichte der nächsten Entscheidungen.
5. **Reproduzierbarkeit**: Gleiche Eingabefolge + gleicher Seed + gleiche Einstellungen = gleiche Ausgabe. Prüfbar mit festen MIDI-Testfolgen im Kern-Test.
6. **Live = Export**: Ein „Performance Capture“ schreibt Original und Ergebnis als MIDI (1 oder 2 Spuren), aus denselben Ereignissen, die live gespielt wurden.
7. **Keine KI aus der Cloud**: rein regelbasiert und mathematisch, wie der Rest des Plugins.

## 4. Phasenplan (jede Phase einzeln freigeben)

**Phase 1 – Fundament**
- Kern `MelodyEngine.h` mit Context, Gesture und einfacher Bewertung.
- Modul „Melodie“, die drei Eingabemodi ORIGINAL / INTERPRETATION / COMBINATION (Duplikate unterdrückt).
- Note-On/Off-Tabelle, Stop, Panic, Moduswechsel ohne hängende Noten.
- Tests: feste Testfolgen (C-Dur, Moll, Akkordwechsel, schnelle Läufe, Tonwiederholung, große Sprünge, überlappende Noten), Regression identisch.

**Phase 2 – Musikalische Intelligenz**
- Volle Bewertung mit 8 Kriterien, die 8 Regler, Probability mit Seed.
- PRESERVE / INTERPRET / TRANSFORM als Voreinstellungen der Gewichte.

**Phase 3 – Phrasen-Intelligenz**
- Gesten erkennen (Lauf auf/ab, Tonwiederholung, Sprung, Akzent, Phrasenende).
- Gedächtnis, Motiv-Wiederholung, Umkehrung, Fortsetzung, nächster Akkord.
- Seite fertig mit Piano-Roll-Vorschau (Original und Ergebnis farblich getrennt), Capture/Export.

**Phase 4 – Kreative Entwicklung**
- Fraktal- und Chaos-Anbindung, Matrix/LFO-Ziele, erweiterte Transformationen, Optimierung.

## 5. Offene Entscheidungen

1. Eigenes Modul „Melodie“ (empfohlen) oder vierter Modus im Dialog?
2. Look-ahead als abschaltbare Verzögerung, Standard aus – einverstanden?
3. Start mit Phase 1 in diesem Umfang?
