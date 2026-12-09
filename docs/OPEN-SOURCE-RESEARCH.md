# Open-Source-Recherche für FractalKeys

Stand 9.12.2026. Nur Analyse. **Es wurde kein fremder Code übernommen und keine bestehende Funktion verändert.**

## Grundregel: Ideen ja, Code nein

- Alle untersuchten Projekte, die eine Lizenz haben, stehen unter **GPL-3.0 oder AGPL-3.0**. Wer davon Code übernimmt (auch übersetzt oder Zeile für Zeile nachgebaut), muss FractalKeys selbst unter GPL/AGPL stellen. Das wäre das Ende als eigenständiges, verkäufliches Produkt.
- **MusicComposer hat gar keine Lizenz.** Damit liegen alle Rechte beim Autor; auch dort ist nur das Lesen erlaubt.
- Allgemeine Algorithmen und musikalische Konzepte sind nicht urheberrechtlich geschützt (Markov-Ketten, Viterbi, Motiv-Umkehrung, Kandidaten bewerten). Wir dürfen sie **selbst neu umsetzen**: Konzept in eigenen Worten beschreiben, eigener Entwurf, eigener Code, eigene Tests. Fremde Dateien werden nie ins FractalKeys-Repo kopiert.
- Bibliotheken aus diesen Projekten werden nicht eingebunden.
- Für einen Verkauf bleibt zusätzlich die **JUCE-Lizenz** zu klären (AGPLv3 oder kommerziell, siehe `docs/ENTWICKLUNG.md`).

## Übersicht

| Projekt | Untersuchter Stand | Lizenz | Kommerziell nutzbar? | Sprache, Umfang | Art |
|---|---|---|---|---|---|
| [midi-sketch](https://github.com/libraz/midi-sketch) | `b6e4711` (9.9.2026) | AGPL-3.0, zusätzlich kommerzielle Lizenz beim Autor | Code nur mit gekaufter Lizenz; Ideen frei | C++17, ca. 90 000 Zeilen `src/` | Song-Generator (Offline) |
| [Cadenza](https://github.com/Piskocis/Cadenza) | **nicht untersucht** | GPL-3.0, kommerzielle Lizenz beim Autor | Code nur mit gekaufter Lizenz | C++/JUCE | Arranger-Workstation mit Piano-Roll |
| [Tonefold](https://github.com/vkfolio/tonefold) | `74ead91` (8.10.2026) | GPL-3.0-or-later | nein (Code); Ideen frei | Rust, ca. 15 000 Zeilen | Song-Komponist (App + CLAP/VST3) |
| [MusicComposer](https://github.com/salima-baccour/MusicComposer) | `59057d8` (13.3.2026) | **keine** | nein (Code); Ideen frei | Python, 867 Zeilen | Lernprojekt Markov + Genetik |
| [Orfeo](https://github.com/Squarebow/Orfeo) | `9c85a03` (2.12.2026) | GPL-3.0 | nein (Code); Ideen frei | TypeScript/Electron + Rust, ca. 60 000 Zeilen | Klavier-Lern-App mit Piano-Roll |

**Cadenza:** Das Repository ist öffentlich, aber für diese Arbeitsumgebung gesperrt. Klonen wird abgelehnt, und die Webseite verbietet das automatische Lesen. Wenn du Cadenza als ZIP in den Chat lädst, untersuche ich den Quellcode genauso. Bis dahin steht hier nichts zu Cadenza, was nicht im Code geprüft wäre.

## 1. midi-sketch – Phrasen, Bewertung, Motive, Seeds

**Aufbau**
- Ein `Coordinator` erzeugt Spuren (Vocal/Melodie, Akkorde, Bass, Motiv, Drums …) in fester Reihenfolge.
- Alle Spuren registrieren ihre Noten in einem gemeinsamen **`HarmonyContext`** (`src/core/harmony_context.h`, Schnittstelle `i_harmony_context.h`). Er kennt die Akkord-Zeitachse (auch Zwischendominanten, Erweiterungen, Ersatzakkorde) und meldet **Kollisionen** zwischen Spuren.
- `CollisionResolver` schiebt harte Reibungen (kleine Sekunde, große Septime, Tritonus) auf den nächsten sicheren Akkordton.
- Danach läuft eine **Nachbearbeitungs-Pipeline** (Humanisierung, Polish, Abschnitts-Effekte).

**Melodie: Kandidaten erzeugen, bewerten, gezielt auswählen** (`src/track/vocal/melody_designer.cpp`, ab Zeile 680)
1. Mehrere Kandidaten-Melodien werden erzeugt.
2. `MelodyEvaluator` (`src/core/melody_evaluator.h`) bewertet jeden Kandidaten (0–1) nach:
   - **Singbarkeit:** Intervall-Verteilung mit Zielwerten: Schritt 40–50 %, gleiche Note 20–30 %, kleiner Sprung 15–25 %, großer Sprung 5–10 %,
   - Akkordton-Anteil **auf betonten Zählzeiten**,
   - bekannte Kontur,
   - einzelne Überraschungs-Sprünge,
   - **AAAB-Wiederholung**,
   - Zusammenhang Rhythmus ↔ Intervall,
   - Ohrwurm-Faktor.
3. Dazu kommen Strafpunkte (Monotonie, Lücken) und ein Bonus für Nähe zum Leitmotiv.
4. Die bessere Hälfte bleibt, und **daraus wird mit Zufall gewählt**. Das gibt Vielfalt ohne schlechte Ergebnisse.

**Motive** (`src/core/melody_types.h`, `motif_transform.h`)
- `GlobalMotif` = Intervall-Signatur (bis 8 Intervalle) + Rhythmus-Signatur + Konturtyp.
- Umformungen: Umkehrung, Augmentation, Diminution, Fragment (erste Hälfte), Sequenz (um Stufen verschoben), Krebs.
- Abschnitte bekommen Varianten desselben Motivs, damit der Song zusammenhängt.

**Regeln als eigene Bausteine**
- `PitchMonotonyTracker`: höchstens n gleiche Töne hintereinander, Sprungbremse. Ersatzkette: anderer Akkordton → nächster Akkordton → Oktave.
- `StyleMelodyParams`: maximaler Sprung, Wahrscheinlichkeit der Auflösung am Phrasenende, Spannungston-Anteil, Dichte.

**Reproduzierbarkeit über Plattformen** (`src/core/rng_util.h`)
- Die Standard-Verteilungen von C++ (`std::uniform_int_distribution` usw.) sind je Compiler-Bibliothek **unterschiedlich implementiert**. Derselbe Seed ergibt unter Linux, macOS und Windows andere Zahlen.
- midi-sketch rechnet deshalb die Rohzahlen des Generators selbst in Werte um.
- **Fund für FractalKeys:** Wir nutzen diese Standard-Verteilungen an **74 Stellen** (`src/core/*.h`, `PluginProcessor.cpp`). Ein Projekt mit gespeichertem Seed (z. B. Stern-Reise, Helix, Würfeln) könnte deshalb **unter Windows anders klingen als auf dem Mac**.
  - Nicht geprüft, denn REGDUMP läuft nur auf dem Mac.
  - Erst messen (REGDUMP auch unter Windows), dann entscheiden. Bestehende Algorithmen werden nicht ohne Freigabe geändert.

**Was wir besser machen können**
- midi-sketch erzeugt ganze Songs offline. FractalKeys interpretiert **live pro Anschlag** und garantiert Live = Export. Das Bewertungsprinzip lässt sich übertragen, die Song-Architektur nicht.
- Die Zielwerte für die Intervall-Verteilung eignen sich auch als **automatische Qualitäts-Messung** in unseren Tests (`tools/Metrics.h`).

## 2. Tonefold – gemeinsamer Kontext, Datenmodell, Motiv-Entwicklung, Harmonisierung

**Datenmodell** (`crates/tonefold-core/src/model.rs`)
- Session → Sections (mit Rolle) → Tracks → `Clip`.
- `Note` = Tonhöhe, Start und Länge in Ticks, Velocity 0..1, optional Slide (Gleiten) und `nudge_ms` (bewusst neben dem Raster).
- **`ClipSource`** merkt sich die Herkunft: *Generated {Seed, Parameter}*, *Agent*, *Edited* (von Hand), *Imported*. So weiß das System immer, ob ein Clip neu erzeugt werden darf oder Handarbeit ist.
- `Clip::compile` übersetzt Noten-Extras (Slide) in **eine** Darstellung (Pitch-Bend-Spur). Wiedergabe und Export lesen nur diese.

**Gemeinsamer Kontext und eine Schnittstelle für alle Generatoren** (`generate/mod.rs`)
- Jeder Generator hat dieselbe Form: `generate_x(session, section, params, ctx) → Vec<Note>`.
- Akkord am Zeitpunkt (`chord_at`), Energie des Abschnitts und Stil kommen aus demselben Kontext.
- Das ist genau die „Engine-Schnittstelle“ aus unserer `docs/VISION.md`.

**Zufall**
- Ein eigener Zufallsstrom je (Seed, Zweck, Abschnitt, Wiederholung): Ein wiederholter Refrain wird neu gespielt, bleibt aber reproduzierbar.
- `bar_roll`: Würfe als **Hash pro Takt** statt fortlaufender Zufallsfolge. Ein später hinzugefügter Wurf verschiebt nicht alle folgenden und schreibt den Rest nicht still um. (FractalKeys macht das schon ähnlich in `Density.h`.)
- FNV-1a-Hash statt des pro Prozess zufälligen Standard-Hashers.

**Melodie** (`generate/melody.rs`)
- Ein 1–2-taktiges Motiv (vorgegeben oder erfunden) wird über den Abschnitt entwickelt: Transposition, Umkehrung, Fragmentierung, rhythmische Variation.
- `adapt_to_chord` überträgt das Motiv auf den nächsten Akkord **über Stufen**: Akkordtöne bleiben Akkordtöne, Nicht-Akkordtöne werden Skalentöne.
- Ziel-Kontur über die Phrase, Sprungbremse, Lage etwa eine Dezime um die Motivmitte.
- Vordersatz/Nachsatz (Frage/Antwort).

**Harmonisieren: aus einer Melodie Akkorde finden** (`generate/harmonize.rs`)
- Je Takt oder Halbtakt werden die Melodietöne gewichtet (Dauer × metrische Betonung).
- Jeder Kandidat-Akkord bekommt Punkte: Akkordton +, Nicht-Akkordton −0,8, Bonus für Grundton und Terz.
- Eine **Viterbi-Suche** wählt die beste Folge aus Passung + Funktions-Übergängen (z. B. V→I 0,9; ii→V 0,7; V→IV −0,3) + Kadenzen.
- Varianten für einfach, diatonisch und reich (Septimen, geliehene Akkorde).

**Bearbeitung** (`ops.rs`)
- Speicher mit `checkpoint(label)`, `revert_to`, `undo`, `redo`: benannte Zwischenstände statt nur Rückgängig.

**Was wir besser machen können**
- Tonefold ist ein Song-Werkzeug mit KI-Chat. FractalKeys ist ein Live-Instrument ohne Netz.
- Die Harmonisierung passt direkt zu Voice D („Akkordvorschläge aus der eingesummten Melodie“). Als Bewertung können wir unser eigenes `src/core/ChordScore.h` nehmen.

## 3. MusicComposer – Markov und Evolution (Lernprojekt)

- **Markov** (`markov.py`): Übergangsmatrix 1. Ordnung über Skalentöne. Gewichte: Schritt 3,0; Terz 2,0; bis Quinte 1,0; Wiederholung 0,5; großer Sprung 0,2.
- **Evolution** (`genetic.py`):
  - Startpopulation aus Markov-Melodien,
  - die bessere Hälfte überlebt,
  - Ein-Punkt-Kreuzung,
  - Mutation je Note und Dauer mit fester Rate.
- **Bewertung** (`fitness.py`): 5 Teilwerte mit festen Gewichten (in der Skala, Konsonanz, Akkordtöne 0,20, Glätte, Tonumfang 0,10).
- **Schwächen:**
  - Zufall ohne Seed (nicht reproduzierbar),
  - kein Motiv- oder Rhythmusbewusstsein,
  - die Kreuzung schneidet Phrasen mitten durch.
- **Für uns:** nur das Prinzip. Besser ist eine **interaktive Evolution**:
  - die Engine erzeugt Varianten A/B/C/D,
  - **du** wählst (dein Ohr ist die Bewertung),
  - gute Noten oder Motive werden gesperrt (Lock),
  - der Rest mutiert motiv- und rhythmusbewusst, mit Seed.

## 4. Orfeo – MIDI-Editor und Piano-Roll

- **Bearbeitung als Befehle** (`src/utils/noteEditorCommands.ts`, `noteEditorHistory.ts`):
  - Jede Aktion ist ein Befehl mit Ausführen/Zurücknehmen: hinzufügen, entfernen, verschieben, Tonhöhe, Länge, Velocity, Velocity für einen Bereich.
  - Beim Wiederherstellen bleibt dieselbe Note erhalten (Identität), damit Auswahl und Markierungen stimmen.
- **Bedienung** (`src/components/PianoRoll/PianoRoll.tsx`):
  - Längen-Greifzonen **an beiden Enden** einer Note (6 Pixel),
  - Ziehen erst ab 4 Pixel (kein versehentliches Verschieben),
  - Einrasten erst nach echtem Ziehen, Raster wählbar,
  - Rahmen- und **Lasso-Auswahl** (Noten werden beim Überfahren gewählt),
  - zuschaltbare Velocity-Zeile,
  - Zoom als „sichtbare Zeit ÷ Zoomstufe“ mit Begrenzung.
- **Analyse:** Akkorderkennung mit kuratiertem Akkord-Vokabular, Tonarterkennung, Stimmführung, Velocity-Analyse (`src/utils/`).
- **Was wir besser machen können:** Orfeo ist eine Lern-App (fallende Noten). Unser Editor bekommt dazu die Cubase-artige Mausrad-Bearbeitung aus `src/core/NoteEdit.h`, die Akkordspur aus der Akkordfolge und die Ansicht „Original gegen bearbeitet“ für Voice-to-Melody.

## 5. Konkrete Empfehlungen für FractalKeys

| # | Empfehlung | Quelle (nur Idee) | Für | Roadmap |
|---|---|---|---|---|
| 1 | **Phrase-Format** mit Herkunft (erzeugt {Seed, Parameter} / von Hand / importiert / Stimme) und Lock je Note | Tonefold `ClipSource` | Melody Engine Stufe 2, Voice C, Editor | #10 |
| 2 | Eine **Engine-Schnittstelle**: Kontext (Skala, Akkord am Zeitpunkt, Energie) + Parameter + Seed → Phrase | Tonefold, unsere VISION | alle neuen Engines | #10 |
| 3 | **Kandidaten erzeugen → bewerten → aus der besseren Hälfte gewichtet wählen** | midi-sketch | Melody Engine Stufe 1/2 | #8, #11 |
| 4 | Bewertungs-Kennzahlen: Intervall-Verteilung, Akkordtöne auf betonten Zeiten, Kontur, AAAB-Wiederholung, Überraschung; auch als Test-Kennzahlen | midi-sketch | Engine + `tools/Metrics.h` | #8 |
| 5 | **Motiv-Signatur** (Intervalle + Rhythmus + Kontur) und Umformungen (Umkehrung, Krebs, Augmentation, Diminution, Fragment, Sequenz); Übertragung auf neue Akkorde über Stufen | midi-sketch, Tonefold | Stufe 2 | #11 |
| 6 | Monotonie- und Sprungbremse als eigene Regel mit Ersatzkette | midi-sketch | Engine `rate()` | #8 |
| 7 | **Plattformfeste Zufallszahlen** für alle neuen Funktionen (eigene Umrechnung, Hash pro Takt/Zweck); bestehende 74 Stellen erst messen | midi-sketch, Tonefold | Stabilität | Stabilisierung |
| 8 | **Harmonisieren per Viterbi** mit unserem `ChordScore` als Bewertung | Tonefold | Voice D, Akkord-Ausbau | später |
| 9 | Editor: Befehle mit Zurücknehmen, Greifzonen an beiden Enden, 4-Pixel-Schwelle, Einrasten nach dem Ziehen, Lasso, Velocity-Zeile, Zoom mit Begrenzung + unser Mausrad | Orfeo | MIDI-Editor mit Zoom | Grundlage #2 |
| 10 | **Interaktive Evolution** A/B/C/D mit Lock statt blinder Genetik | MusicComposer (Prinzip) | Varianten | #12 |
| 11 | Benannte Zwischenstände (Checkpoints) für Ideen | Tonefold `ops.rs` | Versionsbaum (VISION) | später |

## 6. Wo FractalKeys sich absetzen kann

- **Live-Interpretation pro Anschlag** mit Live = Export. Keines der Projekte macht das; alle erzeugen offline.
- **Hitech/Psytrance-Wissen** (Kick-Platz, Rolls, Glide-Schutz, 274 Bassline-Presets), das kein generisches System hat.
- **Stimme → MIDI → Weiterentwicklung** in einem Werkzeug.
- **Fraktale/geometrische Strukturen** (KOSMOS) als zusätzliche Ideenquelle.
- **Reproduzierbar über Windows und Mac**, sobald Punkt 7 erledigt ist.

## 7. Arbeitsweise mit fremden Projekten

1. **Klonen:** Öffentliche GitHub-Projekte klone ich selbst, nur zum Lesen und mit festgehaltenem Commit-Stand (Tabelle oben). Fremder Code wird nie ausgeführt oder gebaut. Wenn ein Projekt gesperrt ist (wie Cadenza), lädst du es als ZIP in den Chat.
2. **Ablage:** in der Arbeitsumgebung unter `/home/claude/research/<projekt>`, **außerhalb** des FractalKeys-Repos. Nichts davon wird committet. Die Arbeitsumgebung ist nicht dauerhaft (etwa 30 Tage). Dauerhaft ist dieses Dokument; mit dem festgehaltenen Commit lässt sich jedes Projekt genauso wieder holen.
3. **Festhalten:** dieses Dokument im Repo und als Kopie im Claude-Projekt „Plugins“ (für alle Chats sichtbar).
4. **Berücksichtigen:**
   - Jede neue Phase der Melody Engine, von Voice-to-Melody und des Editors beginnt mit einem Blick in Abschnitt 5.
   - Im Phasenplan steht ausdrücklich, welche Empfehlung umgesetzt wird.
   - Neue Erkenntnisse werden hier nachgetragen, mit Datum und Commit-Stand.
5. **Sauber bleiben:** Konzepte in eigenen Worten beschreiben, eigene Umsetzung, eigene Tests. Nie fremde Dateien, Funktionen oder Datentabellen übernehmen (auch keine Gewichts-Tabellen 1:1); Zahlen werden nach eigenem Gehör und eigenen Tests festgelegt.
