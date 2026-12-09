# Phase B – Melody Engine Intelligence: Umsetzungsplan (B1–B5)

Stand 9.12.2026, Zweig `dev/engine` (Basis `1eb1a6a`). **Nur Planung. Umsetzung erst nach deinem Host-Test und ausdrücklicher Freigabe.**
Grundlage: Phase-A-Bausteine (`Phrase.h`, `HarmonyContext.h`, `EngineApi.h`, `EngineSettings.h`, `Rng.h`), `MelodyEngine.h` (Phase 1), `docs/ENTWICKLUNGSPLAN-INTELLIGENZ.md` Abschnitt 6–7.

## 0. Leitidee: „Nur ändern, wenn es besser klingt“

Die Engine soll eine Note nicht verändern, weil sie es kann, sondern nur, wenn die Änderung **musikalisch messbar besser** ist. Dafür gibt es drei Mechanismen:

1. **Die Originalnote ist immer Kandidat.** Sie wird nach denselben Kriterien bewertet wie jede Alternative.
2. **Änderungsschwelle:** Eine Alternative gewinnt nur, wenn sie das Original um mindestens `θ` übertrifft. `θ` hängt von Profil und Eingriffsstärke ab und ist in PRESERVE sehr hoch.
3. **Nur echter musikalischer Gewinn zählt:** Der Vorsprung muss aus harmonischen oder melodischen Kriterien kommen (Skala, Akkord, Auflösung, Stimmführung). Gleichstand-Brecher und reine Neuheit reichen nie, um eine gute Note zu ersetzen.

Jede Entscheidung wird mit Begründung protokolliert, zum Beispiel „behalten: Akkordton auf Zählzeit“ oder „geändert: b9 über Grundton → Terz, Schritt abwärts wie gespielt“.

## 1. Schutz von Phase 1 (unverhandelbar)

- **Neuer Schalter „Intelligente Engine“** (Host-Parameter `meIntel`, hinten angehängt, **Standard aus**).
  - **Aus:** Es läuft exakt der Phase-1-Pfad (`melody::Engine`, `rate()`, `choose()`), unverändert.
  - **An:** Es läuft der neue Bewerter. Erst dann wirken Modus, Eingriff, Mut und Seed.
  - Alte Projekte haben den Parameter nicht und laden „aus“.
- Der Phase-1-Code wird nicht umgebaut. Die neue Logik liegt in neuen Dateien (`MelodyCriteria.h`, `MelodyIntel.h`).
- **Abnahme:**
  - Alle bisherigen MIDI-Tests (215) und der REGDUMP sind identisch.
  - Ein neuer Golden-Test hält die Phase-1-Ausgabe für 3 Eingabemodi × 4 Akkordfolgen × 3 Seeds fest.

**Entscheidung nötig (E1):** Neuer Schalter mit Standard „aus“ (empfohlen) – oder ersetzt die Intelligenz das bisherige INTERPRETATION-Verhalten? Ein Ersatz würde alte Projekte verändern.

## 2. B1 – Kriterien und Gewichtung

**Ganzzahlige Bewertung:**
- Alle Kriterien rechnen in **Milli-Punkten (int32)**, ohne Gleitkomma.
- **Begründung:** Gleitkomma-Summen können sich je nach Compiler unterscheiden (z. B. FMA auf ARM). Damit wäre bei knappen Entscheidungen die Gleichheit zwischen Windows und Mac nicht garantiert.
- **Folge:** Ganzzahlen sind auf allen Plattformen und live/offline bit-identisch.

**Kriterien** (je Kandidat, Bereich etwa −1000 … +1000 vor Gewichtung):

| # | Kriterium | misst | Hinweis |
|---|---|---|---|
| K1 | Skala | Ton in der Skala; Ausnahme Leitton/chromatischer Durchgang auf schwacher Zeit, wenn er schrittweise in einen Akkordton führt | ersetzt das grobe +2/−6 |
| K2 | Akkordbezug × Betonung | Akkordton (Grundton > Terz > Quinte > Option), gewichtet mit `metricWeight` | auf Zählzeit stark, auf Sechzehntel schwach |
| K3 | Dissonanz-Vermeidung | kleine None über Akkordton auf betonter Zeit; „Avoid Notes“ je Akkordtyp | nur Strafe |
| K4 | Treue / Änderungskosten | Abstand zur Eingabe in Halbtönen und Skalenstufen | in PRESERVE dominant |
| K5 | Kontur | Richtung wie die Eingabe (auf/ab/gleich) | wie Phase 1, feiner abgestuft |
| K6 | Intervall-Treue | Intervall zum vorigen Ton wie gespielt | |
| K7 | Stimmführung | Schritt bevorzugt; nach großem Sprung (> 4 HT) Gegenrichtung | Sprung-Ausgleich |
| K8 | Auflösung | vor dem Akkordwechsel: Ziel = Akkordton des **nächsten** Akkords oder Schritt dorthin; Leitton → Tonika bei Dominante | siehe B3 |
| K9 | Lage | Tonumfang um den Anker; Strafe außerhalb ± 1 Oktave | verhindert Wegdriften |
| K10 | Wiederholung ↔ Neuheit | Pendeln (A-B-A-B), lange gleiche Ketten, die die Eingabe nicht hat | nur Strafe |
| K11 | Zweitstimme (KOMBINATION) | Konsonanz zum Original (Terz/Sexte > Quarte/Quinte), keine Quint-/Oktavparallelen zum vorigen Paar | nur im Kombinationsmodus |

**Gesamtwert:**
- `Σ wᵢ · Kᵢ / 1000`, Gewichte in Promille.
- Die Gewichte kommen aus dem Profil (Abschnitt 3), die Eingriffsstärke interpoliert zwischen den Profilen.
- Die Detail-Einstellungen aus `EngineSettings` (A5) multiplizieren zusätzlich, Standard 1000 = neutral.

**Kandidaten:**
- Original, dazu ±12 Halbtöne um den Anker; in Kombination wie Phase 1 mit Anker +4 und ohne Sekunden zum Original.
- Feste Array-Größe 25, ohne Speicheranforderung.

## 3. B2 – PRESERVE / INTERPRET / TRANSFORM, Eingriffsstärke, Mut, Seed

**Profile** (Startwerte, werden im Hörtest justiert):

| Gewicht (‰) | K1 Skala | K2 Akkord | K3 Dissonanz | K4 Treue | K5 Kontur | K6 Intervall | K7 Stimmführung | K8 Auflösung | K9 Lage | K10 Wiederholung | θ Schwelle |
|---|---|---|---|---|---|---|---|---|---|---|---|
| PRESERVE | 1000 | 300 | 800 | 3000 | 600 | 600 | 200 | 300 | 500 | 100 | sehr hoch |
| INTERPRET | 1000 | 900 | 1000 | 1000 | 900 | 700 | 600 | 800 | 700 | 400 | mittel |
| TRANSFORM | 800 | 1000 | 1000 | 250 | 400 | 200 | 900 | 1000 | 800 | 900 | niedrig |

**Eingriffsstärke** (0..1, innerhalb des gewählten Modus):
- Profil P mit Nachbarprofil interpolieren: 0 = Profilmitte Richtung konservativ, 1 = Richtung mutiger Nachbar. Ganzzahlig in Promille.
- `θ` sinkt mit der Stärke. Die Änderungsrate steigt dadurch **monoton**; das wird getestet.
- **PRESERVE bei Stärke 0:** Töne in der Skala bleiben exakt. Töne außerhalb werden minimal korrigiert (nächster passender Ton, kleinster Abstand).

**Mut** (0..1):
- **0:** immer der beste Kandidat. Bei Gleichstand entscheidet ein Hash, deterministisch wie Phase 1.
- **> 0:** Auswahl aus den Kandidaten, deren Wert höchstens `Δ(Mut)` unter dem besten liegt (höchstens K = 4).
  - Gewichtung ganzzahlig: Gewicht = `max(1, (Δ − Abstand))²`.
  - Wurf über `rng::weighted(Key{seed, PMelodyPick, tick, versuch})`.
  - **Wichtig:** Mut erlaubt nie, eine Note zu nehmen, die schlechter ist als das Original minus Schwelle. „Gut funktionierende“ Noten bleiben also auch bei Mut geschützt, außer TRANSFORM mit hoher Stärke.

**Seed und Reproduzierbarkeit:**
- **Schlüssel:** Seed (`meSeed`), Zweck, Song-Position in Ticks und Notenindex innerhalb des Anschlags.
- Der Schlüssel ist unabhängig von Blockgröße, Samplerate und Reihenfolge anderer Ereignisse. Damit ist live = offline = Export, auf Windows und Mac gleich.
- `std::*_distribution` und Gleitkomma werden in diesem Pfad nicht verwendet.

## 4. B3 – Harmonische Auflösung zum nächsten Akkord

Aus dem HarmonyContext (A3) liegen bereits vor: aktueller und nächster Akkord, `beatsToNext`, Funktion (T/S/D) und Betonung.

- **Vorbereitungsfenster:** Endet die Note nach dem Akkordwechsel oder liegt sie höchstens 1 Beat davor, zählen auch Akkordtöne des **nächsten** Akkords (Antizipation) – auf schwacher Zeit stärker als auf betonter.
- **Spannung → Lösung:** Ein Nicht-Akkordton auf schwacher Zeit ist erlaubt, wenn er per Schritt (1–2 HT) in einen Akkordton des nächsten Akkords führt (Durchgangs-/Wechselnote).
- **Dominante:** Ist der aktuelle Akkord eine Dominante zur Tonika des nächsten, bekommt der Leitton auf der letzten schwachen Zeit einen Bonus und die Auflösung auf den Grundton einen Bonus.
- **Phrygisch/Hitech:** Der Halbtonschritt b2 → 1 zählt in phrygischen Skalen als gewünschte Auflösung und nicht als Dissonanz. Das ist wichtig für Psytrance.
- **Grenze live:** Live kennt die Engine den nächsten Akkord, aber nicht die nächste gespielte Note. Die Auflösung wird deshalb **vorbereitet** (Tonwahl jetzt), nicht nachträglich korrigiert. Es gibt keine Latenz.

## 5. Live- und Offline-Gleichheit

- Es gibt **eine** Bewertungsfunktion `decide(state, input, harmony, settings)` für live und offline.
  - **Live:** pro Note-On im Audio-Thread, mit festen Puffern.
  - **Offline:** dieselbe Funktion Note für Note in Zeitreihenfolge, wie `MelodyInterpretEngine` (A4).
  - Der Zustand (vorige Eingabe und Ausgabe, Wiederholungszähler) ist ein POD und wird identisch fortgeschrieben.
- **Optional, nur offline: „Vorausschau“** (Entscheidung E2). Die Engine darf die **nächste** Eingabenote kennen und daraus bessere Auflösungen wählen.
  - Das ist musikalisch wertvoll, aber dann gilt offline ≠ live.
  - Deshalb ist die Vorausschau getrennt schaltbar und in der Herkunft (`Provenance`) markiert. Standard ist aus.
- **Tests:**
  - Processor live über die Song-Position gegen offline über die Phrase, für alle Profile × 3 Stärken × 3 Mut-Werte × 2 Seeds: identisch.
  - Dazu Export gegen Live-Aufnahme.

## 6. B4 – Eingabequellen offline: MIDI-Import, Aufnahme, Stimme

| Quelle | Weg zur Phrase | Besonderheit |
|---|---|---|
| Live-Aufnahme (Melodie-Seite) | `fromBeats` (A2) aus `melodyCaptureNotes` | Takt-Anfang ist bekannt |
| Stimme (Voice-to-Melody) | `fromVoiceNotes` (A2) mit Host-Tempo | Unsichere Noten (niedrige `confidence`) bekommen geringere Treue-Gewichtung. Die Engine darf dort mehr korrigieren. |
| MIDI-Datei | neuer Leser: Datei → Phrase. Bei Mehrstimmigkeit die **höchste Linie** als Melodie (Skyline), Rest als Stimme 1 „Begleitung“ | Bestehender MIDI-Import (Pattern/Generator) bleibt unverändert und getrennt. |

**Ablauf in der Oberfläche** (Melodie-Seite, neuer Bereich „Offline“):
1. Quelle wählen.
2. „Interpretieren“ läuft im Hintergrund-Thread, das Ergebnis erscheint als Liste oder Piano-Streifen: Original grau, Ergebnis farbig, geänderte Noten markiert.
3. Exportieren per Drag & Drop als MIDI-Datei, mit gewählten Einstellungen und Seed im Dateinamen.
4. Vorhören über den bestehenden Vorhör-Klang.

**Vorhören innerhalb des Plugins** wird über `PhraseExchange` (A1) ohne Sperre an den Audio-Thread übergeben. Entscheidung E3: in B oder erst in D.

## 7. B5 – Begründungen im LIVE-Bereich

- Der Audio-Thread schreibt pro Entscheidung `{Tonhöhe ein, Tonhöhe aus, behalten/geändert, Hauptgrund, Zweitgrund}` (8 Byte) in einen lock-freien Ring mit 64 Einträgen. Das GUI liest daraus.
- Anzeige: „F#3 → A3 · Akkordterz auf Zählzeit · Schritt wie gespielt“ bzw. „C#4 behalten · passt bereits“.
- Kennzahlen live: Anteil geänderter Noten der letzten 8 Takte.

## 8. Musikalische Qualität: Testkorpus und objektive Kennzahlen

**Testkorpus** (eigene Testmelodien, keine fremden Werke):

| Gruppe | Inhalt | Erwartung |
|---|---|---|
| G1 „gute Melodie“ | 8 Hitech-/Psy-Leads in F# phrygisch und A-Moll, Akkordtöne auf Zählzeiten, saubere Stimmführung | PRESERVE/INTERPRET mit niedriger Stärke: **≥ 98 % unverändert** |
| G2 „Fehler eingebaut“ | G1 mit gezielt eingebauten Fehlern: Skalenfremde Töne, b9 auf Zählzeit, falscher Akkordton vor dem Wechsel (je 10–15 %) | INTERPRET: ≥ 90 % der Fehler korrigiert, ≤ 3 % der richtigen Noten geändert |
| G3 Tonleiter-Läufe, Arpeggien, Tonwiederholungen | | Kontur und Rhythmus bleiben erhalten |
| G4 große Sprünge | | Sprung-Ausgleich messbar |
| G5 Dominant-Kadenzen (z. B. C#7 → F#m) | | Leitton → Grundton aufgelöst |
| G6 Stimme | 2 gesummte Testsignale (wie bei Voice A0/B) | unsichere Noten werden eher korrigiert |
| G7 Zufällige Eingaben | 1000 zufällige Phrasen | Robustheit: kein Absturz, nichts hängt, Live = Offline |

**Objektive Kennzahlen** (je Profil × Stärke, Zielbereiche werden mit dem ersten Hörtest festgelegt):

| Kennzahl | Bedeutung |
|---|---|
| Änderungsrate | Anteil geänderter Noten; muss mit der Stärke monoton steigen |
| Behalt-Rate guter Noten | G1: unverändert gebliebene Noten |
| Korrektur-Rate | G2: korrigierte Fehler / eingebaute Fehler |
| Fehlkorrektur-Rate | G2: geänderte richtige Noten |
| Akkordton-Anteil auf Zählzeiten | Metrisches Gewicht ≥ 0,5 |
| Auflösungs-Rate | Noten vor dem Akkordwechsel, die im nächsten Akkord landen oder per Schritt hineinführen |
| Dissonanz-Zahl | b9 über Akkordton auf Zählzeit; Quint-/Oktavparallelen (Kombination) |
| Kontur-Treue | Anteil gleicher Richtungen wie die Eingabe |
| Intervall-Profil | mittleres Intervall, Sprung-Anteil (> 5 HT), Sprung-Ausgleich-Rate |
| Monotonie | längste Kette gleicher Töne, Pendel-Zahl |
| Lage | Tonumfang, Abstand zum Anker |
| Neuheit | Editierdistanz Eingabe ↔ Ausgabe (TRANSFORM über, PRESERVE unter Schwelle) |

**Hörtest-Paket für dich:**
- Ein Befehl erzeugt aus dem Korpus MIDI-Dateien: Original und je Profil, Stärke 0,25/0,5/0,75 und Mut 0/0,5.
- Die Dateinamen sind kodiert, damit du blind vergleichen kannst; eine Auflösungsliste liegt getrennt bei.
- Du bewertest in Cubase mit Serum (1–5). Daraus werden die Gewichte justiert, bevor B abgenommen wird.

## 9. CPU und Echtzeit

- **Pro Note-On:** 25 Kandidaten × 11 Kriterien in Ganzzahlen. Der Aufwand ist deutlich unter dem Phase-1-Pfad mal 3.
  - Ziel: **≤ 10 µs pro Anschlag** im schlechtesten Fall, gemessen.
  - Keine Speicheranforderung, keine Sperre, keine Zusatzlatenz.
- Der HarmonyContext ist schon vorberechnet (A3). Pro Anschlag gibt es nur Tabellenabfragen.
- **Bench:**
  - Neues Szenario „MELODIE intelligent (gespielt)“ und ein Akkordtrommeln-Stresstest mit 10 Tasten gleichzeitig.
  - **Grenzen:** Mittel ≤ Phase-0-Melodie + 5 µs/Block, Speicheranforderungen pro Block für den neuen Pfad = 0, gemessen mit Zähler um `decide()`.
- Offline-Interpretation im Hintergrund-Thread. Ziel: 1000 Noten < 50 ms.

## 10. Arbeitspakete, Reihenfolge, Abnahme

| Paket | Inhalt | Abhängig von | Abnahme |
|---|---|---|---|
| B0 | Schalter `meIntel`, Golden-Test Phase 1 | – | Phase 1 identisch |
| B1 | `MelodyCriteria.h`: K1–K11 in Ganzzahlen, Unit-Tests je Kriterium | B0 | Einzeltests, Plattform-Golden |
| B2 | `MelodyIntel.h`: Profile, Stärke, Schwelle, Mut, Seed; Live-Anbindung im Processor | B1 | Monotonie, Mut 0 deterministisch, Mut > 0 reproduzierbar, Live = Offline |
| B3 | Auflösung (K8), Dominante, Phrygisch | B1 | G5-Kennzahlen |
| B4 | Offline: Quellen, MIDI-Leser (Skyline), Hintergrund-Lauf, Export, Vorhören (nach E3) | B2 | Live = Offline = Export; 1000 Noten < 50 ms |
| B5 | Begründungs-Ring, Anzeige im LIVE-Bereich, Tooltips | B2 | keine Allokation, Anzeige im Screenshot geprüft |
| BQ | Korpus, Kennzahlen-Werkzeug `--melody-metrics`, Hörtest-Export | B1 | Kennzahlen im Zielbereich, Hörtest bestanden |

**Reihenfolge:** B0 → B1 → BQ (früh, damit jede Änderung gemessen wird) → B2 → B3 → B5 → B4.

**Gesamtabnahme Phase B:**
- Phase 1 und alle bisherigen Tests identisch.
- Kennzahlen im Zielbereich.
- Live = Offline = Export auf Windows und Mac.
- Bench innerhalb der Grenzen.
- Dein Hörtest in Cubase ist bestanden.

## 11. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| „Richtig, aber langweilig“ | K10, TRANSFORM-Profil, Neuheits-Kennzahl, Hörtest |
| Zu viele Änderungen | Schwelle θ, Behalt-Rate als harte Abnahme |
| Gewichte überangepasst an den Korpus | G7 zufällig, Hörtest mit eigenem Material |
| Windows ≠ Mac | Ganzzahl-Bewertung, `Rng.h`, Plattform-Golden in `--platform` |
| Phase-1-Veränderung | Schalter aus, Golden-Test, REGDUMP |
| CPU-Spitzen bei Akkord-Trommeln | feste Kandidatenzahl, Bench-Stresstest |

## 12. Entscheidungen, die deine Zustimmung brauchen

1. **E1:** Neuer Schalter „Intelligente Engine“ mit Standard aus (empfohlen), statt das bisherige INTERPRETATION-Verhalten zu ersetzen.
2. **E2:** Offline-Vorausschau als getrennte Option (offline ≠ live, gekennzeichnet) – ja oder nein.
3. **E3:** Vorhören im Plugin schon in Phase B (über `PhraseExchange`) oder erst in Phase D.
4. **E4:** Ganzzahlige Bewertung für den neuen Pfad (empfohlen, für Plattformgleichheit).
5. **E5:** Hörtest-Ablauf: Blindvergleich mit kodierten MIDI-Dateien, Bewertung 1–5.

---

## Stand der Umsetzung (9.12.2026, nach Freigabe „weiter nach Plan“)

**Getroffene Entscheidungen** (jeweils die Empfehlung, weil keine andere Vorgabe kam):
- E1: Schalter „Intelligent“, Standard aus.
- E2: keine Vorausschau.
- E3: Vorhören später.
- E4: Ganzzahl-Bewertung.

| Paket | Stand |
|---|---|
| B0 | `meIntel` (hinten angehängt, Standard aus); Phase 1 unverändert, alle bisherigen MIDI-Tests grün |
| B1 | `src/core/MelodyIntel.h`: 11 Kriterien in Ganzzahlen. Akkordtöne außerhalb der Skala (z. B. Leitton G# über E in a-Moll) gelten als passend. |
| B2 | Profile, Stärke (interpoliert), Schwelle θ (3000/700/200), Mut (nie schlechter als Original + θ), Seed über `Rng.h`; live im Processor über `melody::Engine::noteOnWith` (MIDI-Sicherheit wie Phase 1), offline in `MelodyInterpretEngine` |
| B3 | Auflösung zum nächsten Akkord, Leitton bei Dominante, phrygisch b2→1 |
| B5 | Begründung der letzten Entscheidung im LIVE-Bereich der Melodie-Seite |
| B4 | offen (Quellen-Auswahl, MIDI-Leser, Hintergrund-Lauf, Export in der Oberfläche) |
| BQ | Korpus-Test `tests/melodyintel_test.cpp`; Hörtest-Paket offen |

**Kennzahlen** (Kern-Test):

| Kennzahl | Ergebnis |
|---|---|
| Gute Melodien behalten | 100 % |
| Eingebaute Fehler korrigiert | 93,8 % |
| Richtige Noten geändert | 1,4 % |
| Änderungsrate über Bewahren → Verwandeln | 0,01 / 0,04 / 0,10 / 0,26 / 0,47 / 0,49 / 0,55 / 0,64 / 0,76 (monoton) |
| Auflösung vor E → Am | 4/4 |
| Zeit pro Entscheidung | 1,1 µs |
| Speicheranforderungen | 0 |

**Processor-Tests** (lokal, 218 OK):
- live = offline in 24 Kombinationen (Modus × Profil × Stärke × Mut)
- keine hängenden Noten

**Bench:** MELODIE intelligent 4–6 µs/Block, Speicheranforderungen pro Block wie Phase 1.
