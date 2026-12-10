# Nachtbericht 10.12.2026 (dev/engine)

## Abschluss 07:00 – Kurzfassung
- 18 Pakete umgesetzt, je eigener Feature-Branch, nach grünen Tests in `dev/engine` übernommen (Stand `5009374`). `main` unverändert (`458d191`), offizielle Downloads unverändert.
- Test-Download `test-engine` = Build von `030b73a` (alle Code-Pakete; danach nur Doku-Commits), CI grün auf Windows und Mac, Mac-REGDUMP identisch mit der Referenz, alle MIDI-Tests bestanden. 68 Kern-Tests lokal bestanden.
- Bewusste Verhaltensänderung: nur Stern-Reise mit fester Kapitel-Länge (Paket 2). Alles andere ist neu und standardmäßig aus bzw. zusätzlich.
- Nicht im Host getestet (Cubase/Ableton) → Host-Testliste unten. Ableton-Absturz ungeklärt (kein Bericht im Ordner).

Laufender Bericht der autonomen Nachtarbeit. Nach jedem Paket aktualisiert. `main` und die offiziellen Downloads sind unberührt.

## Branches
| Branch | Basis | Inhalt | Status |
|---|---|---|---|
| `feature/stability` | dev/engine `0b79890` | Speicheranforderungen im Audio-Thread entfernt | in dev/engine übernommen (`cfcdc75`) |
| `feature/reise-tempo` | feature/stability | Stern-Reise: Tempo halten, Kapitel verlängern | in dev/engine übernommen (`5440083`) |
| `feature/melody2-motif` | dev/engine `bcc6d5b` | Melody 2.0 Grundlage C1: Motiv-Kern | in dev/engine übernommen (`21a03a0`) |
| `feature/akkord-stimmfuehrung` | dev/engine `fa529dc` | Akkorde (Taste): Stimmführung | in dev/engine übernommen (`a155e6b`) |
| `feature/hoertest` | dev/engine `0512da4` | Hörtest-Paket (Werkzeug) | in dev/engine übernommen (`960c76b`) |
| `feature/akkord-strum` | dev/engine `960c76b` | Akkordfolge: Strum | in dev/engine übernommen (`37688d8`) |
| `feature/akkord-tempo` | dev/engine `5b7a299` | Folge halb/doppelt so schnell | in dev/engine übernommen (`14c55b1`) |
| `feature/akkord-ziehen` | dev/engine `14c55b1` | Einzelnen Akkord in die DAW ziehen | in dev/engine übernommen (`ef984a9`) |
| `feature/b4-midi-interpretieren` | dev/engine `b72d2fa` | Phase B4: MIDI-Datei interpretieren | in dev/engine übernommen (`048ac0a`) |
| `feature/akkord-einfuegen` | dev/engine `bdc0d77` | Akkord dahinter einfügen | in dev/engine übernommen (`0ac0a50`) |
| `feature/folge-erklaeren` | dev/engine `0ac0a50` | Folge erklären | in dev/engine übernommen (`3e55c21`) |
| `feature/melody2-c2` | dev/engine `3e55c21` | Melody 2.0 C2: Motiv-Umformungen | in dev/engine übernommen (`32d0d79`) |
| `feature/dialog-motiv-antwort` | dev/engine `32d0d79` | DIALOG: Motiv-Antwort (C3) | in dev/engine übernommen (`e45ccee`) |
| `feature/motiv-live` | dev/engine `54cb718` | Motiv-Gedächtnis live (Anzeige) | in dev/engine übernommen (`7edfb92`) |
| `feature/b4-stimme` | dev/engine `105a442` | B4: Stimme durch die Melodie-Engine | in dev/engine übernommen (`07f606b`) |
| `feature/smart-voicing-kern` | dev/engine `3a2c402` | Kern intelligentes Voicing (nicht eingebunden) | in dev/engine übernommen (`030b73a`) |
| `feature/chord-alternativen` | dev/engine `bcc6d5b` | Akkorde: „Passende Alternativen“ im Rechtsklickmenü | in dev/engine übernommen (`84fb173`) |

## Paket 1 – Stabilität (abgeschlossen, lokal geprüft)

**Ursache gefunden** (lokale Messung mit Aufrufstapeln je Speicheranforderung, nur lokales Werkzeug, nicht eingecheckt):
- ARP: `currentArpSettings()` baute pro Block 16 × 7 Parameternamen als Text („arpS3A“ …) → 112+ Anforderungen.
- STIMMEN: `voiceSettings()`/`voiceGlobals()` bauten „v1On“ … pro Block als Text.
- Akkordfolge: `runProgression()` legte mit `getProgression()` pro Block eine neue Liste an.

**Behebung** (`cfcdc75`): Parameter-Zeiger einmal im Konstruktor auflösen (wie schon bei den LFOs), Akkordfolge in einen vorab reservierten Puffer lesen. Es werden dieselben Werte gelesen, LFO-Modulation wirkt über `modulatedRaw` wie bisher.

**Messung** (lokal, `--bench`, 2000 Blöcke à 512 Samples, 48 kHz, 140 BPM):

| Szenario | Alloc/Block vorher | nachher | Mittel µs vorher | nachher |
|---|---|---|---|---|
| AKKORDE mit Folge + ARP | 147 | 0,74 | 17,8 | 4,7 |
| STIMMEN (5 Stimmen) | 172 | 2,5 | 18 | 4,5 |
| KOSMOS | 14,7 | 14,7 (unverändert, s. offen) | 5 | 4,8 |

**Tests:** REGDUMP alter Stand gegen neuen Stand (beide Linux) byte-identisch · MIDI-Tests 218/218 bestanden.

**Ableton-Absturz 01:10:** Kein Bericht im Ordner „Fractalkeys Project“ gefunden (Stand 01:55). Ohne Bericht keine belastbare Ursache. Plausibler Zusammenhang: Speicheranforderungen im Audio-Thread können bei hoher Last zu Aussetzern führen, ein Absturz lässt sich damit aber nicht belegen.

## Paket 2 – Stern-Reise „Tempo halten, verlängern“ (abgeschlossen, lokal geprüft)

`5440083`: Bei fester Kapitel-Länge (1/2/4/8 Takte) wurde jedes Kapitel bisher in diese Länge gestaucht. Jetzt gilt immer das Reise-Tempo; kurze Kapitel werden aufgefüllt, dichte auf das nächste Vielfache der Länge verlängert. Kein Ton wird abgeschnitten. „Natürlich“ unverändert.

- Bewusste Verhaltensänderung (freigegeben): REGDUMP `kosmos.reise` und `reise.chaos` neu (beide nutzen feste Kapitel-Länge). Alle anderen Zeilen identisch. Die Linux-Werte dieser beiden Zeilen waren bisher identisch mit Mac, daher wurden die neuen Linux-Werte in `tests/regression/referenz.txt` übernommen – CI prüft auf dem Mac.
- Tests: `journey_test` angepasst (Kapitel = Vielfaches der Länge, Abstände wie Natürlich), neuer MIDI-Test (180 BPM, 1/8, Kapitel 1 und 4 Takte → 0,500 Schläge). Alle 60 Kern-Tests und alle MIDI-Tests bestanden.
- Tooltip „Länge pro Kapitel“ beschreibt das neue Verhalten.

## Paket 3 – Audit + Roadmap (abgeschlossen)
`docs/MASTER-ROADMAP.md`: baut auf Entwicklungsplan/Phase B auf (keine Wiederholung). Inhalt: Stand, Musical Intelligence Core (aus vorhandenen Bausteinen), Intelligent Chord Engine (ChordGraph, Progression Mode, One Finger, Voicing mit 6 Reglern, Easy/Expert), Melody Engine 2.0 (C1–D4), Inspiration Engine, Probability/Smart Mutation, 24 bewertete Ideen, Referenz-Track nur als Eigenschaften, UI/UX, Risiken, Etappen 1–4.

## Paket 4 – Melody 2.0 Grundlage C1: Motiv-Kern (abgeschlossen, getestet; noch ohne Wirkung)
`src/core/Motif.h` + `tests/motif_test.cpp`: Signatur (Halbton- und Stufen-Intervalle, relativer Rhythmus), Ähnlichkeit 0..1000 mit Erkennung von Umkehrung und Krebs, Gedächtnis mit 16 Plätzen, Segmentierung an Pausen. Messwerte: Transposition/Augmentation 1000, diatonische Sequenz 945, Umkehrung 940, Krebs 920, ein Ton anders 693, 400 Zufallsmotive im Mittel 293 (keins über Schwelle 780). observe/compare ohne Speicheranforderung. Wird noch von keiner Plugin-Funktion benutzt.

## Paket 5 – Akkorde: „Passende Alternativen“ (Etappe 1, Idee #1; gebaut, nicht im Host getestet)
Rechtsklick auf einen Akkord der Folge → Untermenü mit den 8 besten Ersatzakkorden aus `ChordScore` (Vorgänger/Nachfolger, Folge als Schleife), je mit „gemeinsame Töne · Stimmführung HT · Funktion · leitfremd“. Gewichte = Regler Überraschung/Farbig/Mut. Übernahme behält Länge und Lock. Kein Audio-Thread-Code.
Stichprobe h-Moll Bm–A–D–G (Standardregler): A → F#m, F#sus4, Esus2(7), F#m7, Em7 …, Gmaj7; Bm → C#°7, Em, Em7, C#°, F#m, Bm7. Gewichte sind ein erster Stand – nach Gehör nachstellen (der verminderte Akkord als Ersatz für die Tonika steht zu weit oben).

## Paket 6 – Akkorde (Taste): „Stimmführung“ (Roadmap 3.3; gebaut, lokal getestet, nicht im Host)
Modus „Akkorde“ (eine Taste = Akkord) hat den neuen Schalter **Stimmführung** (Expert-Bereich, neben „Bass dazu“). Jeder Akkord nimmt dieselben Töne in der Lage mit der kleinsten Bewegung zum vorigen, ohne abzuwandern. Kern `src/core/VoiceLead.h` (ganzzahlig, feste Felder). Parameter `chordLead` hinten angehängt, Standard aus.
Tests: `voicelead_test` (32 Akkorde: 608 → 249 HT Bewegung, Mitte ≤ 4 HT), MIDI-Test (9 Akkorde: 142 → 47 HT, gleiche Töne, sauberes Note-Off), alle MIDI-Tests bestanden, REGDUMP identisch, 62 Kern-Tests bestanden.

## Paket 7 – Hörtest-Paket (Etappe 1, Idee #21; Werkzeug)
`FractalKeysSnapshot --hoertest <Ordner>` schreibt 12 MIDI-Dateien (140 BPM) + LIESMICH.txt: Melodie-Eingabe, Phase 1, Bewahren, Interpretieren, Verwandeln, Verwandeln+Mut · Akkorde (Taste) ohne/mit Stimmführung · Stern-Reise Natürlich/4 Takte · Akkordfolge ohne/mit Strum. Geprüft: Die Dateien unterscheiden sich wie erwartet (Melodie-Profile ändern zunehmend mehr Töne; Phase 1 korrigiert nur die leiterfremden). Hinweis: Stern-Reise „1 Takt“ klingt seit Paket 2 wie „Natürlich“ (beide füllen auf ganze Takte auf).

## Paket 8 – Akkordfolge: Strum (Etappe 1, Idee #9; gebaut, lokal getestet, nicht im Host)
Tab „Harmonie & Stil“: Regler **Strum** (bis 1/64 Schlag pro Ton ≈ 27 ms bei 140 BPM) und **Strum-Richtung** (Auf/Ab/Wechselnd). Live und im MIDI-Export gleich, Notenende bleibt. Parameter hinten angehängt, Standard 0 = unverändert. Test: Strum 0 gleichzeitig, Auf tief→hoch, Ab hoch→tief (Abstand 0,0625 Schläge), gleiche Notenzahl, sauberes Note-Off; MIDI-Tests alle bestanden, REGDUMP identisch.
Einschränkung: „Wechselnd“ wechselt live je Anschlag innerhalb der Runde, der Export je Akkord über alle Runden – bei ungerader Akkordzahl kann die Richtung ab der 2. Runde abweichen.

## Paket 9 – Akkordfolge halb/doppelt so schnell (Etappe 1, Idee #15)
Menü „Transformieren“ → „Halbe Geschwindigkeit“ / „Doppelte Geschwindigkeit“: alle Akkordlängen exakt ×2 bzw. ×½ (Kern `harmony::scaleLens` + `scalelens_test`). Geht es nicht für alle Akkorde (¼ Takt halbieren, 4 Takte verdoppeln), bleibt alles unverändert mit Hinweis. Hörbar im Längen-Modus „Pro Akkord“ (Standard). REGDUMP identisch.

## Paket 10 – Einzelnen Akkord in die DAW ziehen (Etappe 1, Idee #16)
Akkord in der Folge anfassen und ziehen → MIDI-Datei nur mit diesem Akkord (Töne/Lage wie im Export, Akkordlänge, Strum). Sperren per Klick passiert jetzt beim Loslassen statt beim Drücken (nötig fürs Ziehen). MIDI-Test: Datei enthält genau die Exporttöne. REGDUMP identisch. Drag-and-Drop selbst ist nur im Host prüfbar.

## Paket 11 – Phase B4, erste Ausbaustufe: MIDI-Datei interpretieren
Melodie-Seite, Bereich Export: **„MIDI-Datei interpretieren …“** → Datei wählen → höchste Linie wird zur Melodie (Kern `phrase::skylineMelody`, Begleitung bleibt draußen) → Melodie-Engine mit den aktuellen Einstellungen → neue Datei **neben der Quelle**: „<Name> (FractalKeys <Profil>).mid“ mit zwei Spuren (Original, Ergebnis). Es wird nichts überschrieben. Tests: `skyline_test`, MIDI-Test (16/16 Töne, Begleitung draußen, Linie mit 4 leiterfremden Tönen → 4 verändert, zweiter Lauf = neuer Name). REGDUMP identisch.
Noch offen (B4 Rest): Aufnahme/Stimme als Quelle, Vorhören im Plugin, Ansicht Original ↔ Ergebnis.

## Paket 12 – Akkord dahinter einfügen (Etappe 2, Idee #10)
Rechtsklick auf einen Akkord → „Akkord dahinter einfügen“: die 8 besten Akkorde zwischen diesem und dem nächsten (ChordScore, Regler-Gewichte; Nachbarn werden nicht vorgeschlagen), höchstens 16 Akkorde. Deckt „Fortsetzung vorschlagen“ (am letzten Akkord) und „Einfügen an beliebiger Stelle“ ab. Stichprobe h-Moll: D→?→G: F#m, Em7, F#sus4 …; G→?→Bm: Em7, Em …

## Paket 13 – Folge erklären (Idee #24)
Rechtsklick → „Folge erklären“: je Akkord Stufe (römisch), Funktion, leitfremd, Übergang (gemeinsame Töne, HT); Mittelwerte und Kadenz-Hinweis. Kern `chordscore::roman/explain` + `explain_test`. Beispiel Bm–A–D–G: i · bVII · bIII · bVI, „Ohne Dominante: schwebend, modal“.

## Paket 14 – Melody 2.0 C2: Motiv-Umformungen (Kern, getestet)
`src/core/MotifTransform.h`: Sequenz, Umkehrung, Krebs, Augmentation/Diminution, Fragment, Antwort – diatonisch, deterministisch. Mit dem C1-Kern geprüft: Sequenz 934, Umkehrung 874, Krebs 920, Augmentation 1000 (Tempo 2000), Antwort 700 mit Schluss auf dem Tonika-Dreiklang.

## Paket 15 – DIALOG: „Motiv-Antwort“ (Melody 2.0 C3 auf vorhandenem Call & Response)
Call & Response existiert schon im Modul DIALOG, daher kein Doppelbau: neue Antwort-Art (hinten angehängt) „Motiv-Antwort (dein Motiv, endet stabil)“. Erste Hälfte wie gespielt, zweite Hälfte in Gegenbewegung, Schluss auf dem Tonika-Dreiklang. Beispiel f#-Moll: 66 69 68 66 61 62 64 68 → 66 69 68 66 61 59 57 54 (Ähnlichkeit 679). „Zufall“ wählt weiter nur unter den alten Arten. dialog-Tests, REGDUMP, MIDI-Tests bestanden.

## Paket 16 – Melodie: Motiv-Gedächtnis live (C1 angebunden, nur Anzeige)
Beim Spielen auf der Melodie-Seite werden Motive an Pausen (≥ ½ Schlag) abgegrenzt und wiedererkannt – auch transponiert, umgekehrt, rückwärts. LIVE-Bereich: „MOTIV-GEDÄCHTNIS · Motiv 1 · als Umkehrung erkannt (87 %) · 3× gespielt“. Audio-Thread ohne Speicheranforderung, keine Wirkung auf Noten. MIDI-Test (a-Moll: Motiv, +12, diatonisch umgekehrt → eine id, 3×). REGDUMP identisch; Melodie-Bench unverändert 0,5 Alloc/Block (wie Phase 1). Hinweis: Die Erkennung arbeitet in der eingestellten Tonart.

## Paket 17 – Phase B4: Stimme durch die Melodie-Engine
Stimme-Bereich: Knopf **„Durch Melodie-Engine → MIDI …“** (Speichern-Dialog): erkannte Stimme mit den aktuellen Einstellungen verarbeiten, Spuren „Original“ + „FractalKeys <Profil>“. Gemeinsamer Teil mit B4-Datei (`interpretPhraseToTracks`). Test: gesummte Melodie C D E G E → 2 Spuren à 5 Töne. REGDUMP identisch. Damit sind MIDI-Datei und Stimme als Offline-Quellen da; „letzte Aufnahme“ entspricht ohnehin dem bestehenden Export (Live = Offline ist getestet).

## Paket 18 – Etappe 2 vorbereitet: Kern „Intelligentes Voicing“ (Roadmap 3.4, nicht eingebunden)
`src/core/SmartVoicing.h`: plant die Lagen der ganzen Folge (Viterbi über die Schleife) mit Farbe (Register), Breite, Glätte und Mulm-Schutz. Test (Bm7–Amaj7–Dmaj7–Gmaj7): Bewegung 57 → 24 HT, Farbe verschiebt die Mitte 52 → 76, Breite 8 → 15 HT, keine Terz unter E3. Einbindung (als neue Voicing-Art, Planung außerhalb des Audio-Threads) ist ein eigener Schritt mit Hörtest.

## Host-Testliste (Cubase / Ableton) für die Nacht-Version
Je Punkt: Was tun → was erwartet wird. Alles Neue ist standardmäßig aus bzw. zusätzlich – alte Projekte müssen gleich klingen.
1. **Altes Projekt laden** → klingt wie vorher (Bassline Hi-Tech 1, Akkorde, Kosmos).
2. **Akkorde + ARP mit einem schweren Serum-Preset** (das, das vorher geknackt hat) → keine Aussetzer; CPU-Anzeige des Plugins niedrig.
3. **Stern-Reise, Länge pro Kapitel „4 Takte“** → gleiches Tempo wie „Natürlich“, kein plötzliches Schnellerwerden; Kapitel dauern 4/8/12 Takte.
4. **Akkordfolge, Rechtsklick auf einen Akkord** → „Passende Alternativen“ (übernehmen ändert nur diesen Akkord), „Akkord dahinter einfügen“, „Folge erklären“.
5. **Tab „Harmonie & Stil“ → Strum 50 %, Richtung Auf/Ab/Wechselnd** → Akkordtöne nacheinander; Strum 0 = wie bisher.
6. **„Transformieren“ → Halbe/Doppelte Geschwindigkeit** → Akkorde doppelt/halb so lang (Längen-Modus „Pro Akkord“).
7. **Akkord in der Folge anfassen und in die DAW ziehen** → MIDI-Clip mit genau diesem Akkord. Kurzer Klick sperrt/entsperrt weiterhin.
8. **Modus „Akkorde“ (eine Taste = Akkord), Expert: „Stimmführung“ an** → Akkorde springen nicht mehr, bleiben in einer Lage.
9. **Melodie-Seite: eine kurze Phrase spielen, Pause, dieselbe Phrase höher/umgekehrt** → LIVE-Bereich „MOTIV-GEDÄCHTNIS … wiedererkannt / als Umkehrung erkannt, 2×“.
10. **Melodie-Seite: „MIDI-Datei interpretieren …“** → neue Datei „<Name> (FractalKeys <Profil>).mid“ neben der Quelle, zwei Spuren.
11. **Stimme: WAV laden → „Durch Melodie-Engine → MIDI …“** → gespeicherte Datei mit zwei Spuren.
12. **DIALOG: Antwort-Art „Motiv-Antwort“** → Antwort beginnt wie dein Motiv und endet ruhig auf dem Grundton/Dreiklang.
13. **Hörtest-Paket** (12 MIDI-Dateien) in die DAW ziehen → Unterschiede anhören, Eindruck zu Melodie-Profilen, Stimmführung, Strum notieren.

## Prozess-Hinweis CI
Jeder Push eines Feature-Branches startet einen vollen Build (Workflow `on: push` ohne Filter) und verdrängt den Test-Build von `dev/engine` in der Warteschlange. Ab 03:40 werden Feature-Branches nicht mehr einzeln gepusht; überflüssige Läufe wurden abgebrochen (nur Läufe, keine Branches oder Daten). Vorschlag für später: Workflow-Trigger auf `main`/`dev/**` beschränken (erst nach deiner Zustimmung, ändert die CI).

## CI / Test-Download
- 02:05 Test-Build `5440083` (Stabilität + Stern-Reise): **grün** – Windows, Mac, Windows-Prüfung, Design/MIDI-Tests; Mac-REGDUMP identisch mit der (angepassten) Referenz, MIDI-Tests alle bestanden. `test-engine` erneuert.
- 02:28 Test-Build `fa529dc` gestartet (Alternativen + Motiv-Kern) – wegen Warteschlange durch den nächsten ersetzt.
- 02:52 Test-Build `a155e6b` gestartet – in der Warteschlange durch neueren ersetzt; ebenso `960c76b`.
- Test-Build `37688d8` (Stimmführung, Hörtest, Strum): **grün** auf Windows und Mac, Mac-REGDUMP identisch mit der Referenz, MIDI-Tests alle bestanden, `test-engine` erneuert. Messbank CI: Akkorde+ARP Mac 0,54 Alloc/Block (Max 29,9 µs), Windows 0,60; STIMMEN Mac 2,08, Windows 2,60.
- danach: Build `b72d2fa` in Warteschlange durch `048ac0a`+ ersetzt.
- Test-Build `bdc0d77` (inkl. Alternativen, Motiv-Kern, Stimmführung, Strum, Tempo, Akkord ziehen, B4): **grün**, Mac-REGDUMP identisch, MIDI-Tests alle bestanden, `test-engine` erneuert.
- Test-Build `7edfb92` (Einfügen, Folge erklären, C2, Motiv-Antwort, Motiv-Gedächtnis): **grün**, Mac-REGDUMP identisch, MIDI-Tests alle bestanden, `test-engine` erneuert.
- Test-Build `030b73a` (B4 Stimme, Voicing-Kern): **grün**, Mac-REGDUMP identisch mit der Referenz, MIDI-Tests alle bestanden, `test-engine` erneuert = **Stand aller Pakete dieser Nacht**.
- 05:00: Absturzbericht weiterhin nicht im Ordner „Fractalkeys Project“.

## Offen
- KOSMOS: ~15 kleine Anforderungen pro Block (`musterSequence` liefert pro Schritt einen neuen Vektor). CPU unkritisch (4,8 µs). Behebung erfordert Signaturänderung im Muster-Kern → später, eigener Branch.
- Ableton-Absturz: Bericht nötig.
