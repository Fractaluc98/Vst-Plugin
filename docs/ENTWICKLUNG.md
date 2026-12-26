# FractalKeys – Bestandsanalyse & Entwicklungsplan

Stand: Nacht vom 6. auf den 7. Dezember 2026. Sicherungsstand vor dem Ausbau: Branch `backup-vor-nacht-ausbau`.

## 1. Architektur in Kürze

- **Kern (plattformunabhängig, getestet):** `src/core/*.h` – Theorie/Skalen, Pattern, Generatoren (Lead, Bass, Schnelle Melodie), Step-Arp, Muster (Stern, Torus, Helix, Coltrane, Messiaen), Stern-Reise, Helix, Dialog, Stimmen, LFO, Export-Puffer. Jede Datei hat einen Test in `tests/`.
- **Engine:** `PluginProcessor` – ein Audio-Thread-Block sammelt eingehende Noten, ruft *einen* aktiven Sequenzer (Dialog → Stimmen → Stern-Reise/Helix → Arp → Akkordfolge → Pattern), sortiert alle Events und schickt sie durch die **Ausgabe-Buchhaltung** (`writeOutput`: jedes Note-On bekommt genau ein Note-Off, Wächter beendet verwaiste Noten, PANIC, Bypass, Host-Reset).
- **Timing:** DAW-PPQ, wenn der Song läuft, sonst freie Beat-Uhr. Sequenzer-Noten laufen über `pendingOffs/pendingOns` mit Sample-Zeitstempel.
- **GUI ↔ Engine:** Parameter über APVTS (atomar), größere Daten über SpinLock-Kopien (Pattern, Dialog-, Stimmen-, Helix-Ansicht).

## 2. Status der Bereiche

| Bereich | Status | Bemerkung |
|---|---|---|
| MIDI-Ein/Ausgang, Note-On/Off | vollständig | Buchhaltung + Wächter seit 6.12.; PANIC funktioniert |
| Pattern-Generator (Lead/Bass/Fast) | vollständig | Würfeln/Glitch/Flat/Experte/Undo/Redo/Blöcke/Verwandeln |
| Stern (8 Mutter-Skalen, ± Pol) | vollständig | Skalen-Modus Strict/Constrain/Hybrid wirkt auf MIDI |
| Torus, Coltrane, Messiaen | vollständig (als Arp-Vorrat) | klingen nur mit ARP |
| Helix | vollständig | Pitch/Rhythmic/Dual als eigener Generator |
| Stern-Reise (7 Kapitel inkl. Spiegel, Quarten→Quinten, Dur & Moll, Terz-DNA, Torus) | vollständig | Chaos/Entwickeln/Würfeln |
| ARP | vollständig | 16 Steps, Aktionen, Chance, Tempo/Oktave pro Step, Ein/Aus, Randomize/Evolve |
| Dialog / Call & Response | vollständig | Export Original/Response/Complete, 2 Spuren |
| Stimmen (5) | vollständig | Typen, Polymeter, Chance, Dichte, Chaos |
| LFO (4) + CC-Matrix (8 Slots) | vollständig | Ziele: CC, Pitchbend, Velocity, Notenlänge |
| Presets | teilweise | speichern den kompletten Zustand; **Helix-Würfel (Seed) fehlte** → behoben |
| Akkord-Rad / Tonnetz | vollständig | Akkordfolge spielbar |
| Nur visuell | – | Stern-/Torus-Bild der Muster zeigt die Struktur, die Töne kommen aber nur über den ARP; Helix-Spirale (Modus „Spirale“) ist Deko + Arp-Vorrat |

## 3. Kombinierbarkeit & Konflikte

- **Heute läuft immer genau ein Sequenzer** (Priorität Dialog > Stimmen > Reise/Helix > Arp > Pattern). Mehrere Generatoren gleichzeitig gibt es nur über die Stimmen-Seite.
- **Konfliktstellen:** gleicher MIDI-Kanal + gleiche Tonhöhe aus zwei Quellen → gelöst durch die Ausgabe-Buchhaltung (Besitzer-Zähler pro Kanal/Note). Tempo: alle Sequenzer teilen die Beat-Uhr; eigene Geschwindigkeiten nur als Raster-Werte.
- **Anpassungsbedarf:** eine Engine, die mehrere unabhängige Generatoren parallel laufen lässt (eigene Uhr-Phase, Tempo, Kanal) – neu gebaut als **Multi-Generator-Engine** (Seite GENERATOREN), ohne die bestehenden Sequenzer anzutasten.

## 4. Entwicklungsplan (Umsetzung in dieser Nacht)

1. **Analyse** (dieses Dokument) + Sicherungsstand.
2. **Musical Intelligence** (`core/Intelligence.h`): gemeinsame Tonvorrats- und Bewertungslogik (Skala / Mutter-Skala / Hybrid, Akkordtöne auf schweren Zeiten, Intervall-Bereich, Spannung, Dichte, Kreativität, Chaos, Evolution) für die neuen Generatoren.
3. **Neue Generatoren** (`core/Generators.h`): Golden Spiral, Mirror Star, Fractal Branches, Concentric Circles, Triad Generator, Dual Helix, Torus-Walk, Stern (Mutter-Skala) – jeweils mit **Output-Modi Melody / Arpeggio / Rhythm / Harmony** und eigener Logik.
4. **Eigenes Tempo pro Generator:** 1/1 … 1/64, Triolen, punktiert, frei in Hz, Multiplikator 0.25x–4x, DAW-Sync/Free, Startversatz, Phase, Swing, Humanize.
5. **Multi-Generator-Engine:** 4 Slots gleichzeitig, je ON/Mute/Solo, Velocity, Oktave, Dichte, Chance, Kreativität, Chaos, Intervall-Bereich, Output-Modus, MIDI-Kanal, Startversatz, Gate; Kombinations-Modi Independent / Follow / Response / Evolution / Layer; Master ON + globale Kreativität/Chaos/Evolution/Dichte (wirken relativ, überschreiben nichts).
6. **ARP:** neue Modi Spiegel, Umkehrung, Fraktal, Fibonacci, Spirale, Pendel, Euklid, Wahrscheinlichkeit; Pattern-Werkzeuge Umkehren, Rotieren, Spiegeln.
7. **Pattern:** Euklid-, Fibonacci-Rhythmen, Rotation, Ghost Notes, Polymeter als Verwandlungen.
8. **Dialog:** neue Antworttypen Umkehrung, Krebs (Retrograde), Komplement, Fraktal-DNA, Harmonische Antwort, Frage & Antwort.
9. **LFO:** neue Formen (Zufall, Zufall weich, Exponentiell, Logarithmisch, Stufen-Zufall, Fibonacci) und Ziele für die Generatoren.
10. **Export:** alle aktiven Generatoren als getrennte MIDI-Spuren (Drag & Drop und Speichern).
11. **Presets:** alle neuen Zustände im Preset.
12. **Tests + Build** nach jeder Phase.

## 5. Ergebnis der Nacht (7.12.2026)

Umgesetzt: Punkte 1–12 oben, dazu
- **Stimmen**: eigener MIDI-Kanal, Velocity, Mute/Solo pro Stimme, Mehrspur-Export.
- **MIDI-Eingang**: Akkorderkennung (Dur, Moll, dim, aug, sus2/4, 7, maj7, m7, m7b5, Quinte, Umkehrungen) + Grundton-Modus Erste/Tiefste/Akkord/Letzte Taste.
- **Stabilität**: Stresstest mit 4000 Zufalls-Einstellungen (Grenzwerte, Grundton 0 und 127, alle Skalen). Dabei gefunden und behoben: Endlosschleife im Kombi-Modus „Layer“ bei sehr hohen Tönen (Plugin wäre eingefroren), Stimmen-Motive außerhalb 0–127.
- **Presets**: alle neuen Regler sind APVTS-Parameter und damit im Preset/Projekt; Zufalls-Seeds (Reise, Helix, Generatoren), LFO-Zeichnung, Akkordfolge und Pattern werden als Zusatzdaten gespeichert. Bewusst nicht gespeichert: die zuletzt gespielte Dialog-Phrase und die ARP-Zwischenablage (Live-Material).
- **Evolution**: läuft dezentral – Generatoren (Evolution pro 16-Beat-Zyklus, global + pro Slot), Stern-Reise (Entwickeln), ARP (EVOLVE), Stimmen (Motiv pro Wiederholung), Dialog (Entwicklung). Eine zentrale Evolution-Engine bleibt Ausbaustufe.

Spätere Ausbaustufen: Step-Editor mit Velocity/Ratchet/Slide pro Step, frei verdrahtbare Modulationsmatrix mit Kurven, eigene Evolution-Engine für alle Bereiche, Stimmen mit eigenem Generator.

## Generator-Zentrale – gemessene Wirkung der Regler (tests/generator_journey_test.cpp)
Je Generator, Mittel über 12 Motive, Phrygisch auf F#. „Sprung“ = mittlerer Tonabstand in Halbtönen; „Abweichung“ = Anteil anderer Töne zwischen zwei Durchläufen (0 = identisch); „Akkordtöne betont“ = Anteil Grundton/Terz/Quinte auf den Schlägen.

```
Generator              | Chaos 0->100: Sprung   Abweichung | Intelligenz 0->100: Akkordtöne betont | Reise (Abschnitte)
Klassischer Stern      |  6.81 ->  7.34   0.00 -> 0.82   | 0.71 -> 0.99                         | 01234567 neuer Bereich
Torus                  |  4.89 ->  7.08   0.00 -> 0.95   | 0.66 -> 0.88                         | 01234567 neuer Bereich
Helix / Endlos         |  4.13 ->  8.36   0.00 -> 0.89   | 0.61 -> 0.93                         | 01234567 neuer Bereich
Coltrane-Dreieck       |  4.29 ->  6.17   0.00 -> 0.89   | 0.61 -> 0.95                         | 01234567 neuer Bereich
Messiaen-Modus         |  4.00 ->  6.08   0.00 -> 0.93   | 0.41 -> 0.93                         | 01234567 neuer Bereich
Stern-Reise            |  4.27 ->  6.46   0.93 -> 0.95   | 0.48 -> 0.72                         | 01234567 neuer Bereich
Mirror / Spiegel       |  3.53 ->  6.77   0.00 -> 0.83   | 0.55 -> 0.69                         | 01234567 neuer Bereich
Terz-DNA               |  4.60 ->  7.85   0.00 -> 0.92   | 0.53 -> 0.90                         | 01234567 neuer Bereich
Golden Spiral          |  2.67 ->  6.59   0.00 -> 0.85   | 0.59 -> 0.87                         | 01234567 neuer Bereich
Fractal Branches       |  3.91 ->  6.84   0.00 -> 0.84   | 0.64 -> 0.94                         | 01234567 neuer Bereich
Dual Helix             |  6.58 ->  8.92   0.00 -> 0.88   | 0.65 -> 0.94                         | 01234567 neuer Bereich
Concentric Circles     |  4.82 ->  8.89   0.00 -> 0.87   | 0.75 -> 0.96                         | 01234567 neuer Bereich
Triad Generator        |  5.41 ->  8.07   0.00 -> 0.90   | 0.59 -> 0.93                         | 01234567 neuer Bereich
generator journey ok
```
- Chaos 0 % → Abweichung 0.00 (jede Wiederholung gleich); Chaos 100 % → 0.8–0.95 und größere Sprünge.
- Intelligenz 0 → 100 % erhöht die Akkordtöne auf den Schlägen bei allen Generatoren.
- Evolution 100 %: Abschnitte 0..7 (A, A', B, B', A'', C, C', A); Abschnitt B klingt bei jedem Generator anders als A.
- Stern-Reise wechselt den Strahl pro Durchlauf (deshalb Abweichung auch bei Chaos 0).

## Akkord-Erweiterungen (Dezember 2026)
- `src/core/ChordPlus.h`: Längen (Knob, Modi, Min/Max, Raster), Spread + neue Voicings, Melodie-Optionen, Übergänge, Harmonische Reise, Variationen. Standardwerte = alter Klang.
- `src/core/ChordLibrary.h`: Melody & Chord Library (Werks-Presets = eigene Kompositionen, MIDI-Analyse inkl. Bassline-Aussortierung, Filter). Eigener Ordner `Melody-Chord-Library`, nichts gemeinsam mit den Bassline-Presets.
- `src/ChordPlusViews.h`: Voicing-Kosmos (Akkord-Seite) und Library-Browser.
- Modulation: `m{n}Pol` = Polarität pro Zuweisung (Wie LFO / Bipolar / Unipolar), Shift+Alt-Klick am Regler.
- Neue Parameter alle hinten im Layout angehängt; neue Rhythmen/Voicings hinten an die Listen angehängt; Längen-Codes 5..7 neu (passen in die 3 Bit).
- Regression: `FractalKeysSnapshot --regdump` (tools/RegressionDump.h) muss mit dem alten Stand identisch sein (Akkord-Engine, 274 Bassline-Presets, KOSMOS, GENERATOR). Tests: tests/chordplus_test.cpp, tests/library_test.cpp.

## Vergleichsbasis (Phase 0, Masterplan V1.1) – Stand 615738c

- Referenz: `tests/regression/referenz.txt` (129 Zeilen), erzeugt von `FractalKeysSnapshot --regdump` (`tools/RegressionDump.h`) auf dem Stand 615738c (macOS-CI, Release).
- Inhalt: Akkord-Engine, 274 Bass-Presets (Pattern + MIDI-Ausgabe, Töne/Zeiten und Velocity getrennt), KOSMOS (Klassisch, Stern, Torus, 4 Helix-Modi, Coltrane, Messiaen, Stern-Reise, Kosmos-Reise, 13 Geometrie-Formen, Reise mit Chaos), Generator-Zentrale (13 Karten x 4 Durchläufe), ARP (Step-Sequenzen), GENERATOR.
- Die CI erzeugt den Dump zweimal (muss identisch sein) und vergleicht ihn mit der Referenz. Eine gewollte Änderung (z. B. Bass-Velocity in Phase 1) ändert nur die jeweils betroffenen Zeilen; die Referenz wird dann bewusst und einzeln aktualisiert.
- Die Zeilen `arp.modeN` sind absichtlich alle gleich: Die alten Arp-Richtungen wirken nicht auf den Step-Arp. Zufall und Wahrscheinlichkeit sind ausgelassen (Systemzeit als Seed).
- Sicherungspunkt: Branch `backup-vor-masterplan`, Tag `vor-masterplan-v1.1` (nur lokal).

## Phase 1 (Masterplan V1.1) – Navigation, Bass-Velocity, S&H-Playhead

- Navigation: GENERATOR · KOSMOS · DIALOG · STIMMEN · AKKORDE · MATRIX · EINSTELLUNGEN (nur Reihenfolge der Reiter).
- Bass-Velocity: `psy::withFullBassVelocity` in der Ausgabe-Stufe `outputPattern` (Export und Live-Wiedergabe), für Kategorie Bassline bei jeder Rate. Normale Noten = 100 %, Rolls (2er/3er/4er) unverändert, damit ihre Rampe bleibt. Preset-Dateien und gespeicherte Pattern unverändert. LFO-Velocity-Modulation wirkt wie bisher danach.
- S&H-Playhead: `LfoScope` zeichnet bei Zufallsformen den echten Verlauf des letzten Zyklus (`lfoRawUi`, Welle vor Depth/Offset); der Punkt sitzt mit Phase und Stufen auf der Kurve.
- Tests: `tests/bassvelocity_test.cpp` (274 Presets), MIDI-Tests Bass mit/ohne Rolls und Lead unverändert. Regression: nur `bassMidi vel=` geändert (gewollt), Töne/Zeiten identisch.

## Phase 2 (Masterplan V1.1) – Design-System und Musterseite (wartet auf visuelle Freigabe)

- Neu: `src/Design.h` (Farben, Schrift, Abstände, Ecken, `Design::Look` für Regler, Tasten, Schalter, Menüs, Werte) und `docs/DESIGN.md` (Regeln).
- Angewendet nur auf die Musterseite EINSTELLUNGEN (gleicher Inhalt, neue Optik; Bereiche so hoch wie ihr Inhalt; Tasten-Texte in normaler Schreibweise). Alle anderen Seiten unverändert.
- Musterkarte aller Zustände als Screenshot `ui_26.png` (nur Test-Werkzeug).
- Tests: Kern-Tests, MIDI-Tests, Regression identisch mit der Referenz; Windows-Build grün.
- Nächster Schritt erst nach Freigabe: Design Seite für Seite in Phase 3, 5, 7 übernehmen.

## Phase 2 – Status: Design NICHT freigegeben (provisorisch)

- Der Nutzer hat das Design nicht freigegeben. EINSTELLUNGEN bleibt bis zur eigenen Designphase im provisorischen Stil; die neue Optik wird nicht auf andere Seiten übertragen. Sicherung: Branch `backup-phase-2-provisorisch`.

## Messwerkzeug (vor Phase 4)

- `tools/Metrics.h` + `FractalKeysSnapshot --metrics` (läuft in der CI): Skala, Rhythmus-Vielfalt, Überschneidungen, Reproduzierbarkeit, Variationsbreite, Spannung/Auflösung, Näherung Nachbearbeitung. Test: `tests/metrics_test.cpp`. Hörtests bleiben nötig.
- Bekannte Grenze: Stern-Reise zeigt Variationsbreite 0, weil NEU WÜRFELN dort in den ersten 8 Takten nichts ändert (Messaufbau, kein Plugin-Fehler).

## Phase 4 – Akkord-Logik

- `core/HarmonyStyles.h`: Spannung nach Akkordfunktion (modus-bezogen: z. B. ♭II in Phrygisch = höchste Spannung), Spannungsbogen, Complexity, Smart Mutation, Orgelpunkt, rhythmische Variation, 9 Harmony Styles (setzen nur Startwerte; Skala wird nicht verändert).
- Standardwerte = bisherige Akkord-Engine bit-identisch (Fingerabdruck `a95302f5eb5eeaff` im Test).
- AKKORDE: Reiter HARMONIE & STIL. Tests: `harmonystyles_test.cpp`, MIDI-Tests Orgelpunkt und Rhythmus-Variation.

## Phase 6 – Akkord-Ebene

- `core/ChordLayer.h`; Stern, Torus, Geometrie, Helix (Schalter auf der KOSMOS-Seite), Generator-Zentrale (nur Engine/Export, die Zentrale ist im Plugin derzeit nicht erreichbar). Aus = Ausgabe unverändert; an = alle Grundnoten zur selben Zeit, nur zusätzliche Töne. Tests: `chordlayer_test.cpp`, MIDI-Tests je Generator.

## Phase 7 – ARP und Piano-Roll

- ARP: Länge pro Step (`arpS*L`, 0 = globales Gate), Zeile LÄNGE unter den Steps. Der ARP hatte keine Velocity pro Step – offene Frage an den Nutzer.
- Piano-Roll-Infoleiste: Start, Ende, Länge, Tonhöhe, Velocity, Play Probability, Velocity Variance. Format v4 nur bei Nutzung (sonst exakt v3). Live pro Durchlauf neu, beim Export einmal ausgewürfelt. Tests: `arpsteplen_test.cpp`, `pattern_chance_test.cpp`.

## Phase 3 / 5 (Funktionen, ohne Design)

- Mod-Griff am Modulationsring (ziehen = Stärke, Klick = Polarität). LFO global auf der LFO-Seite, Modulation global in der MATRIX.
- AKKORDE Easy/Expert (Standard Expert = wie bisher). Matrix-Spalten und größerer Voicing-Kosmos gehören zur Designphase (Kurve und CC bleiben erhalten).

## Phase 8 (Teil 1) – Tooltips

- Ein zentrales Tooltip-Fenster (vorher wurden die vorhandenen Tooltips nie angezeigt), Ein/Aus in EINSTELLUNGEN. Haltepunkt: Liste der Regler zur Freigabe, danach die Texte.


## Phase 8 (Teil 2) – Tooltip-Texte

- Neue zentrale Liste `src/Tooltips.h` (getrennt von der Hinweiszeile `describe()`): 179 Texte, je 1–2 Sätze, an den echten Auswahlwerten geprüft. LFO 1–4 und Akkord-Ebene über Platzhalter (`lfo*`, `cl*`).
- Selbsterklärende Regler ohne Tooltip (Grundton, Skala, Kanal, Lautstärke, Velocity Min/Max, Akkordfolge spielen, Werte in ARP-Tabelle und Piano-Roll).
- Test `tests/tooltips_test.cpp`: höchstens 2 Sätze, höchstens 220 Zeichen, jede ID ist ein echter Parameter.

## Phase 7b – Velocity pro ARP-Step

- `ArpStepDef.vel` (0 = wie bisher), `ArpEvent.velocity` (< 0 = bisherige Velocity). Parameter `arpS0V`…`arpS15V` hinten im Layout angehängt, Standard 0.
- ARP-Ansicht: Zeile VELOCITY unter LÄNGE (senkrechte Balken wie beim Virus). Klick/Ziehen = Höhe, über mehrere Steps malen, Doppel-/Rechtsklick = wie bisher, Mausrad. RANDOMIZE behält die Velocity.
- Live: eigene Velocity ersetzt den Anschlag der Taste; Export (Akkordfolge/ARP): ersetzt die Standard-Velocity 0,85.
- Tests: `tests/arpstepvel_test.cpp` (Zufall, Chance, Töne, Raster und Längen identisch), MIDI-Test im CI (Standard = alle gleich, eigene Werte 127/38).

## Masterplan-Erweiterung nach den Referenz-Notizen (Vital, Surge, Odin, Stochas, Arpligner, Helm, JUCE)

Aus den Referenzen nur Prinzipien, kein Code (GPL bzw. Commons Clause). Schon vorhanden und gestrichen: Timing aus PPQ mit Sample-Zeitstempeln, Noten-Buchhaltung/PANIC, Seeds (Reise, Helix, Generatoren), Play Probability, Matrix mit Polarität, Bypass (= Stumm) und Kurve, Polymetrik (STIMMEN), LFO-Punktkurve/One-Shot/S&H, gewichtete Intervall-Wahl, CC-Ziel, getrennte Zähler im ARP (Aktionen Weiter/Zurück).

| Phase | Inhalt | Quelle | Aufwand | Risiko |
|---|---|---|---|---|
| D1 | Design-Vorschlag mit Bildern aller Seiten | Vital, Surge, Odin | mittel | keins (nur Bilder) |
| 10 | Beziehungs-Engine (Plan zuerst) | eigener Plan | groß | mittel, Standard aus |
| 11 | ARP-Zufall reproduzierbar (Hash aus Seed/Step), globaler Dichte-Regler (0 = unverändert) | Stochas | mittel | gering |
| 12 | Würfel-Modus „gewichtet“ (Grundton häufiger, eigene Tonfolgen-Länge), Standard aus | Stochas, Odin | mittel | mittel |
| 13 | LFO-Form „Step-Folge“ (Loop-Länge, Shuffle), Quellen „Wechsel“ und „Zufall pro Note“, Skalierungsquelle pro Slot | Surge, Odin | mittel | gering |
| 14 | Build-up-Kurven: LFO-Längen 16/32 Takte, Kurvenart „Treppe“ | Surge MSEG | klein | gering |
| Design | Umsetzung Seite für Seite nach Freigabe | DESIGN-NOTIZEN | groß | mittel |
| 9 | Schluss-Prüfung | – | klein | – |
| ohne Termin | eigener Synth, Live-Transpose, gemeinsame Harmonie-Spur mehrerer Instanzen | Vital, Arpligner | – | – |
| vor Verkauf | **JUCE-Lizenz klären (AGPLv3 oder kommerziell)** | JUCE | – | – |

## Phase 11 – Dichte global und reproduzierbarer ARP-Zufall

- `core/Density.h`: Zufall ohne Zustand aus (Seed, Song-Position, Zweck). Test `tests/density_test.cpp`.
- Regler „Dichte“ in der Kopfzeile (`densAll`, Standard 100 % = alles wie bisher). Dünnt alle Sequenzer-Noten aus (zentrale Ausgabe `seqNoteOn`), gleiche Zeit = gleiche Entscheidung (Akkorde bleiben zusammen), live und im Export gleich. Per LFO modulierbar (LFO auf den Regler ziehen).
- ARP: neuer Schalter „ARP-Zufall fest“ (EINSTELLUNGEN, `arpStable`, Standard aus = bisheriger Zufall). An: Zufall-Aktion und Chance hängen nur von der Song-Position ab, jeder Bounce, Loop und erneute Anschlag klingt gleich. Als Schalter gelöst, weil die Regression (`arp.steps1–3`) sonst andere Zufallsfolgen zeigt.
- MIDI-Tests: Dichte 100/50/0 %, keine hängenden Noten, ARP-Folge beim zweiten Anschlag identisch.

## Phase 13 (reduziert) – Skalierungsquelle in der Matrix

- `m1Scl`…`m16Scl` (Aus / × LFO 1–4, hinten angehängt). Die Stärke einer Verbindung folgt einem zweiten LFO (unipolar 0..1). Aus = wie bisher. Matrix-Zeile: Auswahlfeld neben dem Ziel; Verbindung entfernen setzt es zurück.
- MIDI-Test: aus = wie bisher, zweiter LFO aus = stumm, an = nie stärker als ohne.

## Plan-Korrektur nach genauer Code-Prüfung

- **Phase 12 gestrichen:** gewichtete Tonwahl (Intervall-Gewichte, Anker auf der Kick) und getrennte Tonfolge (Motiv-Länge/-Richtung, ARP-Aktionen) gibt es schon.
- **Phase 13 reduziert:** Step-Folge-LFO gibt es schon (eigene Kurve, Stift-Raster 1/32, Stufen-Übergang). „Wechsel“ und „Zufall pro Note“ sind durch Akzente und Velocity-Streuung (Phase 7) abgedeckt. Umgesetzt nur die Skalierungsquelle.
- **Phase 14 gestrichen:** Treppenkurve gibt es (Stufen-Übergang), sehr lange LFOs über „LFO-Tempo global“ 0,25× (8 Takte × 4 = 32 Takte).
- Bekannte Einschränkung: Das Matrix-Ziel „Dichte (Generatoren)“ wirkt nur auf die (versteckte) Generator-Zentrale. Für alle Seiten: LFO auf den neuen Regler „Dichte“ ziehen. Das alte Ziel bleibt unverändert, damit bestehende Projekte gleich klingen.

## Stern-Reise: Akkord-Ebene

- Wie bei Stern/Torus/Geometrie/Helix: Schalter „Akkord-Ebene“ in der Reise-Spalte (KOSMOS), dazu Art, Dichte, Lage. Parameter `clReOn/Type/Dens/Pos` hinten angehängt, Standard aus = Reise unverändert. Nur zu Einzeltönen (Cluster bleiben wie sie sind), live und im Export.

## INIT pro Bereich

- Taste INIT links neben PANIC: Menü mit dem Bereich der aktuellen Seite oben (ARP-Sequencer, LFOs, Matrix, Generator, Kosmos, Dialog, Stimmen, Akkorde) und „Rückgängig“. Setzt nur Einstellungen des Bereichs auf Startwerte; Inhalte (Pattern, Akkordfolge) und An/Aus-Schalter der Module bleiben. Zusätzlich im ARP unter Werkzeuge: „INIT: Sequencer auf Startwerte“.
- MIDI-Tests: INIT ARP/Matrix/Kosmos, Rückgängig.

## Korrektur: Lead-Velocity (Velocity-Zufall, Akzente, Min/Max)

- Fehler: Die Velocities wurden nach dem Würfeln immer auf den ganzen Bereich Min..Max gedehnt. Dadurch hatte der Regler „Velocity-Zufall“ (und „Akzente“) keine hörbare Wirkung, auch ganz heruntergedreht klang alles gleich dynamisch.
- Jetzt: lauteste Note = Max, die anderen liegen so weit darunter, wie der Generator sie setzt. Velocity-Zufall 0 und Akzente 0 = alle gleich laut. Der Generator-Algorithmus selbst ist unverändert; Töne und Rhythmus bleiben identisch (Regression unverändert).
- Min/Max wirken jetzt sofort auf das Pattern (Lead und Schnelle Melodie), nicht erst beim nächsten Würfeln. Bassline nicht betroffen (dort immer 100 %, Presets bleiben).
- MIDI-Test: ohne Zufall/Akzente gleich laut, mit Zufall/Akzenten deutliche Unterschiede.

## Beziehungs-Engine Stufe 1 (Taste ZUSAMMENSPIEL auf der GENERATOR-Seite)

- Kern `core/Relations.h` (Test `tests/relations_test.cpp`), Panel `src/RelationsPanel.h` (erstes Bauteil komplett im Design-System).
- **Bass und Kick:** internes Kick-Raster (4/4, Halftime, Breakbeat), Regel „Bass nie auf der Kick“ / „nur auf der Kick“. Keine Audio-Analyse nötig.
- **Bass folgt der Akkordfolge:** Bassline wird pro Akkord auf dessen Grundton verschoben (Skalenstufe), die Akkorde müssen nicht klingen.
- **Lead-Partner:** zweite Stimme zur Bassline auf eigenem MIDI-Kanal (Standard 2), spielt in die Lücken, auf die Akzente oder frei; „Partner neu würfeln“ ändert nur den Partner. Im Export als zweite Spur.
- **Energieverlauf:** Aufbau, Drop, Welle, Breakdown über 8/16/32 Takte; steuert Dichte und Velocity aller Noten (alle Seiten), live und im Export.
- Alles standardmäßig aus; Parameter `rel*` hinten angehängt; INIT Generator setzt sie zurück. Note-Offs des Partners laufen über die kanalgenaue Buchhaltung (genOffs), sample-genau im Block.
- MIDI-Tests: Kick-Regeln, Partner nur in Lücken und Bassline unverändert, Bass folgt Akkorden (F# -> G, gleicher Rhythmus), Energie dünnt aus; dazu Timing-Test (sample-genau auf dem Raster bei laufendem Song).

## Bass-Würfel Rolling und Notenanzahl (Schnelle Melodie)

- **Rolling bleibt Rolling:** Ist der Bass-Stil „Rolling (K-B-B-B)“ (Raster 1/16), wird jedes Würfel-Ergebnis (ähnlich und frei kombiniert) danach auf Kick-Bass-Bass-Bass gesetzt: Kick-Platz frei, drei Sechzehntel, keine langen Noten (Glide bleibt). Die Töne kommen weiter aus dem Würfel, der Algorithmus ist unverändert; gesperrte Steps bleiben. Presets werden nicht verändert. Kern `core/RhythmGuards.h`, Test `tests/rhythmguards_test.cpp`, MIDI-Test 20x Würfeln.
- **Notenanzahl** ersetzt auf der Seite SCHNELLE MELODIE den Regler Motiv-Länge (Motiv-Länge bleibt intern auf ihrem Wert). Auto (0) = so wie gewürfelt, sonst Anteil belegter Sechzehntel; 100 % = jeder Sechzehntel. Ausdünnen von den schwächsten Positionen her, Auffüllen mit dem Ton der vorigen Note.

## D2 – gemeinsame Bausteine im Design-System

- `PsyLook` (alle Regler, Tasten, Menüs, Schalter, Tooltips) zeichnet flach nach `Design.h`: Regler mit Akzent-Bogen (bipolar von der Mitte), Knopf mit Zeiger-Linie; Tasten neutral, „an“ = Akzent-Tönung; Rollen per Eigenschaft `role` (`danger` für PANIC/Löschen, `primary` für Hauptaktionen). Einzelfarben einzelner Tasten werden nicht mehr verwendet.
- Alte Farbnamen (`PsyColours`, `ArpLook`) zeigen auf Design-Rollen; 63 verstreute neutrale Farbwerte durch Rollen ersetzt.
- Bereiche (`drawPanel`) mit Titelzeile wie im Entwurf, ohne Ornamente; Hintergrund und Kopfzeile flach (Sonne/Mandalas entfernt); aktiver Reiter = Akzentlinie.
- LFOs und Modulationsringe in der Modulationsfarbe (vier Abstufungen).
- Bewusst unverändert: Farben der KOSMOS-Bilder (Strahlen, Stern, Torus usw. tragen musikalische Bedeutung), Seiten-Layouts (kommt in D3).

## Hitech-Glitch (Liste 2, Punkt 7) nach Vorlage „Hitech_16.mid“

- Analyse der Vorlage (B1/H Phrygisch, 8 Beats): Kick-Platz frei, die drei Bass-Sechzehntel je in 4 × 64stel zerhackt (12 Schläge pro Beat, je 1/64 lang), Velocity steigt über den ganzen Beat durchgehend 15 → 106. Einzelne Beats als Triller mit dem oberen Nachbarton (oben, Grundton, …; Beats 4 und 7), der letzte Beat ganz auf dem oberen Nachbarton.
- Umsetzung: neue Taste HITECH (nur Bassline) neben FILL. Ganze Bassline oder nur die Beats der Auswahl; Triller/Nachbarton bevorzugt am Takt- und Phrasenende. Shift + GLITCH entfernt alle Glitches und Triller; ein auf den Nachbarton gelegter Beat kommt über Rückgängig zurück.
- Neues Notenfeld `trill` (Format v5 nur bei Nutzung, sonst exakt v3/v4 – alte Presets unverändert). Live und Export spielen den Triller.
- Tests: `tests/hitechglitch_test.cpp` (Rampe, Kick frei, Triller-Reihenfolge, Format), MIDI-Test (Rolls mit Rampe, keine hängenden Noten). Hörtest durch den Nutzer offen.

## Phase 9 – Schluss-Prüfung (9.12.2026)

Geprüft:
- **Kern-Tests:** alle 45 Test-Programme in `tests/` lokal kompiliert und bestanden.
- **CI (letzter Stand):** Build Windows und Mac ✅, 103+ MIDI-Prüfungen bestanden, REGDUMP identisch mit der Referenz ✅. Alle bestehenden Generatoren, Bassline-Presets und Algorithmen liefern dieselben Noten wie vorher.
- **Parameter:** Vergleich von `createLayout` mit dem Stand vor Phase 8: Es sind nur Parameter hinten angehängt, keiner entfernt, umbenannt oder umsortiert. Alle neuen Parameter haben den Standard „aus“ bzw. „wie bisher“. Alte Projekte und Automationen bleiben gültig.
- **Speicherformat:** Pattern v5 wird nur geschrieben, wenn ein Triller genutzt wird; v4-Projekte laden unverändert (Test `hitechglitch_test`).
- **Oberfläche:** alle 29 CI-Screenshots durchgesehen (GENERATOR Lead/Bass/Schnelle Melodie, KOSMOS alle Muster, DIALOG, STIMMEN, AKKORDE Easy/Experte, MATRIX, LFO, ARP, EINSTELLUNGEN, Library). Keine Überlappungen oder abgeschnittenen Bedienelemente gefunden.

Nicht automatisch prüfbar (Test durch den Nutzer in Cubase/Ableton):
- MIDI-Anzeige IN/OUT bei echter Wiedergabe; Fenstergrößen 75 % und 150 %.
- Library-Fenster im Hardware-Stil (der CI-Screenshot zeigt es ohne Plugin-Optik).
- ARP-Leiste: Lesbarkeit der gestauchten Zeilen TEMPO und OKTAVE.
- Hörtest Hitech-Glitch gegen die Vorlage.
- Kleinigkeit ohne Fehler: Auswahlfeld „Übergänge“ (AKKORDE, Experte) kürzt längere Einträge („Melodische Verbin…“).

## Home/Base – Bassline tonhöhenstabil (Schritt 2 der Analyse vom 9.12.2026)

Architekturprinzip: Eine Bassline ist tonhöhenstabil, solange keine Transposition oder Variation bewusst aktiviert ist.

- Neuer Parameter `bassHome` („Taste startet nur“, Pattern Live, nur Bassline), hinten angehängt. Neue Instanzen: an. Projekte ohne diesen Parameter laden mit aus (bisheriges Verhalten bleibt).
- Eine Stelle entscheidet: `homeBassActive(mode)`. Ist sie wahr, nimmt der Sequenzer als Grundstufe `exportBaseDegree()` – dieselbe Größe wie Pianoroll-Anzeige und MIDI-Export. Die Taste startet/stoppt nur. Bei laufender DAW folgt die Position der Song-Position (wie Auto-Play): jede Loop-Runde an derselben Stelle = dieselben Noten. Ohne DAW-Wiedergabe: ab Tastendruck.
- Überlappende Clip-Noten (neues Note-On vor dem Note-Off der alten Note): Zähler `homeExtraOn` pro Taste, das späte Note-Off stoppt nichts.
- Bewusste Transpositionen bleiben, sind aber sichtbar: Pattern-Live-Regler „Oktave“; ZUSAMMENSPIEL leuchtet, sobald eine Beziehung aktiv ist, und „Bass folgt der Akkordfolge“ steht als Hinweis in der Pianoroll.
- Regression: Der Referenz-Dump fährt weiter das bisherige Verhalten (`bassHome` aus) und ist identisch.
- MIDI-Tests (alle bestanden): C1/F#1/Note außerhalb der Skala, Grundton C und F#, flaches (Hi-Tech 1) und melodisches Preset → Ausgabe = Pianoroll = Export über 3 Durchläufe; Hi-Tech 1 auf C spielt MIDI 36 (C1), auf F# MIDI 42 (F#1) auch mit Taste C1; DAW-Loop 5 Takte, 10 Neustarts mit Off/On, überlappender Note und gleichem Zeitpunkt → jede Runde identisch und gleich der Pianoroll; keine hängenden Noten; Home aus = Taste transponiert wie bisher; alte Projekte laden mit aus.

## MIDI-Bearbeitung wie Cubase, Handwerte mit Vorrang, Glide-Schutz (9.12.2026)

- Kern `src/core/NoteEdit.h` (Test `tests/noteedit_test.cpp`): Länge im Format Takt.Beat.16tel.Tick (120 Ticks/16tel), Mausrad ändert die Stelle unter der Maus; nur das Ende ändert sich, ohne vorhandenen Glide höchstens bis zur nächsten Note. Velocity 1..127 relativ (Shift ±10). Tonhöhe: Skalenbindung an = Skalenstufe, aus = Halbton (Shift = Oktave). Mehrfachauswahl relativ, jede Note für sich begrenzt.
- Datenmodell: `Step.chroma` (Halbton-Versatz) und `Step.manual` (Handwert). Speicherformat v6 nur bei Nutzung; Live, Export und Library rechnen `chroma` ein. Ausgaberegeln der Bassline (Velocity 127, Länge 0,925) überspringen Handwerte.
- Info-Leiste: Mausrad auf Länge/Tonhöhe/Velocity, Taste „Skala“ (Skalenbindung, Zustand `pitchSnap`, ändert keine Noten). Pianoroll: Mausrad über gewählter Note = Länge (1/16, Shift 1 Tick). Anzeige = gespielter Wert der ersten gewählten Note; das Rad zählt vom angezeigten Wert aus (`adoptPlayed`).
- Undo: `beginNoteEdit` / `applyNoteEdit` / `endNoteEdit`; eine Mausrad-Bewegung (bis 450 ms Pause) = ein Rückgängig-Schritt.
- Glide-Schutz: `applyGlideShare(…, kickSteps)` – bei der Bassline kein automatischer Glide über den ersten Step eines Beats. Greift nur bei neu erzeugten Basslines (Presets werden ohne `withGlide` geladen); von Hand gezogene Glides bleiben.
- Tests: Kern-Test (Länge/Text, Velocity, Tonhöhe mit/ohne Skala, Umschalten ohne Änderung, Mehrfachauswahl, Bassline-Regeln, Speicherformat, Glide-Schutz); MIDI-Tests (Handwerte exakt im Export, andere Noten mit Regeln, Live = Export, Undo/Redo, Speichern/Laden, 20 Basslines mit 100 % Glide); Regression identisch (alle Presets unverändert).

## Entwicklungsphase 9.12.2026 (aus Chat B übernommen, Branch `dev/fill-glide-glitch` → `main`)

- **Bass-Fill** (`src/core/BassFill.h`): Fill-Länge 1–4 Beats; neue Charaktere 9–15 (Melodisch, Rhythmisch, Steigend, Fallend, Oktavsprünge, Rolls, Stop-and-Go) hinten in `genFill`; nur Steps im Fill-Bereich, Kick-Plätze, Hand- und gesperrte Noten bleiben; Seed-reproduzierbar; FILL-Knopf wirkt auf Auswahl oder Endbereich. Alte Typen 0–8 unverändert. Neue Instanzen: Fill = Melodisch, Länge 2 (Regression pinnt die alten Werte).
- **Glide/Velocity**: `fitVelocities()` genau einmal pro erzeugtem Pattern (Handwerte ausgenommen); Glide-Regler über `withGlideOnly()` ohne Velocity-Änderung; Glide-Überlappung `glideOverlapFor(Stärke)` (0 = alter Wert 0,3 Steps). Glide-Schutz über den Kick-Platz gilt weiter (gemeinsamer Pfad `applyGlideShare`).
- **Glitch/Hitech**: HITECH-Taste entfernt; Hitech-Rampe über Strg/Cmd + GLITCH, Shift = entfernen; Kick-, Hand- und Sperr-Schutz; Glides in Glitch-Noten werden gelöst; Roll-Velocity nach Referenz.
- **Bedienung**: Mausrad in Auswahlfeldern (`src/WheelStep.h`, `src/core/WheelLogic.h`); überarbeitete Tooltips; **Umfang Okt.** für Schnelle Melodie und Lead (1 = exakt wie vorher, 2–4 = überwiegend unten mit Spitzen, „Sprünge“ = Häufigkeit).
- Tests: Kern-Tests `bassfill_test`, `glide_velocity_test`, `glitch_test`, `range_test`, `wheel_test` (insgesamt 52, alle bestanden); MIDI-Tests für Fill und Glide/Velocity; Regression identisch.
- Offen: Hörtests (Fill, Glitch, Glide, Umfang); Mausrad in der ARP-Parameterliste; `vary()`/Teil-Würfeln rechnen Velocity noch wie früher um.

## 13.12.2026 – Lock, Bass-Evolve, LFO auf alle Regler, Instrument-Laden

- **Velocity 100:** war schon umgesetzt (Schalter „Fest 100“, Standard an, seit 11.12.) – live, MIDI-Clip und Bassline-Presets; Preset-Dateien unverändert.
- **Lock:** Taste „🔒 Sperren“ in der Bassline-/Pattern-Leiste sperrt bzw. entsperrt die Auswahl (Rechteck ziehen → 🔒). Auch Taste L oder Rechtsklick in eine Mehrfachauswahl. Gesperrte Noten tragen ein Schloss-Symbol und den goldenen Rahmen. „Sperren lösen“ heißt jetzt „Alle lösen“.
- **Bass-Evolve** (`src/core/BassEvolve.h`, Fenster `src/EvolvePanel.h`, Taste EVOLVE nur bei Bassline):
  - Fein würfeln: Noten pro Stufe (1–16), wie weit (Halbton über `chroma`, Skalenschritt, Terz, Quinte, Oktave), welche Noten (zufällig, mittlere, Offbeats, Taktende, Pattern-Ende), Richtung. Erste Note jedes Beats, gesperrte und von Hand bearbeitete Noten bleiben. Bewegungen bleiben in der Nähe der Basis (max. 2 Bewegungen bzw. 2 Halbtöne).
  - Tasten: 🎲 EVOLVE (nächste Stufe auf die aktuelle Bassline), Vorgeschmack (nur 1–2 Änderungen am Ende), ↺ Zur Basis.
  - Aufbau über den Track: Parameter `bevOn` schaltet „Entwicklung im Clip / live“ auf den Aufbau um (Stufe = Durchlauf / Wiederholungen pro Stufe, Zuwachs pro Stufe, Vorgeschmack in der letzten Wiederholung). Aus = exakt das bisherige `evolveCycle` (eine Stelle: `cycleVariant`).
  - Neue Parameter nur hinten angehängt: `bevOn` (aus), `bevNotes`, `bevMove`, `bevWhere`, `bevDir`, `bevGrow`, `bevHold`, `bevTeaser`.
  - Test: `tests/bassevolve_test.cpp` (Anzahl, Halbton nur auf mittleren Noten, Rhythmus bleibt, Sperren/Handwerte/erste Note bleiben, Richtung, Aufbau wächst, reproduzierbar, Vorgeschmack ≤ 2 Noten am Ende) – bestanden.
- **Modulation:** Alle Regler lesen ihre Werte über `modulated()` und sind DAW-Parameter. Neu: das LFO-Ziehen findet jetzt jeden angebundenen Regler (vorher nur die der Hauptleiste) – `src/ParamTag.h` (`fkAttach`/`fkTag` merken die Parameter-ID am Regler, `ctrlIdAt` liest sie). Noch kein Parameter: Dichte-Regler von „Frage & Antwort“ auf der Akkordseite (`crDens`, Projekt-Eigenschaft).
- **Instrument laden:** Menü zeigt „Zuletzt benutzt“ (max. 8, Datei `Instrument-Zuletzt.txt`) und „Instrument-Datei wählen …“ (eine .vst3 direkt prüfen und laden, ohne die VST3-Ordner zu scannen). Der automatische Gesamt-Scan beim ersten Klick entfällt; „Instrumente neu suchen“ bleibt im Menü.
- Geprüft: Syntax-Kompilierung `PluginEditor.cpp`, `PluginProcessor.cpp`, `tools/Snapshot.cpp` gegen JUCE 8.0.15 (Linux, ohne Linken). Offen: Windows-Build (CI), Hörtest/Bedientest in Cubase und Ableton.

## 14.12.2026 – Aufräumen (ausblenden, Code bleibt)

- Seiten oben: nur noch GENERATOR · STIMMEN · MELODIE (dazu AKKORDE/MATRIX/EINSTELLUNGEN rechts, ARP/LFO unten). KOSMOS und DIALOG sind ausgeblendet (`setPage` leitet 1/3 auf GENERATOR um). Ein altes Projekt, das mit KOSMOS oder DIALOG gespeichert wurde, läuft beim Öffnen des Fensters auf GENERATOR weiter (`kosmosOn`/`dlgOn` aus). Engine, Parameter und REGDUMP bleiben unverändert.
- Seite GENERATOREN und Akkord-Experte waren schon entfernt.
- MELODIE: Umschalter IDEEN ausgeblendet (4 Ideen-Karten). Auto-Melodie und 🎲 NEUE MELODIE bleiben und nutzen die Ideen-Engine weiter.
- Offen: Lead-Rhythmus „genauer sitzen“ – Live-Timing ist sample-genau am Raster; Rückfrage, was genau ungenau wirkt.

## 15.12.2026 – Lead-Generator aufgeräumt, Studio-Look (Zweig `dev/lead-studio`, Test-Download `test-lead-studio`)

- **Stufe 7 „Alles 16tel“:** siebte Stellung am Stufe-Regler, jeder Step eine Note (`lead::makeBlocks`, Stufe ≥ 7). Stufen 1–6 unverändert. Test: `tests/lead_test.cpp`.
- **Zufalls-Länge (Cubase-MIDI-Modifier):** unter der Pianoroll L-Min / L-Max in Ticks (−120 … +120, 120 = eine Sechzehntel), Taste LÄNGE, Schalter Groove (Beat eher lang, Achtel mittel, Sechzehntel dazwischen eher kurz). Immer aus den Längen davor (nicht gestapelt), nie Überlappung, Glide-Noten bleiben. `src/core/LenGroove.h`, Test `tests/lengroove_test.cpp`. Random Velocity bleibt wie gehabt.
- **Variation-Regler** im Lead (ersetzt VARIATION ▾ und VERWANDELN): Stärke stufenlos, immer aus dem Original, 0 = Original, bei FLAT nur Rhythmus (`leadVariationKnob`).
- **Lead ausgeblendet (Code bleibt):** VARIATION ▾, VERWANDELN, INTERVALLE, GLITCH (GLITCH bleibt bei der Bassline).
- **Seite MELODIE ausgeblendet** (Code bleibt); alte Projekte mit Modul MELODIE laufen auf GENERATOR weiter.
- **Studio-Look:** alle Ein/Aus-Schalter als Kippschalter (Hebel oben + LED = an). Skins: Aluminium & Holz (neuer Standard), Schwarzes Eloxal, Graphit (bisher) – Auswahl unter EINSTELLUNGEN › Oberfläche, gilt für alle Projekte (`Dokumente/FractalKeys/skin.txt`), ganz übernommen beim nächsten Öffnen des Fensters.
- Neue Parameter hinten angehängt: `lenMin` (−60), `lenMax` (0), `lenGroove` (an), `lvAmount` (0).
- CI: `dev/lead-studio` baut auch Mac, neuer Job `test-release-mac` legt die Mac-Datei zum Test-Download.
- Geprüft: Syntax-Kompilierung `PluginEditor.cpp`/`PluginProcessor.cpp` gegen JUCE 8.0.15 (Linux, ohne Linken); Tests lead, lengroove, leadvary, core, generators, presets, rhythmguards bestanden. `tooltips_test` scheitert schon vorher an `expEvolve` (zu langer Text, nicht Teil dieser Runde). Offen: Build in CI, Bedientest in Ableton/Cubase, Optik der Skins im echten Fenster.

## 15.12.2026 (Runde 2) – Lead ausreifen, MIDI-Modifier, Optik (Zweig `dev/lead-studio`, nur Windows)

- **Fehler behoben:** gesperrte Noten blieben beim Würfeln im Lead (und Bass-Würfel, Regler, Tauschen/Teilen, Rhythmus/Töne neu, Variation) nicht erhalten. Jetzt `psy::keepLockedNotes` (Pattern.h): gesperrte Noten exakt, neue Noten in/vor ihnen werden entfernt bzw. gekürzt. Test `tests/locks_test.cpp`.
- **Mausrad-Länge:** wirkt wieder, sobald Noten ausgewählt sind – überall über der Pianoroll (vorher nur genau über einer gewählten Note).
- **Raster 1/32** (`lenSnap32`, Standard an, Schalter im MIDI-Modifier): Mausrad (1/32 pro Raste, Shift = Tick frei), Ziehen am Notenende und Staccato im Lead rasten auf Zweiunddreißigstel ein (Staccato nur beim 16tel-Raster).
- **MIDI-Modifier** rechts unter dem MIDI-Clip (`src/ModifierPanel.h`, Kern `src/core/LenGroove.h`): Kippschalter + LED, Random 1/2 mit Ziel Länge/Velocity und Max/Min (−120 … +120, Pfeile wie Cubase), Groove, Würfel = Zufall neu, Scatter (aus dem JAM-Fenster hierher, gleicher Parameter). Wirkt nur auf die Ausgabe (live, Clip, Anzeige); aus = wie vorher. Live-Übernahme über `modifierKey()`.
- **Entfernt (ausgeblendet):** Länge-Zeile unter der Pianoroll (Runde 1), Längen-Zufall im Lead (ohne Wirkung im Lead), „Fest 100“ (Velocity 100 bleibt Standard; der Modifier rechnet von 100 aus) und „Vorhören“ (beim Öffnen aus), Scatter im JAM-Fenster.
- **PATTERN im Generator:** beim Öffnen/Wechseln auf GENERATOR spielt das Pattern automatisch; Kippschalter PATTERN links neben dem Würfel schaltet es sichtbar aus (merkt sich `genPatternOff`).
- **Optik:** neue Regler (Skala, leuchtender Bogen, gefräste Metallkappe, farbiger Zeiger), 3 neue Skins (Titan, Rost & Kupfer, Psy Neon → insgesamt 6), Casino-Würfel (rot, durchscheinend), die beim Klick rollen.
- CI: Mac-Build für `dev/lead-studio` wieder entfernt (nur Windows).
- Parameter (Zweig, nie in main): `lenMin`/`lenMax`/`lenGroove` ersetzt durch `modOn`, `mod1T`, `mod1Max`, `mod1Min`, `mod2T`, `mod2Max`, `mod2Min`, `modGroove`, `lenSnap32`.
- Geprüft: Syntax-Kompilierung Editor/Processor/Snapshot gegen JUCE 8.0.15; Tests lead, lengroove (Modifier), locks, leadvary, noteedit, core, generators, presets bestanden. Offen: Optik im echten Fenster, Bedientest in Cubase.
- **Nachtrag Runde 2:**
  - **Loop-Fehler:** Bei DAW-Loop/Cycle konnte ein Note-Off oder „All Notes Off“ vom Loop-Ende die neu angeschlagene Note am Loop-Anfang löschen (gleiche Sample-Position) → Generator/Stimmen stumm. Jetzt werden eingehende Ereignisse an derselben Position sortiert: alles aus → Note-Off → Note-On. Nicht in einer DAW geprüft.
  - **MIDI-Modifier-Modus** `modMode` (ersetzt `modOn`): AUS · BEIM WÜRFELN (jeder Wurf bekommt neue Längen/Velocity, die bleiben – sichtbar in der Pianoroll; gesperrte Noten bleiben) · LIVE (neue Werte bei jedem Durchlauf, live und im gezogenen Clip gleich). Wahlschalter mit LED im Modifier.
  - **Lead-Regler aufgeräumt:** Akzente raus (Velocity ist fest 100 bzw. Modifier); Velocity Min/Max/Random unter der Pianoroll ausgeblendet (wirkungslos bei fest 100).
- **Runde 3 (Optik neu, 15.12. spät):** Staccato wieder stufenlos (Raster 1/32 nur Mausrad/Ziehen, Schalter „1/32“ im Modifier). Neues Design-System ohne Textur/Linien: ruhige Verläufe, Karten mit Akzent-Punkt, moderne Regler (leuchtender Wertering, dunkle Scheibe), LED-Taster statt Kippschalter, Hightech-Würfel (Rauchglas, leuchtende Augen, rollen weiter). 7 Skins: Midnight (Standard), Carbon Orange, Aurora, Studio Walnut (sichtbare Holz-Seitenteile, Inhalt rückt ein), Psy Neon, Ice, Graphit (klassisch); Auswahl in `skin2.txt`. MIDI-Modifier neu: Segment-Schalter AUS/WÜRFELN/LIVE, Ziel als Segmente, Min/Max als Zahlenfelder (Mausrad ±1, Shift ±10, ziehen, Doppelklick = Standard, Pfeile), LED-Taster Groove/1-32, Scatter-Feld. Screenshot-Modus `FractalKeysSnapshot --skins <ordner>` (CI lädt die Bilder als Artefakt `skin-screenshots` hoch).

## 16.12.2026 – Lead-Rhythmus neu (Zweig dev/lead-studio)
- `core/LeadBlocks.h`: Rhythmus aus fester Bibliothek von Psy/Hitech-Figuren pro Beat (Stufen 1–6), kombiniert nach Riff-Formen (AAAB, ABAB, ABAC …); Pausen als negative Blöcke (Offbeat-Achtel, Galopp, rollender Offbeat).
- Kick-Regel: keine Note beginnt vor einem Beat und läuft darüber (Generator, Legato, MIDI-Modifier bei Lead). Kurze Noten auf der Kick bleiben erlaubt. Glide-Überlappung bleibt.
- Tauschen tauscht ganze Beat-Figuren; Stufe 7 (alles 16tel) mit Akzent-Gruppen (3-3-2 usw.).
- Tests: `lead_test` (Kick-Regel 7 Stufen × 3 Phrasenlängen × 300 Würfe, Tauschen, Pausen), `dice_variety_test`, `range_test` (neuer Hash). Bassline unverändert, Windows-Build und REGDUMP-Prüfung grün.
- Offen: Hörtest durch den Nutzer.

## 16.12.2026 – Design Serum-Stil (Zweig dev/lead-studio)
- Nur Optik, keine Funktion/Anordnung geändert: `Design.h` (Regler mit schmalem Leuchtbogen und heller matter Kappe, dunkle flache Tasten, aktive Tasten in Akzentfarbe, Power-Taster statt Pillen-Schalter, Menüs als Displays mit schlankem Pfeil) und `PsyLook` in `PluginEditor.cpp` (kein Orange mehr für aktiv/Hauptaktion/Reiter, alles aus dem Skin).
- Skins (Midnight, Carbon Orange, Aurora, Studio Walnut, Psy Neon, Ice, Graphit) bleiben umschaltbar in EINSTELLUNGEN.
- Geprüft über die Skin-Screenshots der Windows-CI; Build grün.

## 16.12.2026 (abends) – Lead zurück auf die Original-Logik
- Die Rhythmus-Bibliothek von heute Nachmittag ist wieder raus (sie brachte echte Lücken = „fehlende Noten“). `core/LeadBlocks.h` ist wieder die Block-Methode vom 6.12. (plus Stufe 7 und Umfang Okt.), Stufen 1–5 erzeugen exakt dieselben Rhythmen wie vorher (Referenzwert in `range_test` unverändert).
- Neu nur: Kick-Regel (keine Note beginnt vor einem Beat und läuft über ihn – Generator, Legato, MIDI-Modifier) und Schere im LEAD (`lead::sliceBlocks`: 1–3 Blöcke zufällig teilen, nie eine Note weniger).
- Design Serum-Stil bleibt.

## 16.12.2026 (spät) – Loop-Aussetzer, Variation für Töne, Töne-Auswahl
- DAW-Loop-Fehler: Kam in Cubase am Loop-Anfang das Note-On der Clip-Note vor dem Note-Off der alten (überlappende Note), beendete das späte Note-Off die neue Taste -> Lead (und alle Nicht-Home-Modi) wurden stumm. Jetzt wird dieses späte Note-Off verschluckt (`retrigLateOff`), zurückgesetzt bei Stopp/All-Notes-Off. Test: Snapshot „Lead DAW-Loop“ (12 Runden, mit/ohne Neustart bei Taste), läuft jetzt auch in der Windows-Prüfung (Information).
- Variation-Regler (Lead, ohne FLAT): `leadvary::pitchVary` – unten genau 1 Note 1 Schritt in der Palette, aufgedreht mehr Noten/größere Schritte, ganz oben Oktaven. Rhythmus, Längen, Velocity, Sperren bleiben. FLAT: wie bisher nur Rhythmus.
- Töne: Namen „Grundton“, „Grundton + Quinte“, „Skala“ (Palette für die Variation); „Oktaven“ im Lead ausgegraut, alte Projekte mit Oktaven spielen im Lead Grundton. Schnelle Melodie unverändert.

## 17.12.2026 – Versionsnummer, Mitschreiben sicher
- Kopfzeile zeigt „Build <Nr> · <Datum> · Log: <Zeilen>“ (GitHub-Build-Nummer); Klick darauf öffnet den Ordner mit MIDI-Log.txt.
- MIDI-Log: eigener Schreib-Thread, Eintrag schon bei prepareToPlay (Datei entsteht, sobald Cubase das Plugin aktiviert), Status „FEHLER beim Schreiben“ sichtbar.
- Loop-Schutz (16.12.): späte Note-Offs / Alle-Noten-aus bis 0,25 Beat (mind. 4096 Samples) nach dem Loop-Sprung beenden die neue Taste nicht; ignorierte Offs werden beim Stopp nachgeholt. Ursache beim Nutzer noch nicht bestätigt – Log abwarten.

## 17.12.2026 (abends) – Grundton = Clip-Note, Loop-Prüfung, Seite GEOMETRIE (Zweig dev/lead-studio)
- **Grundton = Clip-Note** (`rootFollow`, Standard an, Schalter in PATTERN LIVE): bei laufender DAW im Pattern-Modus des GENERATORS setzt die Clip-Note den Grundton (`followRoot`, Audio-Thread) – `currentKey()` nimmt ihn sofort, ein Timer im Processor zieht den Regler `root` nach (`syncFollowRoot`). Oktave wie bisher aus der Taste (Lead: G1 -> ab G1). Live ohne DAW und Schalter aus: unverändert. Home-Bassline: Grundton folgt, Oktave bleibt Pianoroll (Oktave 1).
- **Loop-Aussetzer:** neue Simulation wie Cubase (`FractalKeysSnapshot --loopstress`): Host meldet Loop-Bereich, Blockgrenzen nicht auf dem Loop-Ende, Block am Cycle-Ende geteilt/ungeteilt, 4 Note-Off-Reihenfolgen, Clip-Note ganz/kürzer, Lead/Bassline, Neustart an/aus, Auto-Play an/aus, Modifier aus/live, Blockgrößen 441/512, auch mit JAM-Scatter/Glitch – 384 Fälle × 12 Runden: FractalKeys sendet in jeder Runde gleich viele Noten, nichts hängt. Der Aussetzer ließ sich im Plugin nicht nachstellen.
  - Vorbeugend: **sauberer Schnitt am Loop-Sprung** (Pattern-Modus) – klingende Sequenzer-Noten der alten Runde enden am Sprung (vorher konnte die letzte Note in die erste der neuen Runde laufen; Mono-/Legato-Synths wie Serum schlagen dann nicht neu an).
  - **MIDI-Log schreibt jetzt auch die Ausgabe mit:** pro Takt „AUSGABE letzter Takt: Noten / klingend“, „!!! AUSGABE-NOTE HAENGT“ (länger als 16 Beats), „Loop-Sprung: alte Noten beendet“; „STUMM“ jetzt auch bei Auto-Play ohne Taste. Damit zeigt das nächste Log eindeutig, ob FractalKeys aufhört zu senden oder ob es danach (Cubase-Routing/Serum) verloren geht.
  - Kurzfassung als MIDI-Test in `runMidiTests` (16 Fälle × 8 Runden).
- **Seite GEOMETRIE** (`src/OrbitView.h`, Kern `src/core/Orbit.h`, Test `tests/orbit_test.cpp`): ersetzt den ausgeblendeten KOSMOS-Platz oben (Platz 1), liegt über dem GENERATOR (gleiches Modul, Pattern spielt weiter). Formen auf dem Kreis (gleichmäßigste Verteilung N aus 16 = euklidischer Rhythmus), Drehen, zweite Form (Antwort +1 Oktave, Kreuzung = Grundton), Präzession pro Takt; Schwerkraft (gedämpfte Feder zum Grundton, Stoß pro Schlag, Seed) auf den Tonvorrat Grundton / + Quinte / Skala; Ball-Fill (geometrische Reihe, endet am Bereichsende, 32tel-Rolls, Ton fällt zum Grundton); Kick-Regel und „Kick frei“. Jede Änderung schreibt sofort ins Pattern (`applyOrbit`, gesperrte Noten bleiben, ein Rückgängig-Schritt pro Bewegung). Parameter hinten angehängt: `rootFollow`, `orbBars`, `orbCorners`, `orbRot`, `orbCorners2`, `orbRot2`, `orbPrec`, `orbGravity`, `orbEnergy`, `orbTones`, `orbLen`, `orbBall`, `orbBallUp`, `orbKickFree`; Seed in `orbSeed` (Projekt-Eigenschaft).
- Lead: Stand vom 16.12. abends geprüft (Block-Logik, Kick-Regel, Schere ohne Notenverlust) – `lead_test`, `locks_test` bestanden, keine Änderung.
- Geprüft (Linux, voller Build mit JUCE 8.0.15): MIDI-Tests 296/296, Loop-Stress 384/384 (auch mit Scatter/Glitch), orbit_test, lead_test, locks_test; REGDUMP identisch mit dem Stand vor der Runde; Screenshots der Seite GEOMETRIE in allen 7 Skins (`--skins`, Dateien `geometrie_<n>.png`). Windows-CI grün, Test-Download `test-lead-studio` erneuert; Windows-MIDI-Tests 294 OK, die 2 Fehler „Voicing Intelligent“ bestanden schon vorher (16.12.). Prüfwerkzeug: neue Tests legen den Processor im Heap an, Stack 64 MB (die Windows-Prüfung brach sonst ohne Ausgabe ab). Offen: Hörtest in Cubase, neues MIDI-Log vom Nutzer.

## 17.12.2026 (nachts) – Abschluss-Durchgang, Zweig `dev/professional`
Auftrag „Final Professionalization“. Entscheidungen von Lucas: KOSMOS/DIALOG/MELODIE bleiben ausgeblendet; Serum-Look bleibt, Obsidian Gold als zusätzlicher Skin. Berichte: `docs/PROFESSIONALIZATION-AUDIT.md`, `COMPETITOR-RESEARCH.md`, `ARCHITECTURE-REVIEW.md`, `BUGFIX-REPORT.md`, `MUSICAL-QUALITY-REPORT.md`, `PERFORMANCE-REPORT.md`, `FINAL-TEST-REPORT.md`, `RELEASE-NOTES.md`.
- Behoben: Voicing Intelligent / Voice Leading streng unter Windows (`long` 32 Bit), hängende Noten mit Scatter (`JamEngine`: Reihenfolge bei gleicher Zeit), Bypass beendet JAM-Noten, ARP außerhalb KOSMOS = Akkordtöne, Skank bei kurzen Akkorden, kein Heap mehr beim Sortieren im Audio-Thread, ARP (`NoteList`), STIMMEN (`activeMask`), ZUSAMMENSPIEL (`progRootAtBeat`), Hash-Überlauf.
- Oberfläche: Skin Obsidian Gold (Index 7), `Design::upperDE`, ARP-Vorschau sichtbar (Leiste 502/548 statt 474/520), Stufe-Wert, „+“ über ARP-Hinweis, Akkord-Einführung einmal pro Installation (`akkord-einfuehrung-gesehen.txt`).
- Tests: 5 veraltete Testdateien korrigiert; neu `--hoststress`, `--jamfuzz`, `--arpprobe`, Messbank mit `FK_ALLOCTRACE`; CI-Job „Kern-Tests (Linux)“; `dev/professional` baut auch Mac und Design-Screenshot.
- Nicht geändert: Bassline-Presets, Gewichte der Akkord-Bewertung, ausgeblendete Module, Aufteilung Processor/Editor.
- Regression: `tests/regression/referenz.txt` neu aus dem Mac-Lauf (Intel-Runner) vom 17.12.; `tests/regression/referenz-linux.txt` = derselbe Stand unter Linux (zum lokalen Vergleich). macOS weicht in 65 Zeilen von Linux/Windows ab (Zufallsverteilungen der C++-Bibliothek; sichtbar betroffen: Start-Pattern Lead/Bassline aus festem Seed, ARP mit Zufalls-Schritten).
- CI: Windows-MIDI-Tests streng; Mac-Jobs des Abschluss-Zweigs auf `macos-15-intel` (arm64-Runner ausgelastet).
- Ergebnis: Windows 304/304, macOS 304/304, Linux 304/304 MIDI-Tests; 75/75 Kern-Tests; Windows- und Mac-Build grün. Kein DAW-Test, kein Hörtest.

## 18.12.2026 – Kreis im LEAD, Tonnetz-Würfel, Seite GEOMETRIE ausgeblendet (Zweig `dev/professional`)
Entscheidungen von Lucas (18.12.): Geometrie nur noch für den Rhythmus, sichtbar und simpel; eigene Seite weg; Schwerkraft raus; Ball-Fill als ein Knopf; Tonnetz in den Akkord-Würfel. Anlass war Spectral Sigil / Chord Engine von Calabi Yau (nur Ideen, kein Code).
- **Seite GEOMETRIE ausgeblendet** (Code bleibt: `OrbitView.h`, `core/Orbit.h`, `applyOrbit`, Parameter `orb…`): Seiten oben = GENERATOR · STIMMEN; `orbitPage` ist immer aus, ein altes Projekt mit offener Seite läuft auf GENERATOR weiter. KOSMOS/DIALOG/MELODIE bleiben ausgeblendet.
- **KREIS im LEAD** (`src/LeadCircleView.h`, Kern `src/core/Circle.h`, Test `tests/circle_test.cpp`): rechts unter „RHYTHMUS & TÖNE“ (268 px, nur Kategorie LEAD). Form 1 + optionale Form 2 auf dem Takt-Kreis, Ecken = Anschläge (`orbit::cornerPositions`, unverändert). `applyCircle` baut das Pattern über `lead::pitchesFor` / `lead::writeBlocks` – Töne (Auswahl „Töne“), Staccato, Velocity und Kick-Regel also exakt wie im Lead; jeder Takt gleich; `withGlide` + `withLocks` wie bei den Block-Aktionen; `patternFromImport = true` (Regler würfeln es nicht weg). Benutzt nur `orbCorners`, `orbRot`, `orbCorners2`, `orbRot2`; die übrigen `orb…`-Parameter bleiben registriert (Projekt-Kompatibilität), wirken aber nur noch in `applyOrbit`. Bedienung: − / +, am Kreis ziehen = drehen, Mausrad = Ecken, Shift = Form 2, Klick = ins Pattern; eine Bewegung = ein Rückgängig-Schritt.
- **Ball-Fill als Knopf** (`leadBallFill`, `circle::ballFill`): letzter halber Takt (Pattern < 16 Steps: die halbe Länge) wird zum fallenden Ball (`orbit::ballTimes32`, fest 0,6), endet mit 32tel-Roll; Tonvorrat aus „Töne“ (Grundton bzw. FLAT = flach), gesperrte Noten bleiben, Note davor wird gekürzt, ein Rückgängig-Schritt.
- **Tonnetz-Würfel** (`src/core/Tonnetz.h`, Test `tests/tonnetz_test.cpp`, Knöpfe △ und ×1…×4 in `ChordSimpleView.h`, Leiste „DEINE FOLGE“): `tonnetz::walk` geht 1–4 P/R/L-Schritte (`applyPLR` aus `Muster.h`, unverändert) vom letzten Akkord, nie denselben Schritt zweimal hintereinander, nie zurück zum Start; Ergebnis = reiner Dreiklang, wird angehängt und vorgehört. Weite in der Projekt-Eigenschaft `tonnetzSteps` (kein neuer Host-Parameter). Der bestehende 🎲 und die Akkord-Bewertung sind unverändert.
- Nicht geändert: Lead-Block-Logik, Bassline-Presets, Akkord-Engine, Parameterliste (REGDUMP identisch).
- Prüfwerkzeug: 8 neue MIDI-Tests (Kreis: Ecken, gesperrte Note, Rückgängig; Ball-Fill; spielt in der DAW, nichts hängt); Skin-Screenshots `geometrie_<n>.png` zeigen jetzt den LEAD mit Kreis.

## 24.12.2026 – Seite XYZ-PAD: drei MIDI-CCs aus einer Bewegung, Sternenspiel (Zweig `dev/xyz-pad`, aus `dev/professional`)
Auftrag von Lucas (24.12., Freigabe zum Bauen): XYZ-Pad wie in FractalOrbit, aber ausgereifter; sendet CCs an Serum (Wavetable usw.); bewegt sich von selbst; Sternenspiel so, dass die Sterne etwas am Sound ändern – und die Sterne sollen nach Galaxie aussehen, mit Milchstraße hinter dem Punkt. Vorbild für die Idee XYZ-Pad: XYZEN von Gotalien (nur das Konzept, eigener Code, eigenes Design).
- **Kern** `src/core/XyzPad.h` (reines C++, Test `tests/xyzpad_test.cpp`): `position (Settings, RouteCurve, beat)` ist eine reine Funktion der Song-Position – jede Bewegung schließt sich nach einer Runde (`beats`), gleich im Loop und beim Export. Bewegungen HAND, KREIS (Ellipse über „Form“), LISSAJOUS (8 Verhältnisse), PLANET (Epizykel, 8 Rosetten), STERNE (geschlossene Catmull-Rom-Kurve durch bis zu 12 Punkte, gleichmäßiges Tempo über die Bogenlänge; 2 Sterne = hin und zurück). `Game` = Sternenspiel (Feld aus Seed, Schuss mit Luftwiderstand, Magnet nur nah am Stern, Wand-Abpraller, endet nach höchstens 6 s). Zufall ohne Bibliothek (`hash32`), gleich auf allen Plattformen.
- **Engine** (`PluginProcessor`): `runXyz` direkt nach `runLfos`, schreibt CCs in `outEvents` (alle 128 Samples ein Wert, nur bei Änderung). Parameter hinten angehängt: `xyzOn` (Standard aus), `xyzMode`, `xyzRate`, `xyzX`, `xyzY`, `xyzZ`, `xyzSize`, `xyzShape`, `xyzZMove`, `xyzGlide`, `xyzCcX/Y/Z` (0 = aus; Standard 20/21/22). Werte kommen über `value()` – LFO-Modulation der Pad-Regler wirkt also mit. Bahn: `setXyzRoute` / `xyzRoute` (SpinLock, Audio-Thread übernimmt per TryLock, `RouteCurve` hat feste Größe – kein Speicher im Audio-Thread), gespeichert als Projekt-Eigenschaft `xyzRoute`, Sternenfeld-Seed `xyzSeed`, offene Seite `xyzPage`. `xyzLearnAxis` (nicht automatisierbar): nur eine Achse sendet und wandert – für MIDI-Learn im Synth.
- **Oberfläche** `src/XyzPadView.h`: Seite über dem aktiven Modul (wie früher GEOMETRIE), Platz 1 der Seiten-Leiste heißt jetzt **XYZ-PAD** (Klick = auf/zu; jede andere Seite schließt sie, ARP/LFO-Leiste nicht). Pad als Weltraum (einmal gerendertes Bild: Nebel in Skin-Farben, schräges Milchstraßen-Band, Messraster), Punkt als Lichtstern (Größe = Z), Schweif = Lichtband + Sternenstaub + heller Kern, Achsenfarben aus dem Skin (X = accent, Y = mod, Z = play). Aus = Vorschau im Songtempo, deutlich beschriftet.
- Nicht geändert: Lead, Bassline-Presets, Akkord-Engine, LFO-Matrix, bestehende Parameter. Pad aus = Ausgabe exakt wie vorher (MIDI-Test: gleiche Noten mit Pad an und aus; REGDUMP gegen `tests/regression/referenz-linux.txt` verglichen).
- Prüfwerkzeug: 17 neue MIDI-Tests (aus = kein CC; Kreis nutzt 0..127; Z-Tiefe; Song-Anfang und zwei Takte später gleiche Werte; kleine Schritte; CC-Nummer wechseln; 0 = aus; LERNEN; HAND ohne Wiederholung; STERNE-Bahn; Speichern/Laden). `--skins` schreibt `xyz_<n>.png` für jeden Skin, im ersten Skin zusätzlich Lissajous und Planet und je einen 2×-Ausschnitt des Pads.
- Offen / nicht geprüft: Hörtest in Cubase mit Serum (MIDI-Learn, Routing der CCs), Bedienung mit echter Maus (Schleuder, Mausrad), Windows- und Mac-Build laufen erst im CI. Ideen für danach (nur Liste, nichts gebaut): Shaper-Melodien (Hüllkurve zeichnen → Töne in der Skala), Rubik's Cube als Ideen-Würfel.

## 26.12.2026 (Nacht) – Akkordseite EINFACH, XYZ-Pad 2, Generator-Werkzeuge, Skins (Zweig `dev/xyz-pad`, Sicherung `backup-vor-nacht-26-12`)
Auftrag von Lucas (Liste im Gespräch, Freigabe zum Bauen): Akkordseite benutzerfreundlich und fehlerfrei, XYZ-Pad überarbeiten (Z-Kreis, CPU, mehrere Ziele, Aufnahme, Formen, Zen-Garten), Tonhöhen-Kurve, Ton-Würfel, Keyboard, Live-Memory, Zauberwürfel, Designvarianten, neues Logo, FM-1-Firmwares ansehen (`docs/FIRMWARE-RECHERCHE.md`).
- **Akkordseite, Fehler „eine Taste gehalten“:** Ursachen im Code: (1) ohne Folge blieb die Seite stumm (`progressionActive()` verlangte `progLen > 0`); (2) die gehaltene Taste verschob die Lage der Akkorde relativ zu C3 (`transpose = inputRootNote − (60 + Grundton)`), tiefe Clip-Noten wie G1 ergaben sehr tiefe Akkorde; live klang es anders als im Export; (3) nach dem Loslassen klangen die Akkorde bis zum Ende ihrer Länge weiter. Neu: Parameter `progKeys` (0 Folge spielt wie angezeigt, 1 Taste bestimmt die Lage = altes Verhalten, 2 Jede Taste = ein Akkord), `progKeyMode()` (ohne Folge immer 2), Schnitt beim Loslassen der letzten Taste (`handleNoteOff`, nicht im alten Modus), Stimmführung über den Tastenwechsel (`progKeepBuf`). Auch ältere Projekte laden mit Modus 0 (das alte Verhalten war der gemeldete Fehler); Modus 1 bleibt als Parameterwert erhalten. Die Seite merkt sich ihre Unterseite jetzt unter `chordPg` (vorher `chordPage`), damit bestehende Projekte einmal auf EINFACH öffnen.
- **Seite EINFACH** (`src/ChordEasyView.h`, in `ChordSimpleView` als Seite 2, Standard für neue Projekte): Tasten-Wahl, 8 Stil-Kacheln (`chordeasy::styles()` = Genre + Motion + Länge), drei Würfel, Akkorde der Tonart, Folge, Clip. Die Seiten FOLGE und SPIELEN sind unverändert.
- **XYZ-Pad** (`core/XyzPad.h`, `XyzPadView.h`): Bewegungen Torus, Blume, Stern, Spirale, Aufnahme (hinten angehängt); `unitPoint`/`positionOf` mit Kippen/Drehen; Überblenden (`mode2`, `morph`, `morphRounds`); `Recording` (256 Punkte, `buildRecording`, Naht geglättet), im Projekt als `xyzRec`; je Achse drei Ziele (`xyzCc?2/3`, `xyzAmt?`, `targetValue`). Ohne Kippen/Drehen/Überblenden und mit Stärke 100 % rechnen die alten Bewegungen exakt wie am 24.12. Ansicht: Z-Kreis 12–64 px, Hintergrund und Bahn als Bilder, Neuzeichnen nur bei Bewegung (sonst 5-mal pro Sekunde), Schweif 44 statt 60 Stücke mit halbem Staub, Welt Zen-Garten (`xyzWorld`).
- **Generator:** `core/PitchCurve.h` (Kurve setzt in `setPattern` die Stufen aller freien Noten, `pcOn`, `pitchCurve`; Rückgängig und Laden umgehen sie über `pcBypass`), `core/ToneDice.h` (`toneDice`, `diceTones()`), `core/Cube.h` (26 Steine mit Drehmatrix; Ecken = 8 Pattern-Blöcke, Verdrehung = Terz/Quinte; `cubeMoves`/`cubeBase` im Projekt), `core/LiveMemory.h` (Ring mit 4096 Noten, wird nach `writeOutput` gefüllt, `memBars`, `writeMemoryMidiFile()`), `src/GenTools.h` (MiniKeys, MemoryBox, CubeView), Kurven-Bedienung in `StepView`.
- **Design:** `src/Ornaments.h` (vier Muster-Welten, Fractaluc-Zeichen), Skins 8–11 in `Design.h`, Muster als Bild hinter der Oberfläche, Motiv in breiten Titelzeilen. Behoben: `Skin::saveIndex` begrenzte auf 6, „Obsidian Gold“ wurde als Graphit gespeichert.
- **Zeichenzeit XYZ-Pad gemessen** (`FractalKeysSnapshot --padbench`, Linux, Software-Zeichner, gleicher Rechner, Stand 24.12. gegen heute, Punkt in Bewegung): nur das Pad 8,4 ms → 3,6–4,1 ms pro Bild; ganze Seite 12,4 ms → 8,3 ms. Dazu wird jetzt nur noch das Pad neu gezeichnet (vorher Pad-Bereich und Achsen-Bereich bei jedem Takt der Uhr, 30-mal pro Sekunde, auch im Stillstand); steht der Punkt, sind es 5 Bilder pro Sekunde. Auf dem Mac (anderer Zeichner) nicht gemessen.
- Parameter hinten angehängt: `xyzTilt`, `xyzTurn`, `xyzMode2`, `xyzMorph`, `xyzMorphRate`, `xyzAmtX/Y/Z`, `xyzCcX2…Z3`, `xyzAmtX2…Z3`, `pcOn`, `toneDice`, `memBars`, `progKeys`. `xyzMode` hat fünf neue Einträge am Ende.
- Regression: `referenz*.txt` – 23 Akkord-Szenarien haben neue Note-Off-Zeiten (Schnitt beim Loslassen), die gespielten Noten sind identisch; alle anderen Zeilen unverändert.
- Nicht geändert: Lead-Block-Logik, Bassline-Presets, Akkord-Bewertung, Motions, „Nur Töne“ (alter Knopf), LFO-Matrix.
- Offen / nicht geprüft: Hörtest in Cubase/Ableton mit Serum; Bedienung mit echter Maus (Kurve ziehen, Würfel anklicken, Aufnahme im Pad); CPU-Last auf dem MacBook (gemessen wurde nur die Zeichenzeit unter Linux). Zurückgestellt: Melodie aus einer gespielten Note.

## 26.12.2026 (2) – NOTEN-LFO neben dem Kreis (Zweig `dev/xyz-pad`)
Rückmeldung von Lucas zur Nacht-Version: die Tonhöhen-Kurve über der Pianoroll war nicht das Gemeinte. Gewünscht: ein eigenes LFO-Feld neben dem Kreis, in das er Formen einzeichnet (frei mit der Maus **und** mit Punkten), daraus entstehen die Noten.
- **Kern** `src/core/NoteLfo.h` (reines C++, Test `tests/notelfo_test.cpp`): `Shape` = bis zu 48 freie Punkte (x, y), Übergang Linie / Weich / Stufen, `cycles` (1/2/4/8 Runden pro Pattern). `apply` setzt wie bisher nur die Stufe klingender, nicht gesperrter Noten. Stift: `Table` (97 Stützstellen), `paint`, `fromTable` (Linien-Vereinfachung auf höchstens 32 Punkte). Punkte: `insertPoint`, `movePoint` (seitlich nur bis zum Nachbarn, Enden fest), `removePoint`. Acht fertige Formen. `fromCurve` übernimmt die alte Kurve mit gleichen Tönen.
- **Engine**: `pcShape` ist jetzt die Form, die gilt (`noteLfo()`, `setNoteLfo()`), gespeichert als Projekt-Eigenschaft `noteLfo`. `setPitchCurve()` bleibt und schreibt über `fromCurve` in dieselbe Form; Projekte der Nacht-Version (nur `pitchCurve`) laden mit gleichen Tönen. `setPitchCurveOn (on, fit)`: das Anlegen an das Pattern passiert nur noch, solange die Form flach unten ist – eine gezeichnete Form bleibt beim Aus- und Einschalten. Kein neuer Parameter (`pcOn` wie bisher).
- **Oberfläche**: `src/NoteLfoView.h` (Lampe, STIFT / PUNKTE, Feld mit Noten-Balken und Playhead, Formen, Runden, Übergang). Sitzt in „RHYTHMUS & TÖNE“ links neben dem Kreis, in BASSLINE und SCHNELLE MELODIE ganz rechts; Auswahlfelder und Regler sind dafür schmaler. Zeichnen schaltet ein. Werkzeug wird im Projekt gemerkt (`nlTool`).
- **Geändert gegenüber der Nacht-Version**: in der Pianoroll wird die Linie nur noch angezeigt, nicht mehr gezogen (Punkte und Rechtsklick-Menü dort entfernt: `curveDragTo`, `showCurveMenu`). Die Pianoroll lässt sich bei eingeschaltetem Noten-LFO wieder normal bedienen (auswählen, sperren, Länge, Velocity).
- Nicht geändert: Lead-Block-Logik, Kreis, Würfel, Bassline-Presets, Ton-Würfel, Zauberwürfel, LFO-Matrix.

## 26.12.2026 (3) – ARCADE im XYZ-Pad: Pong, Asteroids, Snake (Zweig `dev/xyz-pad`)
Auftrag von Lucas (im Gespräch, Freigabe zum Bauen): klassische Arcade-Spiele ins XYZ-Pad, alle drei gleich, Test unter Windows.
- **Kern** `src/core/XyzArcade.h` (reines C++, Test `tests/xyzarcade_test.cpp`), eingebunden über `unitPoint` in `XyzPad.h`. Drei neue Bewegungen hinten angehängt: `Pong`, `Asteroids`, `Snake` (`xyzMode` und `xyzMode2` haben drei neue Einträge am Ende). Alle drei sind reine Funktionen der Runde, kein Zustand, kein Zufall zur Laufzeit – gleich im Loop und beim Export.
  - PONG: `tri (a·ph)` / `tri (b·ph + ¼)` (8 Verhältnisse), Z = `2·exp (−5·seit dem Treffer) − 1`; `pongPaddleY` (Schläger steht beim Treffer genau am Ball).
  - ASTEROIDS: Schiff mit Rand-Umlauf und leichten Bögen, 6 Brocken mit ganzen Umläufen pro Runde (Seed je Form), Z = Nähe zum nächsten Brocken mit Umlauf-Abstand (stetig).
  - SNAKE: Raster 8 × 8, 4–8 Futter je Form (Feld wird so gewählt, dass es mindestens 7 Spalten und Zeilen nutzt), Weg waagrecht-dann-senkrecht, gleichmäßiges Tempo, Z = gefressen / Anzahl.
- **Oberfläche** (`XyzPadView.h`): dritte Zeile ARCADE mit drei Knöpfen (Bereich BEWEGUNG 32 px höher, der Bereich unten entsprechend kleiner), `drawArcade` (Spielfeld, Schläger mit Trefferzähler, Brocken, Schiff, Schuss, Raster, Futter, Schlange). Bahn-Linie und Schweif setzen bei Sprüngen neu an (`jump`, `trailJump`) statt quer durchs Pad zu laufen.
- Nicht geändert: die zehn bisherigen Bewegungen, Sternenspiel, Aufnahme, Ziele/CC, Engine (`runXyz`).
- Offen / nicht geprüft: Hörtest mit Serum; die Spiele sind nicht mit Maus oder Tasten steuerbar (sie laufen im Takt) – wäre ein eigener Schritt, weil eine Steuerung von Hand nicht mehr zur Regel „gleiche Stelle im Song = gleiche Stellung“ passt.

## 26.12.2026 (abends) – ARCADE selber spielen, Retro-Look, MAZE (Zweig `dev/xyz-pad`)
Rückmeldung von Lucas: er will die Spiele selber spielen (Maus reicht fürs Erste, Tastatur offen), sie sollen wie die alten Spiele aussehen (keine Galaxie dahinter), dazu ein Labyrinth-Spiel. Die bekannte Spielfigur und ihr Name sind geschützt und werden nicht nachgebaut; eigene Figur: ein Alien, gejagt von UFOs (so besprochen).
- **Kern** `src/core/XyzPlay.h` (reines C++, Test `tests/xyzplay_test.cpp`): `PongGame`, `AsteroidsGame`, `SnakeGame`, `MazeGame` mit Zustand, Schritt in Vierteln/Sekunden, `out()` (X, Y, Z in -1..1) und `scene()` zum Zeichnen. `steerTowards` (Schlange: größere Strecke zuerst, nie zurück, weicht vor Wand/Körper zur Seite aus), `MazeGame::pathStep` (kürzester Weg durch die Gänge zur Maus, Breitensuche über 121 Felder ohne Speicher). `autoPong/…/autoMaze` bauen dieselben Szenen aus der Automatik.
- `XyzArcade.h`: Labyrinth 11 × 11 (`mazeOpen`), Rundweg der Automatik (`mazeAt`, `maze`). Neue Bewegung `Maze` hinten angehängt (`xyzMode`, `xyzMode2`: 14 Einträge).
- **Engine**: `xyzGameLive`, `xyzGameX/Y/Z` (atomar). In `runXyz` ersetzt die Stellung des Fensters die berechnete, solange `xyzGameLive` gesetzt ist und ein Spiel gewählt ist. Das Fenster setzt die Werte 30-mal pro Sekunde (danach wirkt „Glätten“ wie immer) und nimmt `xyzGameLive` zurück, wenn es schließt, die Seite nicht sichtbar ist oder AUTOMATIK gewählt wird.
- **Oberfläche** (`XyzPadView.h`): Schalter „● SELBER SPIELEN / AUTOMATIK“ oben am Pad (Projekt-Eigenschaft `xyzSelfPlay`, Standard an), vier Knöpfe in der Zeile ARCADE, `stepGame`, `drawRetro` (ersetzt `drawArcade`): schwarzer Bildschirm, Bildzeilen, Punktestand, eigene Pixelfiguren. Im Spiel werden Galaxie/Zen-Garten, Bahn, Schweif und Z-Kreis nicht gezeichnet. Maus im Spiel: bewegen = steuern, Klick = Schuss (Asteroids); Mittelpunkt verschieben geht dann nur in der AUTOMATIK.
- Bekannte Grenzen: selbst Gespieltes ist nicht an die Song-Position gebunden (nicht wiederholbar, nicht im Export) – dafür in der DAW aufnehmen. Steuerung über Tastatur/MIDI-Keyboard: offen. Nicht geprüft: echte Maus, Hörtest mit Serum.

## 26.12.2026 (nachts) – ARCADE zweite Fassung (Zweig `dev/xyz-pad`)
Rückmeldung von Lucas mit Video (XYZEN: Snake und Labyrinth) als Vorbild für die Qualität: Spiele wirkten billig, „die Hälfte abgeschnitten“. Nur die Anmutung ist Vorbild, alle Figuren, Labyrinthe und Zeichnungen sind eigene.
- **Ursache „abgeschnitten“:** das Bild des Spielfelds hing an Mittelpunkt (`xyzX/Y`) und `xyzSize`. Stand der Punkt nicht in der Mitte, lag das Feld teils außerhalb des Pads. Jetzt füllt das Feld immer den Bildschirm; Mittelpunkt/Größe gelten nur für die CC-Werte, und `fitCentre` (`XyzPad.h`, nur ab `Pong`) rückt den Mittelpunkt so weit nach innen, dass der ganze Weg in 0..127 passt.
- **Kern** `core/XyzPlay.h` neu: Schritte als Notenlänge mit Höchsttempo (`stepFor`), weiche Bewegung zwischen den Feldern, Leben, Level, Bonus, Power-Phase, Spielende, Ereignisse (`FxList`) für die Zeichnung. Snake 16 × 16, biegt erst ab 58 Grad ab (kein Zickzack). Maze: vier Labyrinthe 15 × 15 (`mazeOpen (c, r, map)`), drei Jäger, sofortiges Umdrehen. Pong: feste Schlagzahl von Schläger zu Schläger, bis 7. Asteroids: zielen im Stand, Dauerfeuer, Untertasse.
- **Bildschirm** `XyzArcadeView.h` (`ArcadeScreen`, kein Component) ersetzt `drawRetro`: eigener Bereich mit Kopfzeile und Linealen X/Y/Z, Start/Pause/Ende, Funken, Rekorde in `Dokumente/FractalKeys/arcade-rekorde.txt`. 60 Bilder pro Sekunde, bei langsamem Zeichnen 30 (`framesPerSecond`). Maus wird im Takt der Uhr direkt abgefragt.
- `XyzArcade.h`: Rundweg der Automatik an das neue Labyrinth angepasst. Pong, Asteroids und Snake der Automatik rechnen unverändert.
- Prüfwerkzeug: Klick-Tests je Spiel (Mittelpunkt absichtlich am Rand, Start, CC-Bereich, Ende, Pause, Automatik), `--padbench` misst die Spiele, `xyzplay_test` spielt ganze Partien.
- Nicht geändert: die anderen Bewegungen, Sternenspiel, Aufnahme, Ziele/CC, Lead, Bassline, Akkorde, Parameterliste.
- Nicht geprüft: echte Maus in Cubase/Ableton, Hörtest mit Serum. Offen: Tastatur-Steuerung.
