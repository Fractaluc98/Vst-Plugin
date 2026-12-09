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

# Phase 1 – Ergebnis (09.12.2026, Zweig `dev/melody-engine`, noch nicht in `main`)

## Umgesetzt

- **Modul „Melodie“** (Index 5, hinten angehängt; Standard aus) mit eigener Seite **MELODIE** in der Kopfleiste. Modul-Exklusivität wie bisher: Das Aktivieren schaltet die anderen Module aus.
- **Drei Eingabemodi**, exakt wie oben festgelegt (Original / Interpretation / Kombination).
- **Kern `src/core/MelodyEngine.h`:**
  - Note-Off-Tabelle je Taste,
  - Zählung je Tonhöhe (keine doppelte erzeugte Note),
  - Bewertung der Kandidaten: Skala, Akkordton, Nähe, Kontur, Intervall, Stimmenabstand,
  - Seed nur bei Gleichstand.
- **Akkord-Kontext:**
  - aktueller und nächster Akkord direkt aus den Atomics der Akkordfolge,
  - Akkordformen als Tabelle aus dem Konstruktor,
  - Puffer vorab reserviert, also **keine Speicheranforderung und keine Sperre im Audio-Thread** und **unabhängig von der Oberfläche**.
- **Alles beenden** bei: Eingabemodus-Wechsel, Modulwechsel, PANIC, Host-Reset, Preset/Projekt laden.
- **Aufnahme der gesendeten Noten** (lock-frei) und **MIDI-Export** (Ziehen/Speichern) als Spuren „Original“ und „Melodie“.
- **Neue Parameter** (hinten angehängt): `meInMode`, `meGenOct`, `meOrigVel`, `meGenVel`, `meSeed`. INIT-Bereich „Melodie“ und Tooltips gehören dazu.

## Geänderte Dateien

| Datei | Änderung |
|---|---|
| `src/core/MelodyEngine.h` | neu (Kern) |
| `tests/melodyengine_test.cpp` | neu (Kern-Tests) |
| `src/PluginProcessor.h/.cpp` | Modul-Eintrag, Parameter, Melodie-Funktionen. In bestehenden Funktionen nur **Weichen** ergänzt: Note-On (eigener Zweig nach Dialog), Note-Off, `runSequencer` (Melodie: kein Takt-Sequencer), `allNotesOff` (Engine zurücksetzen), Blockanfang (Moduswechsel/Preset), `setStateInformation` (Reset-Anfrage), `writeMidiFile` (Melodie-Export) |
| `src/PluginEditor.h/.cpp` | Reiter MELODIE, Seite (Ansicht 10). Reiterbreiten der Kopfleiste etwas schmaler, damit MELODIE Platz hat |
| `src/Tooltips.h` | 5 Texte |
| `tools/Snapshot.cpp` | 36 MIDI-Tests im echten Processor, Screenshot `ui_29.png` |
| `.github/workflows/build.yml` | Screenshots auch von Entwicklungszweigen (Zweig `screenshots-dev`) |

**Nicht verändert:** Dialog, Akkordseite, Fill/Glide/Glitch, Generatoren, Presets.

## Tests

- **Kern:** alle 53 Kern-Tests lokal bestanden, davon neu `melodyengine_test`:
  - Masken,
  - alle drei Modi,
  - Kontur auf/ab/chromatisch/Wiederholung,
  - 5 gleichzeitige Tasten,
  - Akkordwechsel,
  - Reproduzierbarkeit,
  - Dauertest mit 20 000 zufälligen Ereignissen je Modus,
  - Randtöne.
- **MIDI-Tests (CI, echter Processor):** alle bestanden, darunter:
  - Original unverändert inkl. Velocity,
  - Interpretation genau eine Note in der Skala,
  - Kombination mit Velocity 80/100 und Anteil 0 = nicht gesendet,
  - 5 Tasten, Loslassen in anderer Reihenfolge,
  - gleiche Taste ohne Note-Off,
  - Umschalten / Modulwechsel / PANIC / Preset laden bei gehaltenen Tasten: sofort still, danach kein ungewolltes Note-Off,
  - Akkordwechsel mit gehaltener Note (bleibt) und neuem Anschlag (neuer Akkord),
  - je Modus: gleiche Darbietung zweimal identisch und **Export = exakt die gesendeten Noten** (Tonhöhe, Start, Länge, Velocity).
- **Regression:** REGDUMP identisch mit der Referenz.
- **Build:** Windows (VST3) und Mac (VST3 + AU) erfolgreich.

## Bekannte Grenzen von Phase 1

- Die Interpretation ist bewusst eine **harmonische Korrektur mit Konturerhalt**. In der Skala gespielte Töne bleiben meist, wie sie sind. Die eigentliche „Intelligenz“ (8 Regler, PRESERVE/INTERPRET/TRANSFORM, Motive) ist Phase 2 und 3.
- Die Akkord-Zeitachse ist die von „Bass folgt der Akkordfolge“, mit den Längen des ersten Durchlaufs.
- Trifft ein Original auf eine Tonhöhe, die schon klingt, wird sie nicht neu angeschlagen (gemeinsame Zählung der Ausgabe).
- Host-Automation des Parameters „Aktives Modul“: Durch den neuen Eintrag verschiebt sich der normierte Wert. Projekte selbst laden korrekt.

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


---

# Gesamtübersicht Melody Engine (Stand 09.12.2026)

| Bereich | Status |
|---|---|
| **Phase 1 – Fundament** (Modul, 3 Eingabemodi, Note-On/Off, Polyphonie, Akkordwechsel, Aktivieren/Deaktivieren, Export) | **freigegeben und umgesetzt** auf `dev/melody-engine`, wartet auf deine Prüfung; nicht in `main` |
| Phase 2 – Musikalische Intelligenz (8 Regler, PRESERVE/INTERPRET/TRANSFORM, Probability mit Seed) | geplant, **nicht freigegeben** |
| Phase 3 – Phrasen-Intelligenz (Gesten, Gedächtnis, Motive, nächster Akkord, Piano-Roll-Vorschau) | geplant, **nicht freigegeben** |
| Phase 4 – Kreative Entwicklung (Fraktal/Chaos, Matrix/LFO, Optimierung) | geplant, **nicht freigegeben** |
| Look-ahead (abschaltbare Verzögerung) | geplant für nach Phase 1–2, **nicht freigegeben**, Standard aus |
| Voice-to-Melody A0 (Audiodatei hineinziehen) | geplant, **nicht freigegeben** |
| Voice-to-Melody A (Sidechain-Mikrofon) | geplant, **nicht freigegeben**; Bus-Änderung braucht vorher Host-Tests |
| Voice-to-Melody B (Tonhöhe → MIDI) | geplant, **nicht freigegeben** |
| Voice-to-Melody C (Korrektur, Quantisierung, Vergleich, Export) | geplant, **nicht freigegeben** |
| Voice-to-Melody D (PRESERVE/INTERPRET/TRANSFORM, Varianten, Lock) | geplant, **nicht freigegeben**; braucht Phase 2 und 3 |

---

# Voice-to-Melody A0 + B – Ergebnis (09.12.2026, Zweig `dev/voice-to-melody`)

Freigegeben vom Nutzer: A0 (WAV-Import, Audioverwaltung) und B (Tonhöhenerkennung, Transkription).

## Zweige

| Zweig | Inhalt | Test-Download |
|---|---|---|
| `main` | Hauptstand (unverändert, Inhalt = `0bfbbea`) | Release „neueste-version“ |
| `dev/melody-engine` | Melody Engine Phase 1 | Release „test-melody-engine“ |
| `dev/voice-to-melody` | baut auf `dev/melody-engine` auf, dazu A0 + B | Release „test-voice-to-melody“ |

## Umgesetzt

- **Import:** WAV, AIFF und FLAC (jede Abtastrate, Mono/Stereo) per Ziehen aufs Plugin oder über „WAV laden …“. Maximal 2 Minuten.
  - Läuft komplett im **Hintergrund-Thread**.
  - Wandelt auf Mono mit 16 kHz (Tiefpass gegen Aliasing).
- **Tonhöhenerkennung** (`src/core/VoiceTranscribe.h`, ohne JUCE):
  - YIN mit bis zu 5 Kandidaten je 5-ms-Fenster und Viterbi-Glättung (pYIN-Prinzip, gegen Oktavfehler),
  - adaptives Rauschgate,
  - Atem gilt als stimmlos.
- **Transkription:**
  - Medianfilter,
  - Ausgleich der Gesamtstimmung,
  - neue Note erst ab 0,6 Halbtönen für mindestens 70 ms (Vibrato bleibt eine Note),
  - Gleiten gehört zur Zielnote,
  - Silben auf gleicher Tonhöhe über Pegel-Einbruch,
  - Mindestlänge 60 ms,
  - Velocity aus dem Pegel,
  - Sicherheit je Note.
- **Gleiche Engine für das Mikrofon:** Später wird `FrameAnalyzer` Fenster für Fenster aus dem Sidechain gefüttert. Die Glättung läuft dann mit festem Nachlauf. Nichts muss doppelt entwickelt werden.
- **Anzeige** auf der Seite MELODIE, Bereich „STIMME → MIDI“:
  - Wellenform, Tonhöhenkurve der Stimme, erkannte Noten (Deckkraft = Sicherheit),
  - Info: Länge, Noten, Stimmung, Größe im Projekt.
- **MIDI-Clip ziehen:** die erkannte Melodie als MIDI, Tempo = Host-Tempo.
- **Original verwalten:**
  - „Neu analysieren“ (ersetzt die erkannte Melodie),
  - „Original löschen“ (die Melodie bleibt),
  - Schalter „Original im Projekt speichern“.

## Speicherung im Projekt

- **Erkannte Melodie:** immer im Projektzustand (wenige KB).
- **Original:** optional, als **FLAC, Mono, 16 kHz, 16 Bit**, Base64 im Zustand.
  - Das Kodieren passiert **einmal beim Import** im Hintergrund.
  - Speichern kopiert danach nur noch einen fertigen Text. Das ist wichtig, weil Ableton den Zustand oft abfragt.
- **Presets und „Als Standard speichern“** enthalten die Aufnahme bewusst **nicht**. Sie gehört zum Projekt. Ein Preset zu laden ändert Aufnahme und Melodie nicht.
- **Gemessen** (CI, Mac):

  | Fall | Wert |
  |---|---|
  | 3,4 s Aufnahme | Zustand 68 KB, Laden 3,5 ms |
  | 2 Minuten Aufnahme | Zustand **1,05 MB**, Laden **37 ms**, Import + Analyse 11,3 s im Hintergrund |

- **Cubase/Ableton:** Beide speichern den Plugin-Zustand als Datenblock im Projekt (Ableton im .als). 1 MB ist dort unkritisch; Sampler speichern deutlich mehr. Der Zustand bleibt XML wie bisher. Ältere Projekte ohne Stimme laden unverändert, weil die neuen Einträge fehlen und nichts passiert.
- **Wiederherstellung:** Nach dem Öffnen eines Projekts sind Original, erkannte Melodie und Tonhöhenkurve wieder da. Die Kurve wird im Hintergrund neu berechnet; die gespeicherte Melodie wird nicht überschrieben.

## Tests

- **Kern** (`tests/voicetranscribe_test.cpp`, Testsignale), alle bestanden:
  - Tonfolge (Tonhöhe, Anfang ±30 ms, Länge),
  - Vibrato ±50 Cent,
  - 4 s gehaltener Ton,
  - Portamento,
  - Silben auf gleicher Tonhöhe,
  - Atem zwischen Tönen,
  - 30 Cent verstimmte Stimme,
  - lauter 2. Oberton (kein Oktavfehler),
  - G2 und A5,
  - 44,1 → 16 kHz,
  - nur Rauschen (keine Noten),
  - −30 dB leise,
  - 30 s mit 73 von 73 Noten exakt, reproduzierbar.
- **Im echten Plugin** (CI), alle bestanden:
  - WAV laden und Melodie erkennen,
  - MIDI-Export,
  - Schließen/Öffnen,
  - neu analysieren,
  - Presets ohne Aufnahme,
  - Preset laden ändert nichts,
  - „Original speichern“ aus,
  - Original löschen und neu laden,
  - Keyboard-Eingabe während der Analyse unverändert,
  - 2 Minuten mit 215 von 215 Noten exakt, < 6 MB, Laden < 2 s.
- Melody-Engine-Tests und REGDUMP unverändert grün.

## Grenzen / nächste Schritte

- **Getestet mit künstlichen Stimmsignalen.** Echte Stimmen (Konsonanten, Hauchen, Raum) müssen im Hörtest geprüft werden. Danach stimme ich die Schwellen nach (Gate, 0,6 Halbtöne, 70 ms).
- **Analysezeit:** ca. 11 s für 2 Minuten auf dem CI-Mac. Für das spätere Live-Mikrofon wird die YIN-Differenzfunktion auf FFT umgestellt (gleiches Ergebnis, deutlich schneller).
- **Phase C** (Korrektur, Quantisierung, Skala, Vergleich, Übernahme in die Engine) ist noch nicht begonnen.
