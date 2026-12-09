# FractalKeys – Entwicklungsplan: intelligente musikalische Engine

Stand 9.12.2026. **Nur Analyse und Planung, kein Code geändert.** Wartet auf Freigabe.
Grundlage: Code auf `dev/voice-to-melody` (`ec07447`), `main` (`458d191`), `docs/MELODY-ENGINE.md`, `docs/VISION.md`, `docs/AKKORDE-AUSBAU.md`, Projektbericht vom 9.12., `docs/OPEN-SOURCE-RESEARCH.md` und `docs/COMMERCIAL-PLUGIN-RESEARCH.md` (beide auf `research/open-source`, getrennt gehalten).

## Kurzfassung

- Der Plan folgt deiner Reihenfolge A → E, mit **drei Änderungen**:
  1. Vorne kommt eine kurze **Phase 0** (Absicherung und Messung).
  2. Die **Lock-Grundlage** wandert schon in Phase A.
  3. Eine **schlanke Phrasen-Ansicht** (Vorstufe des MIDI-Editors) kommt in Phase D, weil Sperren und Vergleichen ohne Ansicht nicht bedienbar sind.
- **Herzstück** ist ein gemeinsamer Bewerter: Er erzeugt Kandidaten, bewertet sie nach benannten Kriterien und wählt mit plattformfestem, gewichtetem Zufall. Live (pro Anschlag) und offline (ganze Phrase) nutzen denselben Bewerter.
- **Gemeinsames Phrase-Format:**
  - ganzzahlige Ticks (960 PPQ),
  - Herkunft und Lock je Note,
  - Seed und Parameter je Phrase.
  - Bestehende Formate bleiben unverändert; es kommen nur Übersetzer dazu.
- **Fünf Entscheidungen** brauchen deine Zustimmung (Abschnitt 13).

---

## 1. Ist-Zustand (am Code geprüft)

| Bereich | Stand | Beleg |
|---|---|---|
| Melody Engine Phase 1 | fertig, auf `dev/melody-engine` und `dev/voice-to-melody`; in Cubase erfolgreich getestet | `src/core/MelodyEngine.h` (232 Zeilen), Processor `melody*` |
| Entscheidungslogik heute | **eine** Bewertungsfunktion `rate()` mit festen Gewichten; der Seed wirkt nur bei Gleichstand; genau 1 Note pro Anschlag; Kandidaten ±9 Halbtöne | `MelodyEngine.h` |
| Harmonie-Kontext | aktueller und nächster Akkord über `melodyContextAt` (ohne Speicheranforderung, eigener Puffer). Bestehender Code nutzt `progRootAtBeat`/`getProgression` (legt Vektoren an, auch im Audio-Thread) | `PluginProcessor.cpp` |
| Akkord-Bewertung | `ChordScore.h`: gemeinsame Töne, Stimmführung, Quintenkreis, Spannung, Skalentreue, Funktion, `rate`, `alternatives`, `pick`. **Noch von nichts benutzt** | `src/core/ChordScore.h` |
| Zufall | 74 Stellen mit `std::*_distribution` (je Compiler verschieden). Plattformfester, zustandsloser Hash schon vorhanden: `density::mix`/`rand01` | `src/core/Density.h` |
| Notenformate | **etwa 15** verschiedene, siehe unten | `src/core/*.h` |
| Pattern-Austausch mit dem Audio-Thread | SpinLock (`patternLock`), im Audio-Thread `ScopedTryLock` + Kopie | `PluginProcessor.cpp` ~5546 |
| Lock/Herkunft | `Step.locked` (beim Würfeln behalten), `Step.manual` (Handwert), `Step.prob`/`velVar` (Wahrscheinlichkeit) – nur im Generator-Pattern | `Pattern.h` |
| Varianten | Rückgängig-Verlauf (64 Stände); A/B nur in der versteckten Generator-Zentrale (`abNewVariation`) | `Pattern.h` `PatternHistory` |
| Motive | keine Motiv-Struktur; Ansätze: `LeadBlocks.h`, `LeadVary.h`, `Transform.h` (Umkehrung usw. auf dem Pattern), Dialog-Antworten | `src/core` |
| Stimme | Notenliste in Sekunden (`voice::Note`), im Projekt gespeichert | `VoiceTranscribe.h` |
| Tests | 54 Kern-Tests, 131 Prüfstellen im Plugin, REGDUMP nur auf dem Mac; der MIDI-Test-Job darf scheitern, ohne dass die CI rot wird | `.github/workflows/build.yml` |
| Messung | CPU/RAM nie gemessen | – |

**Die etwa 15 Notenformate:**
- `Step`/`Pattern` und `NoteEvent` (`Pattern.h`),
- `ArpEvent` (`StepArp.h`),
- `journey::Event`, `helix::Event`, `gen::Event`,
- `MusterPlay::Step`,
- `TNote` (`ChordPlus.h`), `LNote` (`ChordLibrary.h`),
- `Harmony::Hit`, `BassStyles::Note`,
- `dialog::NoteIn`/`NoteOut`, `MelodyNote` (`Melody.h`),
- `voice::Note`, `MelodyCapNote`.

Genau davor warnt `docs/VISION.md`: Ohne gemeinsames Format können die Engines nicht miteinander arbeiten.

**Git-Sonderfall:**
- `main` enthält die Melody-Engine-Commits **und** deren Rücknahme (`458d191`).
- Ein normaler Merge der Entwicklungszweige brächte den Melody-Code nicht nach `main`.
- Lösung zum Release-Zeitpunkt: auf einem Release-Zweig zuerst die Rücknahme selbst zurücknehmen (`git revert 458d191`), dann mergen, dann den Inhalt mit `git diff` gegen den Entwicklungszweig prüfen. Bis dahin wird `main` nicht berührt.

## 2. Wiederverwendbare Bausteine

| Baustein | Wiederverwendung |
|---|---|
| `MelodyEngine.h`: Note-On/Off-Tabelle, Zählung, Kontext-Masken | Live-Pfad der neuen Engine (bleibt zuständig für MIDI-Sicherheit) |
| `ChordScore.h` | Akkord-Kriterien (Funktion, Spannung, Stimmführung), Alternativen, später Harmonisierung |
| `Density.h` (`mix`, `rand01`) | Kern des plattformfesten Zufalls |
| `NoteEdit.h` | Mausrad-Bearbeitung in der Phrasen-Ansicht und im Editor |
| `Theory.h`, `Scales.h`, `Muster.h` (`Chord`, `chordIntervals`) | Tonmaterial, Akkorde |
| `Relations.h` (Kick-Raster, Energie) | Teil des HarmonyContext (Kick-Plätze, Energiekurve) |
| `Transform.h`, `LeadVary.h` | Vorbilder für Motiv-Umformungen (bleiben unverändert) |
| Melodie-Aufnahme (lock-frei), `writeMelodyMidiFile` | Live = Export für alle neuen Pfade |
| Hintergrund-Thread (`voicePool`) | Offline-Berechnung von Phrasen, Varianten, Analyse |
| `tools/Metrics.h`, REGDUMP, `Snapshot.cpp` | Qualitäts-Kennzahlen und Regression |

## 3. Fehlende technische Voraussetzungen

1. Gemeinsames **Phrase-Format** mit Übersetzern.
2. **HarmonyContext** als vorberechnete, lock-frei veröffentlichte Zeitachse (statt `getProgression` pro Note).
3. **Engine-Schnittstelle** und **Bewerter-Rahmen** (Kriterien, Profile, Begründungen).
4. **Plattformfester Zufall** für alle neuen Funktionen.
5. Speicherort für viele Engine-Einstellungen **außerhalb der Host-Parameter** (versioniert im Zustand).
6. **Messbank** (CPU pro Szenario, Speicheranforderungen im Audio-Thread) und strengere CI.
7. Eine **Phrasen-Ansicht** (Anzeigen, Sperren, Vergleichen), später der volle Editor mit Zoom.

## 4. Architektur des gemeinsamen Phrase-Formats

Neue Datei `src/core/Phrase.h`, ohne JUCE.

```
namespace psy::phrase
  constexpr int kPPQ = 960;                       // ganzzahlig: plattformgleich, exakt, passt zum MIDI-Export
  enum class Origin : uint8_t { Generated, Edited, Imported, Voice, Live, Chord };
  struct Note {
      int64_t  start;      // Ticks ab Phrasenbeginn
      int32_t  length;     // Ticks
      uint8_t  pitch;      // MIDI, absolut
      uint8_t  velocity;   // 1..127
      uint8_t  voice;      // Stimme/Ebene/Kanal (0 = Haupt)
      uint8_t  flags;      // Locked, Glide, Accent, Ornament, Tie …
      Origin   origin;
      uint16_t motifId;    // 0 = keinem Motiv zugeordnet
      int8_t   degree;     // Skalenstufe (für Neu-Harmonisierung), kNoDegree = chromatisch
      uint8_t  prob;       // Spielwahrscheinlichkeit 0..255 (255 = immer)
  };
  struct Provenance { uint32_t engine; uint16_t engineVersion; uint64_t seed; uint64_t paramsHash; };
  struct Phrase { std::vector<Note> notes; int64_t length; Provenance prov; uint16_t formatVersion = 1; };
  template <int N> struct PhraseBuffer { std::array<Note, N> notes; int count; int64_t length; };   // für den Audio-Thread
```

**Begründungen**
- **Ganzzahlige Ticks** statt Beats als `double`: identisch auf Windows und Mac, exakte Gleichheit in Tests, direkt MIDI-fähig. Umrechnung nur an den Rändern (Pattern-Steps, Sekunden der Stimme).
- **Tonhöhe absolut plus Skalenstufe:** Die absolute Tonhöhe ist das, was klingt. Die Stufe erlaubt Transposition und Neu-Harmonisierung ohne Rätselraten.
- **Herkunft und Lock je Note:** Grundlage für PRESERVE (Handarbeit nicht anfassen), Varianten und den Editor.
- **Provenance (Engine, Version, Seed, Parameter-Hash):** Jedes Ergebnis ist nachvollziehbar und neu erzeugbar; wichtig für Regressionstests.
- **`PhraseBuffer`** mit fester Größe: Austausch mit dem Audio-Thread über vorab angelegte Puffer und atomaren Index-Tausch. **Keine Sperre und keine Speicheranforderung** im Audio-Thread.
- **Speichern:** kompaktes, versioniertes Textformat im Projektzustand (wie `vtmNotes`); unbekannte Felder späterer Versionen werden ignoriert, fehlende bekommen Standardwerte.

**Übersetzer** (neu, bestehende Typen bleiben unverändert):
- Pattern ↔ Phrase: verlustfrei; Ratchet, Trill, Chroma, Manual werden in Flags bzw. Erweiterungsfelder übernommen.
- NoteEvent, ArpEvent, Reise- und Helix-Events, `voice::Note`, `MelodyCapNote` → Phrase.
- Für jeden Übersetzer gibt es einen Hin-und-zurück-Test.

**Akkorde** brauchen ein eigenes, schlankes Format `ChordSequence`: Akkord + Start + Länge + Lock + Herkunft. Es baut auf `psy::Chord` auf, weil ein Akkord mehr ist als seine Noten (Funktion, Erweiterung, Slash-Bass).

## 5. HarmonyContext und Engine-Schnittstelle

**HarmonyContext** (`src/core/HarmonyContext.h`):
- Vorberechnete Zeitachse: Akkord-Spannen (Start, Ende, Akkord, Funktion, Akkordton-Maske, Spannungston-Maske), Skala, Grundton, Kick-Raster, Energiekurve.
- Wird **im GUI- oder Hintergrund-Thread** gebaut, sobald sich Akkordfolge, Längen oder Tonart ändern.
- Wird über zwei vorab angelegte Puffer und eine atomare Generationsnummer veröffentlicht.
- **Abfragen:** `chordAt(tick)`, `nextChange(tick)`, `functionAt`, `isChordTone`, `tensionTones`, `metricWeight(tick)`.
- Abnahme: liefert für alle Positionen **dieselben Akkorde** wie `progRootAtBeat`/`melodyContextAt`. Bestehender Code wird nicht umgestellt.
- Später (Phase E) zusätzlich eine **Belegungs-Liste**: Welche Engine spielt wann welchen Ton? Daraus entsteht Kollisionsvermeidung, etwa keine kleine Sekunde zwischen Bass und Melodie auf betonter Zeit.

**Engine-Schnittstelle** (`src/core/EngineApi.h`):

```
struct Request  { const Phrase* source; HarmonyView harmony; Settings settings; uint64_t seed; float strength; float courage; };
struct Decision { int noteIndex; int chosenPitch; float score; std::array<CriterionScore, kMaxCriteria> parts; ReasonCode reason; };
struct Result   { Phrase phrase; std::vector<Decision> decisions; };
Result interpret (const Request&);     // offline, Hintergrund-Thread
LiveDecision decideLive (const LiveState&, const HarmonyView&, const Settings&);   // pro Anschlag, feste Puffer
```

Beide Wege rufen **denselben Bewerter** auf. Live entscheidet nur über die nächste Note, offline über die ganze Phrase.

## 6. Melody-Engine-Intelligenz (PRESERVE / INTERPRET / TRANSFORM)

**Kriterien** (jedes liefert 0..1 und eine Begründung):

| Kriterium | misst |
|---|---|
| Skalentreue | Ton in der Skala, Leitton-Ausnahme |
| Akkordbezug | Akkordton, Spannungston passend zur Funktion; auf betonter Zeit stärker gewichtet |
| Stimmführung | Schrittbewegung, Sprunggröße, Sprung-Ausgleich (nach großem Sprung Gegenrichtung) |
| Kontur | Richtung wie Vorlage; Spannungsbogen über die Phrase (Ziel-Hochpunkt) |
| Rhythmus | metrische Betonung, Kick-Plätze, Dichte |
| Treue zur Vorlage | Abstand zur gespielten/ursprünglichen Note (**Änderungskosten**) |
| Motivtreue | Ähnlichkeit zum aktiven Motiv (ab Phase C) |
| Wiederholung ↔ Neuheit | Ausgleich gegen Monotonie und Beliebigkeit |
| Auflösung | Spannung → Auflösung beim Akkordwechsel (nächster Akkord bekannt) |
| Lage | Tonumfang, Registergrenzen |
| Zusammenspiel | Reibung mit Bass und Akkorden (ab Phase E) |

**Steuerung**
- **Eingriffsstärke** (0..1, ein Regler): blendet stufenlos von PRESERVE (0) über INTERPRET (0,5) zu TRANSFORM (1).
  - Jedes Profil ist ein Satz Kriterien-Gewichte; dazwischen wird interpoliert.
  - PRESERVE hat sehr hohe Änderungskosten: Eine Note ändert sich nur, wenn der Gewinn eine Schwelle übersteigt, sonst bleibt sie exakt.
- **Mut** (0..1): steuert die Temperatur der Auswahl. 0 = immer der beste Kandidat (deterministisch), 1 = breite, gewichtete Auswahl aus den besten K.
- Die drei Modus-Tasten setzen die Eingriffsstärke auf 0 / 0,5 / 1. Feinjustieren geht über den Regler.
- **Live-Grenze:** Live kann die Tonhöhe frei wählen. Rhythmus und zusätzliche Noten wären zeitgesteuerte Noten nach dem Anschlag. Das ist möglich (ohne Latenz für die gespielte Note), aber eine eigene Entscheidung (Abschnitt 13). Offline (Phrase) darf TRANSFORM auch Rhythmus und Notenzahl ändern.
- **Begründung:** Jede Entscheidung trägt die zwei wichtigsten Gründe („Akkordton · Schritt abwärts wie gespielt“). Live werden sie im LIVE-Bereich angezeigt, offline in der Phrasen-Ansicht.

## 7. Probability-, Seed- und Mutations-Architektur

- **Plattformfester Zufall** (`src/core/Rng.h`): zustandsloser Hash auf Basis von `density::mix`, Schlüssel (Seed, Zweck, Position in Ticks, Versuch).
  - Daraus folgt: unabhängig von der Reihenfolge (ein neuer Wurf verschiebt keine anderen), gleich auf Windows und Mac, gleich live und im Export.
  - In neuem Code wird **keine** `std::*_distribution` verwendet; die Umrechnung in Zahlen ist selbst definiert.
- **Seed-Hierarchie:** Projekt → Engine → Variante (A–D) → Entscheidung. „Neu würfeln“ ändert den Varianten-Seed, die Bedienung bleibt reproduzierbar.
- **Gewichtete Auswahl:** Kandidaten bewerten → die besten K → Gewichte aus Punktzahl und Temperatur (Mut) → Wurf. Der gewählte Kandidat und seine Wahrscheinlichkeit werden protokolliert.
- **Wahrscheinlichkeit je Note** (`prob` im Format): bleibt so, wie der Generator sie kennt; neu für Melodie und Varianten.
- **Mutation** (nur auf ungesperrten Noten):
  - Tonhöhe: über den Bewerter neu wählen,
  - Rhythmus: teilen, zusammenfassen, im Raster verschieben,
  - Verzierung: einfügen oder entfernen,
  - Motiv-Umformung.
  - Die **Mutationsstärke** bestimmt, welcher Anteil der Entscheidungen neu gewürfelt wird. Die Auswahl selbst ist reproduzierbar per Hash.
- **Bestehende 74 Stellen:** zuerst messen (REGDUMP unter Windows), dann gesondert entscheiden. Eine Änderung würde Ergebnisse alter Projekte verändern, deshalb nur mit Freigabe.

## 8. Varianten- und Motivsystem

**Motive** (`src/core/Motif.h`, Phase C):
- **Signatur:** Intervalle (in Skalenstufen und Halbtönen), Rhythmus (Abstände als Verhältnisse), Konturklasse, Länge.
- **Ähnlichkeit:** gewichtete Edit-Distanz über Intervalle und Rhythmus. Sie findet ein Motiv auch transponiert, umgekehrt oder in anderem Tempo wieder.
- **Gedächtnis:** feste Größe (z. B. 16 Motive), live aus dem Spiel gefüllt, offline aus Phrasen.
- **Umformungen:** Wiederholung, Sequenz (diatonisch), Umkehrung, Krebs, Augmentation, Diminution, Fragment, **Antwort** (Rhythmus behalten, Schluss auf stabilem Akkordton), **Übertragung auf einen neuen Akkord über Stufen**.
- **Phrasenplanung:** Phrasenlänge, Frage/Antwort, Kadenzziele aus dem HarmonyContext.

**Varianten** (`src/core/Variants.h`, Phase D):
- `VariantSet<T>` für `T` = Phrase oder ChordSequence. Vier Slots A–D mit Inhalt, Seed, Eltern-Slot, Stärke und Name. Gespeichert im Zustand (versioniert).
- **Lock/Freeze:** Notenebene (Flag), Motivebene (alle Noten eines Motivs) und Parameterebene (Regler einfrieren).
  - Gesperrtes ist in **allen** abgeleiteten Varianten identisch; das wird getestet.
- **Weiterentwickeln:** neuer Slot aus einem Eltern-Slot mit einstellbarer Stärke; nur ungesperrte Bereiche ändern sich.
- **Kombinieren:** taktweise oder motivweise aus Slots zusammensetzen.
- **Umschalten** live ohne hängende Noten: Der Wechsel passiert am Taktanfang, über dieselbe Note-Off-Logik.
- **Wiederverwendung:**
  - Melody Engine zuerst,
  - dann der Generator (Pattern ↔ Phrase; das ist das Pattern-Memory aus dem Master-Plan),
  - dann die Akkorde (ChordSequence).
- **Phrasen-Ansicht** (schlank, eigene Komponente, nicht der `StepView`): Noten anzeigen, sperren durch Übermalen, Slots vergleichen, Original gegen Ergebnis. Der volle Editor mit Zoom baut später darauf auf.

## 9. Harmonische Intelligenz und Akkordverbindung

- **`ChordScore.h` einbinden und ausbauen** (bestehende Funktionen bleiben):
  - **Melodie-Passung:** gewichtete Melodietöne je Akkordabschnitt, Gewicht = Dauer × Betonung.
  - **Übergangsbewertung nach Funktion** (T/S/D, Kadenz) und **Tonnetz-Abstand** (P/L/R-Schritte).
  - **Harmonisieren:** zu einer Melodie die beste Akkordfolge per Viterbi-Suche, für Stimme und Melodie.
  - **Alternativen-Raster** für die Akkordseite.
- **Melody Engine nutzt:**
  - Funktion des aktuellen Akkords (Dominante → Auflösung zum nächsten Akkord vorbereiten),
  - Spannungstöne nach Funktion,
  - **Top-Note-Linie** der Akkorde als Leitlinie (Gegenbewegung oder Terz-Parallelen),
  - Bass-Grundton als unterste Referenz.
- **Bassline:** Das bestehende „Bass folgt der Akkordfolge“ bleibt unverändert. Neu und optional: Der Bass liest den HarmonyContext (z. B. Durchgangston vor dem Akkordwechsel).
- **Bestehende Akkordfunktionen bleiben unverändert.** Das sichern REGDUMP, die Harmony-Style-Fingerabdrücke und die MIDI-Tests.

## 10. Abhängigkeiten

```mermaid
graph TD
  P0[Phase 0: Absicherung, Messbank, plattformfester Zufall] --> A1[A: Phrase-Format + Übersetzer]
  P0 --> A3[A: HarmonyContext]
  A1 --> A4[A: Engine-Schnittstelle + Bewerter-Rahmen]
  A3 --> A4
  A4 --> B[B: P/I/T, Kriterien, Mut, Begründungen]
  A1 --> C[C: Motive + Phrasen]
  B --> C
  A1 --> D[D: Varianten A–D, Lock, Phrasen-Ansicht]
  B --> D
  C --> D2[D: motivweises Sperren/Kombinieren]
  A3 --> E[E: Engines verbinden, ChordScore, Belegung]
  B --> E
  D --> VC[Voice C/D, voller MIDI-Editor mit Zoom]
```

## 11. Phasen, Arbeitspakete, Abnahme

Aufwand als grobe Größe: **S** etwa 1 Sitzung, **M** 2–3, **L** 4–6. Jede Phase hat einen eigenen Arbeitszweig mit festgehaltenem Ausgangs-Commit. Kein Merge nach `main` ohne Freigabe.

### Phase 0 – Absicherung und Messung (S–M)
| Paket | Inhalt |
|---|---|
| 0.1 | Integrationszweig `dev/engine` von `dev/voice-to-melody`; Merge-Plan für den Release-Zeitpunkt (Rücknahme zurücknehmen, Diff-Prüfung) dokumentieren |
| 0.2 | CI: fehlgeschlagene MIDI-Tests machen den Lauf rot (eigener Schritt ohne „Fehler erlaubt“); Screenshots bleiben tolerant |
| 0.3 | REGDUMP zusätzlich unter Windows erzeugen und mit dem Mac vergleichen → Bericht zur Plattform-Gleichheit |
| 0.4 | Messbank `--bench`: CPU pro Szenario (Mittel, 99 %, Maximum), Zähler für Speicheranforderungen im Audio-Thread |
| 0.5 | `Rng.h` (plattformfester Zufall) mit Tests (feste Erwartungswerte) |

**Abnahme:**
- Ein absichtlich falscher Test färbt die CI rot.
- Der Windows/Mac-Vergleich liegt vor.
- Bench-Werte für alle Module sind dokumentiert.
- `Rng.h` liefert auf beiden Plattformen identische Folgen.

### Phase A – Phrase-Format, HarmonyContext, Engine-Schnittstelle (L)
| Paket | Inhalt |
|---|---|
| A1 | `Phrase.h`, `PhraseBuffer`, Speicherformat v1, Tests |
| A2 | Übersetzer Pattern, NoteEvent, ArpEvent, Reise/Helix, `voice::Note`, `MelodyCapNote`; Hin-und-zurück-Tests |
| A3 | `HarmonyContext.h`: Bau im Hintergrund, lock-freie Veröffentlichung; Melody Engine liest daraus |
| A4 | `EngineApi.h`, Kriterien-Rahmen, Begründungs-Codes; die heutige `rate()`-Logik als Kriterien abgebildet |
| A5 | Engine-Einstellungen im Zustand (versioniert); nur wenige Host-Parameter (Abschnitt 13) |

**Abnahme:**
- Alle Übersetzer verlustfrei (Hin und zurück identisch).
- HarmonyContext liefert an jeder Position dieselben Akkorde wie heute.
- **Melody Engine Phase 1 ist nach dem Umbau bit-identisch** (MIDI-Tests und eine neue Golden-Datei).
- REGDUMP identisch.
- 0 Speicheranforderungen pro Block im neuen Code (Bench).

### Phase B – Melody Engine Intelligence (L)
| Paket | Inhalt |
|---|---|
| B1 | Alle Kriterien aus Abschnitt 6 außer Motivtreue/Zusammenspiel |
| B2 | Profile PRESERVE/INTERPRET/TRANSFORM, Eingriffsstärke, Mut, Seed |
| B3 | Nächster Akkord: Vorbereitung und Auflösung; Spannungstöne nach Funktion |
| B4 | Offline-Weg: aufgenommene Darbietung, MIDI-Import und Stimme als Phrase interpretieren, Ergebnis vorhören und exportieren |
| B5 | Begründungen im LIVE-Bereich |
| B6 | *(optional, eigene Freigabe)* Live-Zusatznoten (Verzierungen im Raster nach dem Anschlag) |

**Abnahme:**
- Eingriffsstärke 0: Töne in der Skala bleiben **exakt** unverändert, außerhalb wird minimal korrigiert.
- Die Änderungsrate steigt nachweislich mit dem Regler.
- Mut 0 ist deterministisch; Mut > 0 ist reproduzierbar per Seed.
- Kennzahlen (Intervallverteilung, Akkordtöne auf betonter Zeit) liegen je Profil im Zielbereich.
- Live = Export; keine hängenden Noten.
- CPU pro Anschlag liegt unter einem festgelegten Grenzwert (aus der Bench).
- Dein Hörtest in Cubase ist bestanden.

### Phase C – Motiv- und Phrasenintelligenz (L)
| Paket | Inhalt |
|---|---|
| C1 | Motiv-Signatur, Ähnlichkeit, Gedächtnis |
| C2 | Umformungen und Übertragung auf Akkorde |
| C3 | Phrasenplanung: Frage/Antwort, Kadenzziele, mehrtaktige Entwicklung |
| C4 | Kriterien Motivtreue und Wiederholung ↔ Neuheit im Bewerter |
| C5 | Live: Motivgedächtnis aus dem Spiel beeinflusst spätere Entscheidungen |

**Abnahme:**
- Bekannte Motive werden auch transponiert, umgekehrt oder augmentiert wiedererkannt (Test).
- Entwickelte Phrasen enthalten das Motiv nachweislich (Ähnlichkeit über Schwelle).
- Keine bloße Kopie (Neuheit über Schwelle).
- Hörtest bestanden.

### Phase D – Varianten und Evolution (L)
| Paket | Inhalt |
|---|---|
| D1 | `Variants.h` (generisch), Speicherung im Zustand |
| D2 | Lock/Freeze auf Noten-, Motiv- und Parameterebene in allen Mutationen |
| D3 | Weiterentwickeln, Kombinieren, Umschalten am Taktanfang |
| D4 | Phrasen-Ansicht (Anzeigen, Sperren, Vergleichen) und Slots A–D für die Melody Engine |
| D5 | Übertragung auf Generator (Pattern-Memory) und Akkorde (ChordSequence) |

**Abnahme:**
- 1000 zufällige Mutationen ändern keine einzige gesperrte Note.
- Slots sind reproduzierbar.
- Umschalten ohne hängende Noten, Live = Export je Slot.
- Generator- und Akkord-Verhalten ohne Slots bleibt unverändert (REGDUMP).

### Phase E – Verbindung der Engines (M–L)
| Paket | Inhalt |
|---|---|
| E1 | Akkorde schreiben den HarmonyContext; Top-Note-Linie für die Melody Engine |
| E2 | Optional: Bassline liest den HarmonyContext (bestehendes „Bass folgt der Akkordfolge“ bleibt) |
| E3 | Belegungs-Liste und Kollisionsvermeidung zwischen Engines (optional) |
| E4 | `ChordScore`-Ausbau: Alternativen-Raster, Harmonisieren (Melodie/Stimme → Akkorde) |

**Abnahme:**
- Alles Neue ist standardmäßig aus, und dann ist das Verhalten identisch (REGDUMP, MIDI-Tests).
- Mit Kollisionsvermeidung gibt es keine kleine Sekunde zwischen Bass und Melodie auf betonter Zeit (Test).
- Harmonisieren liefert für Testmelodien plausible Folgen; die Bewertung ist nachvollziehbar.

**Danach:**
- Voice C/D (Korrektur, Quantisierung, Übernahme, Akkordvorschläge aus der Stimme),
- voller MIDI-Editor mit Zoom,
- Strum/Humanize und weitere Akkord-Ideen aus der kommerziellen Recherche.

## 12. Risiken und Regressionstests

| Risiko | Gegenmaßnahme / Test |
|---|---|
| Neuer Code verändert bestehendes Verhalten | REGDUMP identisch; Phase-1-Golden-Test; alles Neue standardmäßig aus |
| Audio-Thread blockiert / Speicheranforderungen | lock-freie Puffer; Bench-Zähler = 0 pro Block für neuen Code |
| Hängende Noten bei Varianten-Wechsel, Moduswechsel, Live-Zusatznoten | MIDI-Tests (Wechsel bei gehaltenen Tasten, PANIC, Preset), Dauertest mit zufälligen Ereignissen |
| Unterschied Windows/Mac | `Rng.h`; REGDUMP auf beiden Plattformen; Golden-Hashes für neue Engines auf beiden |
| Live ≠ Export | bestehender Aufnahme-Vergleich, auf neue Pfade ausgeweitet |
| CPU-Last durch Kandidaten-Bewertung | K begrenzt; Bench mit Grenzwert pro Anschlag und Block |
| Rückwärtskompatibilität (Zustand, Parameter) | Parameter nur hinten; Speicherformat versioniert; alte Projekte ohne neue Felder laden unverändert (Test) |
| Musikalisch „richtig, aber langweilig“ | Neuheits-Kriterium, Kennzahlen, Hörtests als Abnahme |
| Zu viele Regler | Drei Haupt-Regler (Eingriffsstärke, Mut, Seed) + Modus-Tasten; Details in einer Experten-Ansicht |
| Merge-Falle | Release-Vorgehen aus Abschnitt 1; Diff-Prüfung vor jeder Übernahme |
| GPL/AGPL-Ideen versehentlich zu nah am Original | eigene Entwürfe, eigene Zahlen nach Gehör, kein Blick in fremden Code während der Umsetzung |

## 13. Entscheidungen, die deine Zustimmung brauchen

1. **Phase 0 vorziehen und die Reihenfolge A → B → C → D → E** mit den genannten Anpassungen?
2. **Integrationszweig** `dev/engine` auf Basis von `dev/voice-to-melody`, also mit Melody Engine und Stimme?
3. **Einstellungen:** Nur Modus, Eingriffsstärke, Mut und Seed werden Host-Parameter (automatisierbar). Alle Detail-Gewichte kommen versioniert in den Projektzustand (nicht automatisierbar).
4. **Live-Zusatznoten** (Verzierungen nach dem Anschlag) in Phase B als eigenes, abschaltbares Paket – ja oder später?
5. **Bestehende Zufallsstellen** (74 × `std::*_distribution`): nach der Messung in Phase 0 entscheiden wir getrennt. Eine Umstellung würde Ergebnisse alter Seeds ändern.

## 14. Getroffene technische Detailentscheidungen (eigenständig, dokumentiert)

- Zeitbasis 960 Ticks pro Viertel, ganzzahlig.
- Akkorde bekommen ein eigenes Format (`ChordSequence`) neben `Phrase`.
- Der Bewerter ist eine gemeinsame Bibliothek für live und offline. Die MIDI-Sicherheit bleibt im bestehenden Live-Kern (`MelodyEngine.h`).
- Varianten-Umschaltung am Taktanfang.
- Keine Übernahme fremden Codes. Ideen aus der Recherche werden in eigenen Worten und mit eigenen Zahlen umgesetzt.

---

# Phase 0 – Ergebnis (9.12.2026, Zweig `dev/engine`, Commit `a2604c9`)

Freigegeben vom Nutzer: Phase 0 und danach Phase A. Entscheidungen:
- Host-Parameter nur für Modus, Eingriffsstärke, Mut und Seed.
- Live-Zusatznoten später.
- Die 74 bestehenden Zufallsstellen bleiben unverändert.

## Umgesetzt

| Paket | Ergebnis |
|---|---|
| 0.1 | `dev/engine` angelegt von `dev/voice-to-melody` (`ec07447`); Planungsdoku und beide Recherchen übernommen (Cherry-Pick, nur Doku). `main`, `dev/melody-engine`, `dev/voice-to-melody` unverändert. Release-Vorgehen für die Merge-Falle: Abschnitt 1 |
| 0.2 | CI streng: Der Testjob darf nicht mehr scheitern, ohne den Lauf rot zu machen. Jede FAIL-Zeile oder eine fehlende Zeile „MIDI-Tests gesamt: alle bestanden“ = Fehler. REGDUMP-Abweichung = Fehler. Uploads/Screenshot-Ablage bleiben tolerant. Test-Downloads `test-*` erst nach bestandenen Tests. Neue Gesamt-Zusammenfassung am Ende der MIDI-Tests (die alte Zeile stand mitten im Lauf) |
| 0.3 | Neuer Job „Windows-Pruefung“: REGDUMP unter Windows gegen die Mac-Referenz (Information), Plattform-Check (streng), Messbank |
| 0.4 | `FractalKeysSnapshot --bench`: 9 Szenarien, je 2000 Blöcke à 512 Samples bei 48 kHz, Host 140 BPM; Zeit pro `processBlock` und Speicheranforderungen pro Block (eigener `operator new` nur im Test-Werkzeug) |
| 0.5 | `src/core/Rng.h`: plattformfester, zustandsloser Zufall (Hash über Seed, Zweck, Position, Versuch; eigene Umrechnung, keine `std::*_distribution`). Test `tests/rng_test.cpp` mit festen Erwartungswerten; `--platform` prüft dieselben Werte im Plugin-Build |

## Ergebnisse

**Tests (CI, Lauf 48372422315):** Kern-Tests 55/55 lokal; MIDI-Tests gesamt alle bestanden (186 OK); REGDUMP Mac identisch mit der Referenz; Plattform-Check Windows **und** Mac identisch; Builds Windows/Mac grün.

**Windows gegen Mac (REGDUMP, 129 Zeilen):**
- **Identisch** (64 Zeilen): alle 274 Bassline-Presets (Pattern und MIDI), Akkord-Engine, Voicings, Rhythmen, Akkordlängen, Spannung, Evolve, Chaos, Geometrie-Formen, ARP-Richtungen, Melodie-Import, Reise.
- **Verschieden** (65 Zeilen):
  - KOSMOS (Klassisch, Stern, Torus, Coltrane, Messiaen, Kosmos-Reise): Tonfolge verschieden, Velocity gleich,
  - Helix-Modus 0,
  - Generator gewürfelt (`generator0/1`),
  - ARP mit Zufall (`arp.steps1/2`),
  - Generator-Zentrale (52 Zeilen).
- **Bedeutung:** Alles, was mit gespeichertem Seed würfelt und dabei `std::*_distribution` nutzt, klingt unter Windows anders als auf dem Mac. Fest gespeicherte Inhalte (Presets, gezeichnete Pattern, Akkordfolgen) sind nicht betroffen.
  - Praktisch relevant, wenn ein Projekt zwischen Cubase/Windows und Ableton/Mac wandert und dort neu gewürfelt oder ein seed-basiertes Modul abgespielt wird.
  - Laut Freigabe wird an den 74 Stellen **nichts geändert**. Eine Umstellung wäre eine eigene Analyse mit Freigabe und würde die gespeicherten Seeds einer der beiden Plattformen ändern.

**Messbank (Mittel / 99 % / Maximum in µs pro Block à 10,67 ms; Speicheranforderungen pro Block):**

| Szenario | Windows | Mac (CI, Intel) | Alloc/Block (Mittel, max) |
|---|---|---|---|
| Leerlauf | 4,7 / 7,8 / 27,7 | 6,2 / 11,8 / 80,0 | 0 / 0 |
| Bassline Hi-Tech 1 | 4,5 / 7,6 / 25,0 | 5,1 / 10,2 / 20,2 | 0 / 1 |
| Lead gewürfelt | 4,3 / 6,3 / 18,3 | 4,6 / 7,2 / 13,1 | 0 / 0 |
| KOSMOS | 11,4 / 22,7 / 37,5 | 16,0 / 62,6 / 414,5 | 20,5 / 45 |
| AKKORDE + ARP | 37,2 / 54,3 / 168,9 | 46,3 / 84,1 / 263,6 | 148 / 215 |
| DIALOG Gegenstimme | 4,6 / 6,5 / 21,0 | 5,3 / 10,1 / 75,3 | 1,5 / 15 |
| STIMMEN (5) | 32,1 / 56,9 / 86,4 | 51,3 / 102,3 / 247,1 | 172 / 275 |
| MELODIE Kombination | 7,8 / 15,7 / 38,4 | 8,1 / 18,0 / 44,0 | 0,17 / 1 |
| Bassline + ZUSAMMENSPIEL + 2 LFOs | 6,7 / 16,6 / 36,9 | 7,4 / 20,8 / 514,5 | 0,4 / 5 |

- **CPU:** Höchste mittlere Last 0,48 % eines Kerns pro Instanz (STIMMEN, Mac). Der schlechteste einzelne Block liegt bei 514 µs = 4,8 % der Blockdauer. Das ist unkritisch. Die Messung läuft ohne Host; Host-Werte (Cubase/Ableton, Fenster offen/zu) und RAM stehen noch aus.
- **Speicheranforderungen im Audio-Thread:**
  - Viele bei AKKORDE+ARP, STIMMEN, KOSMOS (bestehender Code, unverändert gelassen).
  - Im Melodie-Szenario genau 1 pro Anschlag. Ursache ist die **bestehende** Akkord-Erkennung beim Anschlag (`updateDetectedChord` legt einen Vektor an), nicht der Melodie-Code.
  - **Konsequenz für Phase A:** Die Abnahme „0 Speicheranforderungen im neuen Code“ wird mit eigenen Messpunkten nur um den neuen Code geprüft (Kern-Benchmark), nicht über den ganzen Block.

## Übergang zu Phase A (geprüft)

- **Ausgangszustand:**
  - Zweig `dev/engine`, Commit `a2604c9`.
  - CI-Lauf 48372422315 grün (Windows, Mac, Tests, Windows-Prüfung).
  - Arbeitsverzeichnis sauber.
- **Bezugsgrößen für die Abnahme in Phase A:**
  - REGDUMP-Referenz (Mac) unverändert,
  - Melody-Engine-Phase-1-Verhalten (MIDI-Tests),
  - Messbank-Werte dieser Tabelle,
  - Plattform-Check.
- **Hinweis:** Der Job „Windows-Pruefung“ zeigt die 65 bekannten Abweichungen weiter als Information. Neue Abweichungen in neuen Engines würden über eigene Golden-Werte auf beiden Plattformen auffallen.

---

# Phase A – Ergebnis (Dezember 2026, Zweig `dev/engine`)

## Umgesetzt

| Paket | Dateien | Inhalt |
|---|---|---|
| A1 | `src/core/Phrase.h` | Gemeinsames Notenformat (960 Ticks/Viertel, 24-Byte-Note mit Stimme, Herkunft, Chance, Stufe, Motiv, Gruppe), Stimmen/Rollen, Motive mit Transformationen, Herkunft (Engine, Seed, Variante A–D). Speicherformat v1 nur aus Ganzzahlen, tolerant für neuere Versionen. `PhraseBuffer` (feste Größe) und `PhraseExchange` (lock-freier Dreifachpuffer) für den Audio-Thread. |
| A3 | `src/core/HarmonyContext.h`, `src/core/Exchange.h` | Harmonische Zeitachse fester Größe (bis 16 Akkorde): Beat- und Tick-Abfrage, Akkord-/Skalenton, Funktion, metrische Betonung, Kick-Raster. Neubau im Audio-Thread nur bei geänderter Signatur, ohne Speicheranforderung; lock-freie Kopie für die GUI. `melodyContextAt` nutzt ihn. |
| A2 | `src/core/PhraseConvert.h` | Pattern ⇄ Phrase (mit `PatternExtras` verlustfrei), Einweg: NoteEvent, ArpEvent, Reise, Helix, Stimme (Sekunden über Tempo), Beat-Listen (Melodie-Aufnahme). |
| A4 | `src/core/EngineApi.h` | `Request`/`Result`/`IEngine`, `Decision` mit Teilwerten und Begründungs-Codes, allgemeiner Bewerter mit Gewichten (Promille), `MelodyInterpretEngine` (Phase 1 offline über eine Phrase). |
| A5 | `src/core/EngineSettings.h`, Processor | Host-Parameter `meProfile` (Bewahren/Interpretieren/Verwandeln), `meStrength`, `meCourage` (hinten angehängt; Seed = `meSeed`). Details (Gewichte) versioniert im Projektzustand `engSettings` – nur gespeichert, wenn geändert. Lock-freie Übergabe an den Audio-Thread. **Noch ohne Wirkung auf die Ausgabe.** |

**Bewusste Abweichungen vom Plan (begründet):**
- **A3:** Der HarmonyContext wird im Audio-Thread gebaut (ohne Speicheranforderung, nur bei Änderung), nicht im GUI-Thread. So ist er sofort konsistent, auch wenn die Akkordfolge aus dem Audio-Thread wechselt (Auto-Wechsel).
- **A4:** `melody::rate()` bleibt unverändert und maßgeblich. Eine Zerlegung in einzelne Kriterien könnte auf ARM (Mac) durch FMA-Zusammenfassung der Gleitkomma-Ausdrücke minimal andere Werte liefern; Phase 1 wäre dann nicht mehr sicher bit-identisch. `explainMelody()` zerlegt den Wert nur zur Erklärung. Der allgemeine Bewerter ist für die neuen Engines ab Phase B gedacht.
- **A5:** Modus = Profil, Eingriff skaliert innerhalb des Profils.

## Zusatzpaket: Master Oktave und Master Volume

**Ursachen:**
- **Master Oktave:** `octShift` wurde nicht zentral angewendet, sondern von einzelnen Modulen selbst eingerechnet (Generator/Pattern, Generatoren, Helix, Reise, Stimmen-Spuren, Arp-Render). Dialog, Kosmos, Akkorde, Melodie und der Live-Arp aus gehaltenen Tasten rechneten ihn nicht ein.
- **Master Volume:** Der Regler „Lautst.“ ist `previewVol` und steuert nur den eingebauten Vorhör-Klang (Audio). Ein externes Instrument wie Serum erreicht er nie.

**Lösung (deine Entscheidung vom 9.12.):**
- **Master Oktave (−4 bis +4; anfangs −12 bis +12, am 9.12. auf Wunsch verkleinert):**
  - Die Module rechnen `octShift` nicht mehr ein. Verschoben wird genau einmal: am Ausgang (`writeOutput`) und in allen MIDI-Exporten.
  - Die Buchhaltung bleibt bei der Quell-Tonhöhe. Jede Quell-Note merkt sich die beim Note-On gesendete Tonhöhe, daher passt jedes Note-Off, auch wenn der Regler während gehaltener Noten bewegt wird.
  - Halten zwei Quellen nach einem Oktav-Wechsel dieselbe gesendete Tonhöhe, wird sauber neu angeschlagen; das Note-Off kommt erst, wenn keine Quelle sie mehr hält.
  - Töne außerhalb 0–127 werden nicht gesendet und haben auch kein Note-Off. Es gibt keine stille Oktavkorrektur.
  - Die Pattern-Anzeige zeigt die Grundoktave; die Verschiebung steht am Oktav-Regler.
- **Master MIDI-Vol (`masterVol`, neu):** CC7 auf allen Kanälen, auf denen FractalKeys spielt. Gesendet wird vor der ersten Note eines Kanals und danach nur bei Änderung; nach Neustart der Wiedergabe erneut. Standard „Aus“ sendet nichts.
- **Master Velocity (`masterVel`, neu):** Skaliert die Anschlagstärke neuer Noten, live und im Export. Standard 100 % lässt die Nachrichten unverändert.
- Vorhör-Lautstärke (`previewVol`) bleibt wie bisher.
- **Serum:**
  - Ob Serum auf CC7 ohne Zuweisung reagiert, ist im Host noch nicht geprüft. Falls nicht, im Serum-Master-Regler einmal MIDI-Learn auf CC7 setzen.
  - Velocity wirkt nur, wenn sie im Patch auf die Lautstärke geht.
- **Kompatibilität:**
  - Projekte mit Oktave 0 klingen identisch.
  - Projekte mit Oktave ≠ 0 verschieben jetzt **alle** Module. Das ist die gewünschte Korrektur, ändert aber den Klang von Dialog/Kosmos/Akkorden/Melodie in solchen Projekten.
  - Host-Automationen des Oktav-Reglers beziehen sich auf den neuen Bereich (normierter Wert).

## Ergebnisse

**Tests:**
- Kern-Tests lokal: 59/59 bestanden. Neu sind phrase, harmonycontext, phraseconvert und engineapi, dazu TSan/ASan für A1.
- CI-Lauf 48391269620:
  - MIDI-Tests gesamt bestanden (215 OK), inklusive aller bisherigen Phase-1-Melodie-Tests.
  - REGDUMP auf dem Mac identisch mit der Referenz.
  - Plattform-Check auf Windows und Mac identisch.
  - Windows- und Mac-Build (VST3, AU) grün.

| Prüfung | Ergebnis |
|---|---|
| HarmonyContext = bisherige Akkordbestimmung | 120 000 Song-Positionen, 400 zufällige Folgen, alle Längen-Modi: 0 Abweichungen (exakt, ohne Toleranz) |
| Pattern-Rundreise | alle 274 Bass-Presets × 3 Tonarten: exakt (822/822), musikalischer Inhalt auch ohne Extras |
| Erklärung = Bewertung | 200 000 Kandidaten: Gesamtwert exakt `rate()`, Teilwerte passen |
| Offline = Live (Melodie) | Kern: 180 Läufe identisch; Processor: 12 Noten live = offline |
| Master Oktave | 9 Szenarien (Generator Noten/ARP/Bassline, Kosmos, Akkorde+ARP, Dialog, Stimmen, Melodie, 2 Kanäle) × alle Werte −4…+4 (anfangs −12…+12): exakt verschoben; Grenzen 0/127; Regler während der Wiedergabe bewegt: keine hängenden Noten; Export +24/nichts außerhalb |
| Master MIDI-Vol | CC7 je benutztem Kanal vor der ersten Note, nur bei Änderung; Noten, Note-Offs, andere Controller unverändert |
| Master Velocity | 50 %: alle Szenarien exakt halbe Anschlagstärke, gleiche Noten |
| Projektzustand | unverändertes Projekt speichert kein `engSettings`; Speichern/Laden; alte Projekte ohne neue Parameter → Standardwerte |
| Speicheranforderungen neuer Code | HarmonyContext Bau/Abfrage, PhraseBuffer, PhraseExchange: 0 (Zähler-Test); Bench pro Block unverändert gegenüber Phase 0 |

**Windows gegen Mac:**
- REGDUMP Windows zeigt dieselben 65 bekannten Abweichungen wie in Phase 0 (KOSMOS, Helix, Generator gewürfelt, arp.steps, Zentrale) und keine neuen.
- Gefunden und behoben: Das Prüfwerkzeug brach unter Windows nach 25 Zeilen ab. Ursache war der Stack: Das Prozessor-Objekt ist um etwa 8 KB auf 126 KB gewachsen, und das Werkzeug legt mehrere davon lokal an. Der MSVC-Standard von 1 MB reichte nicht mehr. Das Werkzeug bekommt jetzt 16 MB. Das Plugin selbst ist nicht betroffen, weil der Host es auf dem Heap anlegt.

**Messbank (Mittel / 99 % / Max µs, Mac-CI):**
- Leerlauf 6,1/20,9/63,8
- Bassline 6,7/26,0/123
- KOSMOS 12,0/27,9/48,1
- AKKORDE+ARP 43,4/87,3/167
- DIALOG 6,6/26,3/98,4
- STIMMEN 43,7/89,3/280
- MELODIE 7,5/27,2/33,9
- Bassline+ZUSAMMENSPIEL 6,2/17,2/36,8
- Höchste Last 0,41 % CPU (Phase 0: 0,48 %), schlechtester Block 280 µs (Phase 0: 514 µs). Innerhalb der Phase-0-Grenzen.
- Speicheranforderungen pro Block unverändert (Melodie 0,17 = bestehende Akkord-Erkennung).

**CI-Änderung:**
- Für `dev/engine` wird kein Test-Download (Release) mehr angelegt. Grund: Laut Vorgabe gibt es kein Release ohne Freigabe.

## Offen
- Hörtest und Host-Test (Cubase/Ableton): Master-Oktave in allen Modulen, CC7 mit Serum (MIDI-Learn nötig?), Kopfzeile.
- Host-Messungen (CPU/RAM mit offenem Fenster) stehen weiter aus.
- Phrase/HarmonyContext werden in Phase A nur von der Melodie genutzt; `PhraseExchange` im Audio-Pfad erst ab Phase B/D.
- Merge-Falle `main` (Revert `458d191`) besteht weiter.
