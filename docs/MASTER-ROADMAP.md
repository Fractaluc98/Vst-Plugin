# FractalKeys – Master-Roadmap (Stand 10.12.2026)

Baut auf `ENTWICKLUNGSPLAN-INTELLIGENZ.md` (Phasen 0–E), `PHASE-B-PLAN.md` und `AKKORDE-AUSBAU.md` auf. Diese Dokumente gelten weiter; hier stehen nur die Zusammenführung, die neuen Konzepte (Intelligent Chord Engine, Melody Engine 2.0, Inspiration Engine), die Bewertung und die Reihenfolge. Visionsarbeit von Lucas/ChatGPT ist Eingang, technische Umsetzbarkeit und Reihenfolge kommen von hier.

## 1. Stand (am Code geprüft)

| Bereich | Stand | Grundlage für |
|---|---|---|
| Phase 0 – Messung, plattformfester Zufall (`Rng.h`), REGDUMP, Bench | fertig | alles |
| Phase A – `Phrase`, `PhraseConvert`, `HarmonyContext`, `EngineApi`, `Exchange` | fertig | Musical Intelligence Core |
| Master Oktave ±4, MIDI-Vol (CC7), Velocity | fertig | – |
| Phase B – Melodie-Intelligenz (Bewahren/Interpretieren/Verwandeln, Stärke, Mut, Begründungen) | fertig (B0–B3, B5), B4 offen | Melody 2.0 |
| Stabilität: Audio-Thread ohne Speicheranforderungen in ARP/Akkordfolge/STIMMEN | fertig 10.12. | CPU-Budget für neue Engines |
| Stern-Reise: Tempo halten, Kapitel verlängern | fertig 10.12. | – |
| `ChordScore.h` (Bewertung von Akkordübergängen) | eingebunden 10.12. (Alternativen, Einfügen, Folge erklären) | Intelligent Chord Engine |
| Motiv-Kern C1 (`Motif.h`) + Umformungen C2 (`MotifTransform.h`) | fertig 10.12., C1 live als Anzeige, C2 im DIALOG („Motiv-Antwort“) | Melody 2.0 |

CPU heute (lokal, Mittel pro 10,67-ms-Block): alle Szenarien 2–5 µs (< 0,05 %). Spielraum für neue Engines ist sehr groß; die Grenze ist Echtzeit-Sicherheit (keine Allokation, keine Locks), nicht Rechenzeit.

## 2. Musical Intelligence Core (Architektur)

Kein neuer Monolith. Der Kern besteht aus den vorhandenen Bausteinen plus drei neuen, alle header-only in `src/core/`, testbar ohne JUCE:

```
            ┌──────────── HarmonyContext (Akkord je Zeitpunkt, Skala, Funktion, Metrik) ────────────┐
Eingabe ──► │  Phrase (Noten + Rolle + Herkunft)   MotifMemory (neu)   ChordGraph (neu, aus ChordScore) │ ──► Engines
            └──────────── Rng (Seed, Zweck, Zeit)   EngineSettings (Profil/Stärke/Mut)  ────────────┘
Engines: MelodyIntel (B) · MelodyEngine 2.0 (Phrasen) · Intelligent Chord Engine · Inspiration · bestehende Generatoren
```

Regeln, die für jede Engine gelten (aus Phase A/B übernommen, bewährt):
1. Reiner Kern, Ganzzahl-Bewertung, gleiches Ergebnis auf Windows/Mac (REGDUMP + `--platform`).
2. Zufall nur über `rng::weighted/range` mit eigenem Zweck-Kanal – die 74 alten RNG-Stellen bleiben.
3. Live = Offline = Export (gleiche Entscheidungsfunktion, Test pro Engine).
4. Audio-Thread: nur feste Puffer; Neuaufbau im GUI-Thread, Übergabe per `Exchange<T>`.
5. Jede Entscheidung trägt eine Begründung (`Reason`) → LIVE-Anzeige.
6. Neues ist abschaltbar, Standard aus oder klanglich identisch; Parameter nur hinten angehängt.

## 3. Intelligent Chord Engine

Ziel: Akkordfolgen, die nach Stil klingen, sich führen lassen und erklärbar sind – ohne den bestehenden Akkord-Bereich zu ersetzen.

**3.1 ChordGraph (Kern, neu):** Alle Kandidaten-Akkorde einer Tonart (leitereigen + geliehen + Sekundärdominanten) als Knoten; Kanten-Gewicht = `ChordScore` (gemeinsame Töne, Stimmführung, Quintenkreis, Tonnetz, Funktion, Spannung, Skalentreue). Stil = Gewichtsprofil (wie Phase-B-Profile). Folge erzeugen = gewichteter Pfad mit Ziel (Kadenz am Phrasenende), reproduzierbar per Seed.

**3.2 Progression Mode:** Länge, Stimmung (hell/dunkel), Komplexität, Überraschung, Kadenzziel. Einzelnen Akkord neu würfeln mit Erhalt der Nachbarn (Lock pro Akkord existiert bereits). Alternativen-Raster pro Akkord (aus `AKKORDE-AUSBAU.md`, Schritt 2) zeigt die besten 6 Ersatzakkorde mit Begründung „2 gemeinsame Töne · Stimmführung 3 HT“.

**3.3 One Finger Chord:** Eine Taste → Akkord aus Tonart + Stufe; Modi: diatonisch (Stufe), „Funktion“ (Taste wählt T/S/D-Gruppe, Engine wählt Akkord mit bester Stimmführung zum vorigen), „Folge“ (jede Taste rückt in der aktuellen Folge vor). Basis vorhanden: Skalen-Pads und Tasten-Mapping; neu ist nur die Stimmführungs-Wahl über ChordGraph.

Stand 10.12.: One Finger mit Stimmführung ist umgesetzt (Modus „Akkorde“, Schalter „Stimmführung“, `VoiceLead.h`).

**3.4 Voicing-Engine (gemeinsam für Akkorde, Kosmos-Akkord-Ebene, One Finger):** heute gibt es 9 Voicing-Arten (`ChordFx`/`ChordPlus`). Neu als Zusatz-Modus „Intelligent“:
- VOICING (Lage/Typ), COMPLEXITY (Zahl der Spannungstöne 0–3), TENSION (9/11/13 vs. sus/add), SPREAD (Ambitus), COLOR (dunkel ↔ hell, Lage der Terz), VOICE LEADING (Gewicht minimale Bewegung).
- Vorhanden: „Voice Leading streng (kleinste Bewegung)“ für die Akkordfolge (`chordplus::leadTight`) – die Grundlage existiert; neu wären die Farb-/Spannungs-/Breite-Regler und die Planung über die ganze Folge.
- Algorithmus: Kandidaten-Voicings je Akkord (≤ 64), Kosten = Bewegung + Lage-Strafe + Ambitus + Top-Note-Glätte; Auswahl per Viterbi über die Folge (Offline, GUI-Thread), Ergebnis als feste Tabelle in den Audio-Thread.
- Easy-Ansicht: 3 Regler (Farbe, Breite, Glätte). Expert: alle 6.

Abnahme: bestehende Voicing-Modi bitgleich (REGDUMP), Intelligent-Modus: mittlere Stimmbewegung ≤ 3 HT bei 4-stimmigen Sätzen, keine Lage unter E2 für Terzen (Mulm), Live = Export.

## 4. Melody Engine 2.0

Phase B entscheidet Ton für Ton. 2.0 denkt in **Phrasen** – das ist Phase C/D des Entwicklungsplans, hier konkretisiert:

| Baustein | Inhalt | Plan-Paket |
|---|---|---|
| Musical DNA / Motiv-Signatur | Intervalle (Stufen + HT), Rhythmus-Verhältnisse, Kontur, Länge | C1 |
| Phrase Memory | feste Größe (16), live aus dem Spiel gefüllt, offline aus Phrasen; Ähnlichkeit transpositions-/umkehrungsfest | C1 |
| Fractal Variation | Umformungen auf mehreren Ebenen: Ton (Nachbarton), Motiv (Sequenz, Umkehrung, Augmentation), Phrase (Frage/Antwort) – mit Stärke je Ebene | C2 |
| Call & Response | Antwort behält Rhythmus der Frage, endet auf stabilem Akkordton; Frage endet offen | C3 |
| Varianten A–D | `VariantSet<Phrase>`, Lock/Freeze, Weiterentwickeln, Umschalten am Takt | D1–D3 |
| Neue Melodie-Seite | Phrasen-Ansicht (Noten, Sperren durch Übermalen, A–D, Original ↔ Ergebnis), „Warum“-Leiste | D4 |

Reihenfolge: C1 (Kern, keine Wirkung auf Ausgabe) → C2 → C3 → D1–D3 → D4 (UI). Jeder Schritt mit Test-Korpus wie in Phase B (Kennzahlen: Motivtreue über Schwelle, Neuheit über Schwelle, Skalentreue, Auflösung).

## 5. Inspiration Engine

Ein Knopf „Inspiriere mich“, der aus dem aktuellen Kontext (Tonart, Folge, letzte Phrase, Stil) **drei** Vorschläge erzeugt, die man vorhört und übernimmt. Technisch kein eigenes Modell, sondern eine Steuerung über die Engines: Akkordfolge (ChordGraph), Melodie-Phrase (2.0), Rhythmus/Bass (bestehende Generatoren mit Seed). Vorschläge = Seeds + Einstellungen, daher speicherbar und reproduzierbar. Voraussetzung: Chord Engine 3.1 und Melody 2.0 C2.

## 6. Probability und Smart Mutation

Einheitlich über `Rng` (Seed, Zweck, Zeit, Zähler) – schon Phase-B-Standard. Neu:
- Wahrscheinlichkeit pro Ebene (Note, Motiv, Phrase, Akkord) statt eines globalen Reglers.
- Smart Mutation = Mutation nur dort, wo die Bewertung nicht schlechter wird (Phase-B-Prinzip „nur ändern, wenn besser“ auf Akkorde und Generatoren übertragen).
- Lock schützt immer (Test: 1000 Mutationen, keine gesperrte Note verändert).

## 7. Ideen – bewertet

Nutzen (N) und Aufwand (A) je 1–5, Risiko für Bestehendes (R) niedrig/mittel/hoch.

| # | Idee | N | A | R | Einordnung | Stand |
|---|---|---|---|---|---|---|
| 1 | Alternativen-Raster pro Akkord mit Begründung | 5 | 2 | niedrig | Etappe 1 | ✅ 10.12. |
| 2 | One Finger Chord mit Stimmführungs-Wahl | 5 | 2 | niedrig | Etappe 1 | ✅ 10.12. (Stimmführung) |
| 3 | Intelligent Voicing (Viterbi, 6 Regler, Easy/Expert) | 5 | 3 | niedrig | Etappe 2 |  |
| 4 | Motiv-Signatur + Phrase Memory (C1) | 4 | 2 | niedrig | Etappe 1 (Kern) | ✅ 10.12. (Kern + live Anzeige) |
| 5 | Call & Response für Melodie | 5 | 3 | niedrig | Etappe 2 | ✅ 10.12. (DIALOG „Motiv-Antwort“) |
| 6 | Varianten A–D mit Lock | 5 | 4 | mittel | Etappe 3 |  |
| 7 | Neue Melodie-Seite (Phrasen-Ansicht) | 5 | 4 | mittel | Etappe 3 |  |
| 8 | Inspiration Engine (3 Vorschläge) | 4 | 3 | niedrig | Etappe 4 |  |
| 9 | Strum/Humanize für Akkorde | 4 | 1 | niedrig | Etappe 1 | ✅ 10.12. |
| 10 | Fortsetzung vorschlagen / Einfügen an beliebiger Stelle | 4 | 2 | niedrig | Etappe 2 | ✅ 10.12. |
| 11 | Harmonisieren (Melodie → Akkorde, Viterbi) | 4 | 3 | niedrig | Etappe 3 |  |
| 12 | Top-Note-Linie der Akkorde als Leitlinie der Melodie (E1) | 4 | 2 | niedrig | Etappe 2 |  |
| 13 | Kollisionsvermeidung Bass ↔ Melodie (E3) | 3 | 3 | mittel | Etappe 4 |  |
| 14 | Bass liest HarmonyContext (Durchgangston) | 3 | 2 | niedrig | Etappe 4 |  |
| 15 | Halbe/doppelte Geschwindigkeit als Taste | 3 | 1 | niedrig | Etappe 1 | ✅ 10.12. |
| 16 | Einzelnen Akkord ziehen/exportieren | 3 | 1 | niedrig | Etappe 1 | ✅ 10.12. |
| 17 | Bibliothek nach Stimmung/Komplexität filtern | 3 | 2 | niedrig | Etappe 2 |  |
| 18 | Wahrscheinlichkeit pro Ebene | 3 | 2 | niedrig | Etappe 3 |  |
| 19 | Smart Mutation für Akkorde | 4 | 2 | niedrig | Etappe 2 |  |
| 20 | Phase B4: MIDI-Import/Aufnahme/Stimme offline interpretieren | 4 | 2 | niedrig | Etappe 1 | ◐ 10.12. MIDI-Datei fertig; Aufnahme/Stimme offen |
| 21 | Hörtest-Paket (feste MIDI-Dateien vorher/nachher) | 4 | 1 | – | Etappe 1 | ✅ 10.12. (`--hoertest`) |
| 22 | KOSMOS ohne Speicheranforderungen (Muster-Puffer) | 2 | 2 | mittel | bei Gelegenheit |  |
| 23 | Groove-Vorlagen aus eigenen MIDI-Dateien (nur Timing, eigene Dateien) | 3 | 3 | niedrig | Etappe 4 |  |
| 24 | „Erklär mir die Folge“ (Funktionsanalyse als Text) | 3 | 1 | niedrig | Etappe 2 | ✅ 10.12. |

## 8. Referenz „What I Need“ – nur Eigenschaften

Arbeitshypothese nach Gehör, ohne Inhalte zu übernehmen: Moll-Tonart, viertaktige Schleife mit absteigender Bewegung (z. B. i–VII–III–iv-artig), warme, enge Voicings mit Septimen/Nonen, Melodie in kurzen wiederholten Motiven mit Antwortcharakter, Bass reduziert auf Grundtöne mit Synkopen. Abgeleitete Anforderungen: Stilprofil „Deep/Afro“ in ChordGraph (Gewicht auf Stimmführung und Septakkorde), Voicing COLOR dunkel + SPREAD eng, Melody 2.0 Call & Response mit hoher Motivtreue. Keine Akkordfolge, Melodie oder Klang des Titels wird gespeichert oder nachgebaut; die konkrete Folge oben ist nur eine Beschreibung der Gattung.

## 9. UI/UX

- Jede neue Intelligenz zeigt **was** und **warum** (LIVE-Leiste wie bei Phase B).
- Easy/Expert pro Seite: Easy = 3 Regler, Expert = alle. Standard Easy.
- Vorschläge immer vorhörbar und mit einem Klick übernehm- oder verwerfbar; Rückgängig für jede Übernahme.
- Melodie-Seite neu (Etappe 3): oben Phrasen-Ansicht, darunter A–D, rechts Profil/Stärke/Mut, unten „Warum“. Der heutige Aufbau bleibt als „Klassisch“-Ansicht erhalten, bis die neue abgenommen ist.

## 10. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Bestehende Klänge ändern sich unbemerkt | REGDUMP + MIDI-Tests in jeder CI, neue Engines standardmäßig aus |
| Echtzeit-Probleme durch neue Engines | Rechnen im GUI-Thread, `Exchange`, Bench mit Allokationszähler in CI |
| Plattform-Abweichungen | nur Ganzzahl-Bewertung + `Rng`, `--platform`-Check |
| UI wird überladen | Easy/Expert, neue Seiten erst nach Abnahme ersetzen |
| „Intelligent“ klingt schlechter als Zufall | Hörtest-Paket, Gewichte nach Gehör, Profil „Bewahren“ als sicherer Standard |
| Bekannte Altlast: ~65 REGDUMP-Unterschiede Windows ↔ Mac (KOSMOS, Helix, Generator, arp.steps, Zentrale) | eigenes Paket „Plattformgleichheit“, vor Release |

## 11. Roadmap

| Etappe | Inhalt | Aufwand | Abnahme |
|---|---|---|---|
| 0 (erledigt) | Stabilität, Stern-Reise | – | Test-Build `test-engine` |
| 1 | Motiv-Kern C1 · Alternativen-Raster · One Finger · Strum · Hörtest-Paket · B4 · kleine Akkord-Werkzeuge (15/16) | ~2 Wochen | REGDUMP identisch, Hörtest |
| 2 | Intelligent Voicing · Call & Response · Top-Note-Linie · Fortsetzung vorschlagen · Smart Mutation Akkorde · Bibliothek-Filter | ~3 Wochen | Kennzahlen + Hörtest |
| 3 | Varianten A–D · neue Melodie-Seite · Harmonisieren · Wahrscheinlichkeit pro Ebene | ~4 Wochen | Lock-Test, Live = Export je Slot |
| 4 | Inspiration Engine · Kollisionsvermeidung · Bass liest Kontext · Groove-Vorlagen | ~3 Wochen | alles Neue aus = identisch |
| Release | Plattformgleichheit, `git revert 458d191` auf Release-Zweig, Merge nach main nur nach Freigabe | – | Freigabe Lucas |

Aufwand bezieht sich auf Arbeitssitzungen in diesem Tempo, nicht auf Kalenderzeit.

## 12. Nächste konkrete Schritte (Stand 10.12. morgens)
1. Hörtest der Nachtergebnisse (Hörtest-Paket, Test-Download) → Gewichte nachstellen (Alternativen: verminderter Akkord als Tonika-Ersatz steht zu weit oben).
2. B4 Rest: letzte Aufnahme / Stimme als Quelle, Vorhören, Ansicht Original ↔ Ergebnis.
3. Melodie-Seite neu (Entwurf mit Lucas/ChatGPT abstimmen): Phrasen-Ansicht, Motiv-Gedächtnis sichtbar, Varianten A–D (D1–D4).
4. Intelligent Voicing (3.4) auf Basis von `leadTight` + Farbe/Breite/Spannung.
