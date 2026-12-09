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

---

# Erweiterung: Voice-to-Melody (Summen → MIDI) – Analyse und Architektur

Stand 09.12.2026. **Nur Planung, keine Implementierung.** Phase 1 der Melody Engine bleibt davon unberührt.

## 1. Ausgangslage im Plugin (geprüft im Code)

- FractalKeys ist ein **Instrument** (`IS_SYNTH`, AU-Typ `MusicDevice`) mit **nur einem Stereo-Ausgang** und **keinem Audio-Eingang** (`BusesProperties().withOutput(...)`).
- Der Audio-Puffer wird heute nur geleert und für die Vorhör-Funktion genutzt.
- **Ein Mikrofonsignal kommt also heute gar nicht im Plugin an.** Ohne Änderung der Bus-Konfiguration ist Voice-to-Melody nicht möglich. Eine Funktion, die nur grafisch existiert, wäre wertlos.

## 2. Wege, wie die Stimme ins Plugin kommt

| Weg | Wie | Vorteile | Risiken |
|---|---|---|---|
| **A1: Sidechain-Eingang** (empfohlen für live) | Optionaler Audio-Eingang „Mikrofon“ (standardmäßig inaktiv). In der DAW eine Audiospur mit Mikrofon als Sidechain auf FractalKeys routen. | Echtes Live-Einsingen, sample-genau zur Song-Position. | Ändert die Bus-Konfiguration: Das muss vor einer Freigabe in **Cubase (VST3)** und **Ableton 12 (VST3 und AU)** mit **alten Projekten** getestet werden. Sidechain bei Instrumenten unterstützt nicht jeder Host gleich gut; in Cubase gängig, in Ableton noch zu prüfen. |
| **A2: Audiodatei hineinziehen** (empfohlen als erster Schritt) | Gesummte Aufnahme in der DAW machen und die WAV-Datei auf FractalKeys ziehen. | Funktioniert in jedem Host, ändert nichts am Audio-Bus, kein Risiko für alte Projekte. | Nicht live; ein Zwischenschritt in der DAW. |
| A3: Mikrofon direkt öffnen | Plugin öffnet selbst ein Audiogerät. | – | **Nicht empfohlen:** konkurriert mit dem Audiotreiber des Hosts; auf dem Mac hängt die Mikrofon-Erlaubnis an der DAW, nicht am Plugin. Unzuverlässig. |

Die **Auswahl des Mikrofons** passiert immer im Host (Spur-Eingang). Ein Plugin kann keine Hardware-Eingänge auswählen. FractalKeys zeigt Pegel und Signal an.

## 3. Trennung Audio ↔ Analyse ↔ MIDI (keine Latenz für die normale MIDI-Eingabe)

1. **Audio-Thread:** kopiert bei laufender Aufnahme nur Samples (Mono-Mix) in einen vorab angelegten Puffer. Keine Analyse, keine Speicheranforderung. Die MIDI-Verarbeitung bleibt unverändert und unverzögert.
2. **Analyse-Thread (Hintergrund):** startet nach STOP und arbeitet offline auf der Aufnahme: Tonhöhe, Noten, Rhythmus. Die Oberfläche zeigt den Fortschritt.
3. **Ergebnis:** eine Notenliste (Start, Länge, Tonhöhe, Velocity, Sicherheit), getrennt gespeichert als:
   - **Original-Audio**,
   - **erkannte MIDI-Melodie**, unverändert,
   - **bearbeitete Version**.

   Das Original ist jederzeit wiederherstellbar.

## 4. Tonhöhenerkennung (monophone Stimme)

- **Verfahren: YIN mit pYIN-Glättung.** YIN liefert pro Analysefenster (ca. 40 ms, Schritt ca. 5 ms) Tonhöhe und Periodizität. Eine Viterbi-Glättung über die Kandidaten (pYIN-Prinzip) verhindert Oktavsprünge.
  - Gut geeignet für Summen und Gesang.
  - Ohne fremde Bibliotheken umsetzbar, als testbarer Kern ohne JUCE.
- **Noten statt Zittern:**
  - Tonhöhe in Cent, Medianfilter.
  - Neue Note erst bei stabiler Abweichung über ca. ±60 Cent für mindestens ca. 70 ms (Hysterese).
  - Mindestlänge einer Note.
  - **Vibrato** wird gemittelt (Median der Note).
  - **Portamento/Gleiten** zählt zur Zielnote.
  - Lange Töne bleiben eine Note.
- **Notenanfang und -ende:**
  - Pegelhüllkurve mit adaptivem Rauschgate.
  - Eine neue Silbe auf gleicher Tonhöhe (Pegeleinbruch + Wiederanstieg) wird als neuer Anschlag erkannt.
  - Pausen = stimmlos oder unter dem Gate.
- **Atem und Geräusche:** Niedrige Periodizität (YIN-Wert) und hohe spektrale Flachheit gelten als stimmlos und werden ignoriert. Das Gate passt sich an das Grundrauschen der ersten Sekunden an.
- **Velocity:** aus dem Pegel der Note.
- **Optional:**
  - Quantisierung (Raster, Stärke),
  - Einrasten in Tonart und Skala,
  - Ausrichtung am Akkord.

  Alles abschaltbar. Das Unverarbeitete bleibt immer erhalten.
- **Tests:** synthetische Signale mit festen Tönen, Vibrato ±50 Cent, Glissando, Rauschen und Atem-Rauschstößen, dazu einige echte Summ-Aufnahmen als Referenz.

## 5. Zusammenarbeit mit `MelodyEngine.h`

- Die Transkription liefert eine Notenliste. Sie ist **Material**, keine Live-Eingabe.
- Die Engine kann diese Liste offline durchspielen, so deterministisch wie live. Gleiche Einstellungen und gleicher Seed ergeben gleiches Ergebnis.
- Die Akkorde kommen aus derselben Kontext-Funktion wie in Phase 1 (`Context`, Akkordfolge).
- PRESERVE, INTERPRET und TRANSFORM (Melody Engine Phase 2) wirken auf eingesummte Melodien genauso wie auf das Keyboard. Die **Stärke** ist ein Regler.
- Motiv-, Intervall- und Rhythmusanalyse (Melody Engine Phase 3) arbeiten auf derselben Notenliste. Voice-to-Melody **braucht** deshalb für Phase D die Phasen 2 und 3 der Engine.

## 6. Speicher und CPU (Schätzung)

- **Aufnahmepuffer:** max. 60 s Mono, 48 kHz, float ≈ **11,5 MB**, einmal beim Aktivieren angelegt.
- **Analyse:** offline im Hintergrund. 30 s Summen dauern geschätzt **unter einer Sekunde** auf einem aktuellen Rechner. Im Audio-Thread entsteht **keine** zusätzliche Last außer dem Kopieren.
- **Speichern im Projekt:** Rohaudio würde den Projektzustand stark vergrößern (30 s ≈ 2,9 MB als 16 Bit). **Entscheidung nötig:**
  - (a) Audio als eigene Datei neben dem Preset oder Projekt,
  - (b) komprimiert im Zustand,
  - (c) nur die MIDI-Melodie speichern, Audio verwerfen.

## 7. Phasen (jede einzeln testbar und freizugeben)

| Phase | Inhalt | Voraussetzung |
|---|---|---|
| **A0** | Audiodatei (WAV/AIFF) hineinziehen → Aufnahme-Objekt; Wellenform-Anzeige | keine (ändert keinen Bus) |
| **A** | Sidechain-Eingang „Mikrofon“, RECORD/STOP, Pegel/Monitoring | Freigabe der Bus-Änderung **nach** Host-Tests in Cubase und Ableton mit alten Projekten |
| **B** | Tonhöhenerkennung + Transkription (Kern ohne JUCE, Testsignale) | A0 oder A |
| **C** | Piano-Roll-Vorschau, Korrektur (Tonhöhe, Länge), Quantisierung, Skala, Vergleich Original/bearbeitet, MIDI-Export | B |
| **D** | PRESERVE/INTERPRET/TRANSFORM, Varianten A–D, Probability, Lock, Motive | Melody Engine Phase 2 und 3 |

Spätere Erweiterungen (geplant, nicht terminiert): Akkordvorschläge aus der Melodie, zweite Stimme / Gegenmelodie, chromatische Durchgangstöne, Stile, Fraktal-Transformationen.

## 8. Offene Entscheidungen

1. Reihenfolge: zuerst A0 (Datei, kein Risiko) und B, danach A (Sidechain)? **Empfehlung: ja.**
2. Speichern der Original-Aufnahme: (a), (b) oder (c)?
3. Darf der optionale Sidechain-Eingang später überhaupt angelegt werden (Bus-Änderung)? Entscheidung erst nach den Host-Tests.
