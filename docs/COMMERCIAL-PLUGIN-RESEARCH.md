# Kommerzielle Plugins – Funktionsvergleich für FractalKeys

Stand 9.12.2026. Nur Analyse, keine Implementierung.

## Regeln dieser Recherche

- Die Produkte sind **kommerziell, nicht Open Source**. Es gibt keinen Code-Zugang, keine Dekompilierung und kein Zurückentwickeln.
- Grundlage sind nur öffentlich zugängliche Produktinformationen. Später kommen deine Praxistests dazu (Abschnitt F).
- Jede Aussage ist gekennzeichnet:

| Kennung | Bedeutung |
|---|---|
| **[Beleg]** | steht so auf der öffentlichen Produktseite |
| **[Beobachtung]** | Fehlendes oder Widersprüchliches auf der Seite |
| **[Deutung]** | meine Interpretation, nicht belegt |
| **[Idee]** | Vorschlag für FractalKeys |

- Funktionen von FractalKeys sind am Code geprüft. Stand ist `main` `458d191`, dazu die Entwicklungszweige, wo angegeben.

## Quellen

- BASSHOLE 1.2: https://calabiyau.gumroad.com/l/zjdsgp
- Chord Engine: https://calabiyau.gumroad.com/l/cwhou
- Hersteller: Calabi Yau Audio Devices, https://calabiyau.gumroad.com/ (gebaut nach eigener Angabe mit C++/JUCE)

Abgerufen am 9.12.2026. Es gab keine Videos, Handbücher oder Screenshot-Beschriftungen.

---

## A1. BASSHOLE 1.2 – Funktionsanalyse

**[Beleg]**
- **Art:** ein **Bass-Synthesizer** (Klangerzeugung) für Rolling Basslines in Psytrance, Techno, Hard Techno, Full-On, Darkprog und Bass Music. Der Hersteller nennt ihn „surgical bass synthesizer“.
- **Aufbau:**
  - Teil A: 2 Oszillatoren → Filter A,
  - Teil B: 2 Oszillatoren → Filter B,
  - A und B **in Echtzeit phasengekoppelt**,
  - eigene **SUB**-Ebene,
  - **SAMPLE**-Ebene für den Transienten (Wellenform, Startversatz, Decay, Lautstärke, Tonhöhe).
- **Phase und Timing:**
  - „MST Phase Anchor“, synchron zur DAW in Notenwerten 1/4 bis 1/64,
  - Modus **PRESERVE** hält Attack-Transient und Sub-Phase von Note zu Note gleich, bei jedem Tempo.
- **Signalweg:**
  - zwei unabhängige **4-Band-Multiband-Sättiger**: Bänder LOW (Transformer), L-MID (Tape), H-MID (Röhre), HIGH (Sättigung); verstellbare Übergangsfrequenzen; Drive-Hüllkurve je Band; Live-Spektrum,
  - danach Fuzz-Bank → Chorus → EQ → Ausgang, **Reihenfolge veränderbar**,
  - Pegelanzeige True Peak und LUFS.
- **Vergleich:** Slots **A / B / C** zum sofortigen Umschalten, mit Kopieren.
- **Prüftöne:** F1, G1, A1, C2.
- **Formate und Preis:** VST3/AU/Standalone (Mac), VST3/Standalone (Windows); Lizenzschlüssel, offline; 40 €.

**[Beobachtung]**
- Titel 1.2, Installer heißen 1.0.0.
- Es gibt keine Angaben zu MIDI, Zufall, Variationen oder Werks-Presets. Fuzz-Bank und Chorus sind nicht beschrieben.

**[Deutung] Welches Problem es löst**
- Beim Rolling Bass (Kick + 3 Bass-16tel) soll jede Bassnote **gleich anschlagen**.
- Freilaufende Oszillatoren erzeugen je nach Phase unterschiedliche Anfänge, Druck und Klicks. Phase-Anchor und PRESERVE beheben genau das.
- Die zweigeteilte Klangerzeugung plus Sub plus Transienten-Sample trennt die Aufgaben: Körper, Tiefe, Anschlag.
- Multiband-Sättigung färbt die Frequenzbereiche getrennt, ohne den Sub zu verschmutzen.
- A/B/C erlaubt schnelles Hörvergleichen beim Sounddesign.

## A2. Chord Engine – Funktionsanalyse

**[Beleg]**
- **Art:** MIDI-Effekt (Akkord-Generator, Arpeggiator, Harmonie-Werkzeug). VST3, AU, AAX; Mac und Windows; 25 €.
- **Module:**
  1. **NRT Tonnetz:** Dur- und Molldreiklänge auf einem geometrischen Gitter; P-, R- und L-Transformationen mit einem Klick für weiche Übergänge.
  2. **Cardinal Points:** Akkorde außerhalb der Tonleiter über **verminderte Zyklen und übermäßige Symmetrie** (Film, Sci-Fi, dunkle Elektronik, Progressive).
  3. **In Key:** Akkordwahl auf Skala, Modus oder Oktave festgelegt, während man erweiterte, alterierte und Septakkorde anhört.
  4. **Interaktiver Quintenkreis:** Tonart-Beziehungen, Voicing-Vorschau, eigene Folgen bauen.
  5. **Progression Pad + Voice-Leading-Lock:** mehrtaktige Folgen mit **automatischer weicher Stimmführung**, Umkehrungen, Spread, **Weglassen der Quinte**.
  6. **Step-Arpeggiator + Strum-Engine:** eigene Rhythmen, einstellbare Step-Anzahl, Ping-Pong, **Strum mit Beschleunigungskurve**, MIDI-Humanisierung.
  7. **Drag-and-drop:** Akkorde, gestrummte Voicings und Arpeggios direkt in die Piano-Roll ziehen.

**[Beobachtung]** Es gibt keine Angaben zu Parametern, Bereichen, Längenbegrenzung, der genauen P/L/R-Umsetzung, Version, Systemanforderungen, Video oder Screenshots.

**[Deutung] Welches Problem es löst**
- Produzenten ohne Harmonielehre sollen schnell zu „filmischen“ Akkordwechseln kommen, die trotzdem glatt klingen. Das leisten Tonnetz und Voice-Leading-Lock.
- Wer es dunkler will, bekommt symmetrische Harmonik (Cardinal Points).
- Strum und Humanize lassen die Akkorde gespielt statt programmiert klingen.
- Drag-and-drop beschleunigt den Weg in die DAW.

---

## B. Vergleich mit FractalKeys (am Code geprüft)

### Chord Engine ↔ Seite AKKORDE

| Funktion (Chord Engine [Beleg]) | FractalKeys heute | Beleg im Code |
|---|---|---|
| Tonnetz, P/L/R mit einem Klick | **vorhanden** (Umschalter Quintenkreis/Tonnetz, Tasten P/L/R) | `src/ArpPages.h` (Akkord-Kreis/Tonnetz), `PluginEditor.cpp` `plrButtons` |
| Quintenkreis interaktiv | **vorhanden** | `ArpPages.h` |
| Skala/Tonart-Lock, Skalen-Pads | **vorhanden** | Skalen-Pads, Stufen und Funktion auf den Pads |
| Erweiterte/Septakkorde | **vorhanden** (Erweiterungen 7/9/maj7, ChordPlus) | `Muster.h` `Chord.ext`, `ChordPlus.h` |
| Alterierte Akkorde | **fehlt** (keine Alterationen wie ♭9/♯11; das Variations-Menü „Harmonisch / Mehr Spannung / Experimentell“ verändert ganze Folgen) | `ChordPlus.h` `altNames` |
| Verminderte/übermäßige Zyklen als Folgen-Erzeuger | **fehlt in AKKORDE**: Einzelakkorde vermindert/übermäßig ja; symmetrische Muster nur in KOSMOS (Coltrane-Dreieck, Messiaen-Modus) | `Muster.h`, `Chord.kind` |
| Mehrtaktige Folgen | **vorhanden** (Längen pro Akkord, Längen-Modi, Zufall, Muster) | `ChordPlus.h` `computeLens` |
| Automatisches Voice Leading | **vorhanden** als Voicing „Voice Leading streng (kleinste Bewegung)“; Bewertung `ChordScore::voiceLeading` (noch ungenutzt) | `ChordPlus.h`, `ChordScore.h` |
| Umkehrungen, Spread | **vorhanden** (Umkehrung, Offene Lage, Drop 2, Weit, `progSpread`) | `ChordFx.h`, `ChordPlus.h` |
| Quinte weglassen | **fehlt** | – |
| Step-Arpeggiator, Ping-Pong | **vorhanden**, umfangreicher (16 Richtungen inkl. Oktav-Pingpong, Fraktal, Euklid; Steps mit Länge, Velocity, Chance) | `Theory.h` `arpModeNames`, `StepArp.h` |
| Strum mit Beschleunigungskurve | **fehlt** (nur ein ARP-Bank-Muster „Gitarren-Strum“; geplant in `docs/AKKORDE-AUSBAU.md`) | `ArpBanks.h` |
| Humanize | **teilweise** (ARP-Werkzeug „Humanize“ variiert die Chance; Generatoren `Hum`; Velocity-Streuung) – kein Timing-Humanize für Akkorde | `PluginProcessor.cpp` |
| Drag-and-drop MIDI | **vorhanden** für die ganze Folge/ARP; **fehlt** für einen einzelnen Akkord | `MidiDragBox` |
| Voicing-Vorschau | **vorhanden** (Vorhören, Library-Vorschau) | `PreviewSynth.h` |
| Weiteres, das Chord Engine laut Seite nicht hat | Harmony Styles, Spannung pro Funktion, Smart Mutation, Orgelpunkt, Akkord-Ebene in KOSMOS, Bass folgt der Akkordfolge, Melodie über den Akkorden, LFO/Matrix auf Akkordparameter, Akkord-Library mit Favoriten | `HarmonyStyles.h`, `ChordLayer.h`, `Relations.h` |
| Formate | VST3 (Win/Mac) und AU; **kein AAX** | `CMakeLists.txt` |

**Zusammengefasst:** Die meisten Chord-Engine-Funktionen hat FractalKeys schon, oft breiter. Es **fehlen**:
- Strum mit Kurve,
- Timing-Humanize,
- Quinte weglassen,
- einzelnen Akkord ziehen,
- Folgen aus symmetrischen Zyklen,
- echte Alterationen,
- eine sichtbare Erklärung, *warum* ein Übergang weich ist (Grundlage `ChordScore.h` liegt bereit).

### BASSHOLE ↔ Bassline/Generator

FractalKeys erzeugt **MIDI** und keinen Bass-Klang. Der eingebaute `PreviewSynth` ist nur zum Vorhören. Klangfunktionen lassen sich deshalb nicht direkt vergleichen. Verglichen werden die **musikalischen Bedürfnisse** dahinter.

| Bedürfnis (BASSHOLE) | FractalKeys heute | Einordnung |
|---|---|---|
| Jede Bassnote schlägt gleich an (Phase/Attack) | MIDI-seitig: Kick-Platz frei (Rolling K-B-B-B), sample-genaue Note-Ons, volle Bassline-Velocity, feste Länge 0,925, Glide-Schutz über den Kick, Home/Base tonhöhenstabil. Die Phase selbst liegt beim Synth | **vorhanden** (MIDI-Teil) |
| Mehrere Klang-Ebenen (A/B, Sub, Transient) | Lead-Partner auf eigenem MIDI-Kanal (ZUSAMMENSPIEL); keine getrennten Bass-Ebenen (Sub/Body/Click) als eigene MIDI-Spuren | **teilweise** |
| A/B/C-Vergleich | Rückgängig/Wiederholen im Generator; A/B-Varianten nur in der versteckten Generator-Zentrale (`abNewVariation`); Pattern-Memory A–D geplant | **fehlt** im sichtbaren Generator |
| Prüftöne F1/G1/A1/C2 | Vorhören-Synth; Home/Base spielt immer die Pianoroll-Tonhöhe | **teilweise** |
| Multiband/Sättigung/Effektkette | – (MIDI-Plugin) | nicht unser Bereich |
| Kontrollierte Variation | Würfeln mit Stil, Bass-Dice „ähnlich/frei“, Fill-Charaktere, Glitch/Hitech-Rampe, Live-Entwicklung, Seeds, LFO/Matrix | **vorhanden**, aber ohne Vergleichs-Slots |

---

## C. Besonders wichtige Ansätze

**Chord Engine**
- **Neo-Riemann/Tonnetz:** bei uns vorhanden.
  - **[Idee]** Ketten wie PLP, LRL als Ein-Klick-„Wege“ durch das Tonnetz, mit Anzeige der Stimmführung in Halbtönen (`ChordScore::voiceLeading`).
  - **[Idee]** Ein Regler „Weg-Länge“ erzeugt daraus eine ganze Folge, reproduzierbar per Seed.
- **Transformationen/Übergänge:** **[Idee]** das Alternativen-Raster aus `docs/AKKORDE-AUSBAU.md`. Klick auf einen Akkord zeigt bewertete Ersatzakkorde mit Begründung („2 gemeinsame Töne · 3 HT Bewegung · Funktion D→T“).
- **Automatisches Voice Leading:**
  - Bei uns gibt es eine Voicing-Art und die Bewertung.
  - **[Idee]** ein sichtbarer **Voice-Leading-Lock**: Stimmen bleiben über die ganze Folge im selben Register, die Oberstimme bildet eine eigene kleine Melodie (Top-Note-Linie).
- **Folgen über mehrere Takte:** vorhanden.
- **Umkehrungen/Spread:** vorhanden. **[Idee]** „Quinte weglassen“ und „Grundton im Bass weglassen“ als Schalter (für Hitech-Pads, die den Bass nicht verschmieren).
- **Arp/Strum/Humanize:**
  - Arp ist bei uns stärker.
  - **[Idee]** Strum mit Kurve (beschleunigend/bremsend, auf/ab abwechselnd).
  - **[Idee]** Timing-Humanize mit Seed, damit es reproduzierbar ist und Live = Export bleibt.
- **Drag-and-drop:** vorhanden. **[Idee]** einzelner Akkord und „nur die Auswahl“ ziehen.

**BASSHOLE**
- **Phase/Attack:**
  - **[Deutung]** Für ein MIDI-Plugin heißt das: absolut gleiche Note-On-Zeitpunkte und Längen, keine Überlappung in den Kick-Platz, gleiche Velocity. Das erfüllt FractalKeys bereits (Regressionstests).
  - **[Idee]** Eine Prüffunktion „Bass-Check“ zeigt Abweichungen im Pattern an: Note auf dem Kick, ungleiche Länge oder Velocity, ungewollter Glide.
- **Mehrere Ebenen:** **[Idee]** „Bass-Ebenen“ als getrennte MIDI-Ausgänge (Kanäle): Sub (nur Grundton, lange Noten), Body (das Pattern), Click/Top (nur Anschläge). Jede Ebene geht an einen eigenen Synth in der DAW, alle aus demselben Pattern berechnet, also immer synchron.
- **Varianten vergleichen:** **[Idee]** sichtbare Slots A/B/C/D im Generator (= Pattern-Memory aus dem Master-Plan): Würfeln füllt einen Slot, Umschalten per Klick oder Automation, Kopieren zwischen Slots, Lock je Note gilt in allen Slots.
- **Multiband/modular:** nicht unser Bereich. **[Idee]** übertragen auf MIDI: eine **frei anordenbare MIDI-Verarbeitungskette** (Raster → Dichte → Glitch → Humanize → Velocity-Kurve) mit festen, getesteten Bausteinen.
- **Kontrollierte Variation:** siehe D.

---

## D. Eigenständige Ideen für FractalKeys

Das Ziel ist, Wahrscheinlichkeit, kontrollierte Variation, musikalische Intelligenz, Reproduzierbarkeit und freie Entscheidung zu verbinden.

1. **Varianten-Slots A–D mit Lock (Generator, Akkorde, Melody Engine).**
   - Würfeln füllt einen Slot mit Seed. Gesperrte Noten oder Akkorde bleiben in allen Slots gleich.
   - „Weiterentwickeln“ mutiert den Rest nur so stark wie eingestellt.
   - Du hörst, wählst und kombinierst. Das ist die interaktive Evolution aus der Open-Source-Recherche.
2. **Erklärte Wahrscheinlichkeit.**
   - Jede Zufallsentscheidung hat eine Bewertung (Skala, Akkordton, Stimmführung, Kick-Regel, Spannung), und die Wahl erfolgt gewichtet aus den besten Kandidaten.
   - Ein Regler „Mut“ verschiebt von „sicher“ zu „überraschend“.
   - Die Begründung ist sichtbar.
3. **Reproduzierbar über Plattformen.** Neue Zufallsfunktionen bekommen eine eigene, plattformfeste Umrechnung. So klingt ein Projekt in Cubase/Windows und Ableton/Mac gleich (Risiko siehe `docs/OPEN-SOURCE-RESEARCH.md`).
4. **Bass-Ebenen als MIDI-Ausgänge** (Sub/Body/Click), aus einem Pattern, synchron, mit eigener Velocity- und Längenlogik je Ebene. Standard aus.
5. **Bass-Check:** eine sichtbare Prüfung des Patterns auf Hitech/Psy-Regeln, als Anzeige ohne automatische Änderung.
6. **Harmonie-Wege:**
   - Tonnetz-Ketten und symmetrische Zyklen (vermindert/übermäßig, Coltrane-Wechsel) als Folgen-Generator in AKKORDE.
   - Alles mit Seed, Bewertung und Alternativen-Raster.
7. **Strum und Timing-Humanize** mit Kurve, Seed-basiert (Live = Export).
8. **Ein-Akkord-Export und Auswahl-Export** per Ziehen.
9. **Top-Note-Linie:** Die Oberstimme der Akkorde bildet eine Melodie und kann an die Melody Engine übergeben werden. Damit sind Akkorde und Melodie verbunden.

**Wettbewerbsvorteil von FractalKeys:** ein Instrument, das Bassline, Akkorde, Melodie (live und gesummt) und KOSMOS-Strukturen aus **einem gemeinsamen harmonischen Kontext** erzeugt, reproduzierbar und mit Psy/Hitech-Regeln. Die beiden Vergleichsprodukte decken jeweils nur einen Teil ab: Chord Engine die Akkorde, BASSHOLE den Bass-Klang.

---

## E. Einordnung in die Roadmap (Projektbericht 9.12.)

| Idee | passt zu | Voraussetzung |
|---|---|---|
| Varianten-Slots A–D mit Lock | Roadmap #12 (Varianten-Mechanismus) | Phrase-Format #10 |
| Erklärte Wahrscheinlichkeit, Mut-Regler | Melody Engine Stufe 1 (#8), Akkord-Alternativen-Raster | `ChordScore.h` (vorhanden) |
| Plattformfester Zufall | Stabilisierung | Messung REGDUMP Windows |
| Bass-Ebenen, Bass-Check | Generator (neu, Standard aus) | Freigabe |
| Tonnetz-Wege, symmetrische Zyklen, Strum, Humanize, Quinte weglassen, Ein-Akkord-Export | Akkord-Ausbau (`docs/AKKORDE-AUSBAU.md`) | Trans-Gate-Fehler zuerst |
| Top-Note-Linie → Melody Engine | Melody Engine Stufe 2 | Phrase-Format |

---

## F. Checkliste für deinen Praxistest

**Chord Engine**
1. Tonnetz: Wie viele Klicks bis zu einer „filmischen“ 4-Akkord-Folge? Sieht man, *warum* ein Wechsel glatt ist?
2. P/L/R: Bleibt das Voicing beim Klicken liegen, oder springt es? Merkt man die automatische Stimmführung über 8 Akkorde?
3. Cardinal Points: Klingt es nutzbar dunkel oder zufällig? Gibt es Regler für die Stärke?
4. Voice-Leading-Lock: Bleibt die Oberstimme ruhig? Kann man eine Stimme festhalten?
5. Strum-Kurve und Humanize: Klingt der Export gleich wie die Wiedergabe? Ist es bei jedem Abspielen gleich (Seed) oder jedes Mal anders?
6. Drag-and-drop: Was genau kommt an? Einzelner Akkord, ganze Folge, Arp, Strum? Stimmen Längen und Velocity?
7. Cubase als MIDI-Effekt: Wie wird es eingebunden, und wie fühlt sich der Arbeitsablauf an?

**BASSHOLE**
1. PRESERVE an/aus bei einer Rolling Bassline: hörst du den Unterschied im Anschlag? Bei welchem Tempo am deutlichsten?
2. Phase Anchor 1/4 bis 1/64: Was ändert sich hörbar?
3. A/B/C: Wie schnell ist der Vergleich, was wird verglichen (alles oder Teile), gibt es Morphing?
4. Prüftöne F1/G1/A1/C2: hilfreich? Welche Tonart nutzt du am meisten?
5. Gibt es Presets, Zufall oder Variation? (Laut Seite nicht beschrieben.)
6. Wie verhält es sich mit FractalKeys davor: Rolling-Preset Hi-Tech 1, Home/Base an, verschiedene Grundtöne. Bleibt jeder Anschlag gleich?

Notiere zusätzlich, was dich überrascht oder gestört hat, und was du in FractalKeys sofort haben möchtest.
