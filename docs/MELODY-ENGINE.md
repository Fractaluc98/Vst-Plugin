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

---

# Phase 1 – Festlegung vor der Implementierung (09.12.2026)

## Ausgangsstand

| | |
|---|---|
| Zweig | `dev/melody-engine` (neu, von `main` abgezweigt) |
| Basis-Commit | `0bfbbea` „Doku: Melody Engine – Analyse und Vorschlag (noch kein Code)“ |
| Arbeitsverzeichnis | sauber, keine offenen Änderungen; `main` = Remote-Stand, CI grün |
| Regel | Der Zweig wird nicht ohne Freigabe nach `main` übernommen. |

## Entscheidungen des Nutzers

- Eigenes Modul „Melodie“, hinten an die Modul-Liste angehängt, standardmäßig aus, unabhängig vom Dialog.
- Look-ahead in Phase 1 nicht enthalten: Die Verarbeitung ist verzögerungsfrei.
- Phase 1: Grundarchitektur, drei Eingabemodi, Note-On/Off, gleichzeitige Noten, Akkordwechsel, Trennung Original/erzeugt, Aktivieren/Deaktivieren.

## Die drei Eingabemodi (verbindlich)

Grundsatz für alle Modi: **Alles wird im Moment des Anschlags entschieden.** Es gibt keine Verzögerung und keine zeitgesteuerten Noten. Jede ausgegebene Note gehört zu genau einer gehaltenen Taste und endet, wenn diese Taste losgelassen wird.

„Original“ heißt: die gespielte Note so, wie der globale Tasten-Modus sie abbildet. Standard ist „Aus“, dann ist sie unverändert.

### ORIGINAL

| Originalnote | durchgelassen, unverändert, mit unveränderter Velocity |
|---|---|
| Erzeugte Note | keine |
| Zweck | Referenz und Vergleich |

### INTERPRETATION

| Originalnote | **unterdrückt**, sie wird nie ausgegeben |
|---|---|
| Erzeugte Note | genau **eine** pro Anschlag, Velocity = gespielte Velocity, Oktave = Regler „Oktave Melodie“ |

Die erzeugte Note wird beim Anschlag aus diesen Informationen bestimmt:
- gespielte Note (Nähe zur Eingabe),
- Richtung gegenüber der vorigen gespielten Note (Kontur bleibt erhalten: aufwärts bleibt aufwärts, Tonwiederholung bleibt Tonwiederholung),
- vorige erzeugte Note (Stimmführung),
- Skala,
- Akkord der Akkordfolge an genau dieser Song-Position.

Ohne Akkordfolge zählt nur die Skala. Ist kein erlaubter Ton frei, bleibt die Taste stumm. Das ist praktisch ausgeschlossen, wird aber nie durch eine doppelte Note ersetzt.

### COMBINATION (Kombination)

| Originalnote | durchgelassen, Velocity × Regler „Anteil Original“ |
|---|---|
| Erzeugte Note | eine pro Anschlag wie bei INTERPRETATION, Velocity × „Anteil Melodie“ |

- Die erzeugte Note ist nie dieselbe Tonhöhe wie das eigene Original.
- Sie ist nie eine Tonhöhe, die die Engine gerade schon spielt.
- Sekunden zum Original werden vermieden, damit Terzen, Quarten oder Quinten entstehen (Stimmenverteilung).
- Steht ein Anteil auf 0, wird dieser Strom gar nicht gesendet.

## Gemeinsame Regeln

1. **Gleichzeitige Tasten:** Jede Taste hat ihr eigenes Notenpaar. Eine erzeugte Tonhöhe wird nie doppelt belegt. Trifft ein Original auf eine Tonhöhe, die schon klingt, wird sie nicht neu angeschlagen. Sie klingt, bis beide Tasten los sind (gemeinsame Zählung der bestehenden Ausgabe).
2. **Dieselbe Taste ohne Note-Off erneut:** Das alte Paar wird zuerst beendet.
3. **Akkordwechsel bei gehaltener Taste:** Klingende Noten bleiben unverändert, nichts wird rückwirkend geändert. Der nächste Anschlag nutzt den neuen Akkord.
4. **Alles beenden:** Bei Wechsel des Eingabemodus, Modulwechsel, PANIC, Host-Reset (Stop/Start) und Laden eines Presets oder Projekts enden alle Noten der Engine sofort. Gehaltene Tasten bleiben danach still, bis sie neu angeschlagen werden.
5. **Ohne laufende DAW:** Der erste Anschlag nach einer Pause von mindestens 2 Takten startet die Akkordfolge beim ersten Akkord.
6. **Reproduzierbar:** Gleiche Tastenfolge, gleiche Einstellungen und gleicher Seed ergeben ab einem Rücksetzpunkt (Punkt 4 oder Aktivieren) dieselben Noten. Der Seed entscheidet in Phase 1 nur bei Gleichstand.
7. **Live = Export:** Aufgezeichnet wird, was tatsächlich gesendet wurde, also dieselben Ereignisse. Der Export schreibt die letzte Aufnahme (ab dem ersten Anschlag nach einer Pause von 2 Takten) als Spuren „Original“ und „Melodie“.

## Technik in Phase 1

- Kern `src/core/MelodyEngine.h`: ohne JUCE, feste Arrays, keine Speicheranforderung, keine Sperren.
- Akkordinformation: aus den Atomics der Akkordfolge (`progData`, `progLen`), ohne Oberfläche und ohne Speicheranforderung. Die Akkordformen werden einmal beim Start als Tabelle berechnet.
- Aufnahme für den Export: fester Puffer aus Atomics (lock-frei); die Oberfläche liest mit Generationszähler.
- Ausgabe über die bestehende Ausgabeschicht (`directNoteOn/Off` mit Zählung je Tonhöhe), damit PANIC und Modulwechsel wie überall greifen.
