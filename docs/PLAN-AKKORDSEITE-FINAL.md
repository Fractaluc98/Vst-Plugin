# Plan: Akkordseite abschließen und Instrumente laden (Fassung 3, 11.12.2026)

**Status: nur Plan.** Lucas und Claude gehen ihn gemeinsam durch. Gebaut wird erst nach „los“.

## Ziel
- **Eine einzige Akkordseite** im Stil der jetzigen einfachen Seite. Die Experte-Ansicht als eigene, andere Optik verschwindet.
- Ihre Funktionen bleiben alle erhalten. Sie ziehen in **Fenster, die man bei Bedarf öffnet** (wie bei Scaler „Colors“ und „Motions“).
- Danach gilt die Akkordseite als **abgeschlossen**, damit wieder Zeit für den Rest des Plugins bleibt.
- Dazu kommt: **Instrumente im Plugin laden** (VST3), wie Scaler „Sounds“.

## Teil 1: Wohin die Experte-Funktionen ziehen (nichts fällt weg)

| Heute auf der Experte-Seite | Neu |
|---|---|
| Pads der Tonart, RANDOM, MUTATE, ‹ › | ② (Pads gibt es schon); RANDOM/MUTATE = „4 NEUE IDEEN“/„VARIIEREN“ in ① |
| FAV +, FAVORITEN, STIMMUNG, LIBRARY, VARIATION | ① Knopf „BIBLIOTHEK“ öffnet ein Fenster mit Favoriten, Stimmungen, Library, Variation |
| P / L / R (Verwandeln) | Rechtsklick auf einen Akkord → „Verwandeln (P/L/R)“ |
| Letzten löschen, Leeren | ③ Leiste: „Leeren“ (Löschen gibt es per X) |
| Überraschung, Farbig, Mut | werden zur **Explore-Karte** in ② (siehe Teil 2) |
| Auto-Wechsel, alle | „Wechsel“ unten (gibt es schon) |
| Akkord-Längen (Modus, Raster, Min/Max, Zufall, Neue Längen) | Fenster „LÄNGEN“ neben „Akkordlänge (alle)“ |
| Harmonie & Stil | Fenster „HARMONIE & STIL“ in ③ |
| Quintenkreis, Tonnetz | Reiter in ② (siehe Teil 2) |
| Tasten-Akkord (Akkord, Lage, Bass dazu, Stimmführung, Umkehrung) | Fenster „TASTEN-AKKORD“ in der Leiste „So wird gespielt“ |
| Wiedergabe (Eigene Noten hören, Stärke), Voicing + Spread | Leiste „So wird gespielt“ (Voicing und Kosmos sind schon da) |
| Kreativ (Spannung, Evolution, Chaos, Harmonische Reise, Fraktal, Transformieren) | Fenster „KREATIV“ in ③ |
| Varianten A–D | werden die **Abschnitte** (Teil 2) |
| MIDI-Clip ziehen | in ③ (gibt es schon) |

### Entscheidung Lucas (11.12.)
- Die Experte-Ansicht darf verschwinden. Umziehen sollen nur Funktionen, die musikalisch Sinn machen.
- Die Tabelle oben wird deshalb verkleinert.

**Vorschlag, was umzieht:**
- Bibliothek/Favoriten, P/L/R (Rechtsklick), Quintenkreis (Reiter in ②)
- Abwechslung der Längen, Evolution und Chaos (ein Fenster „LEBENDIG“), Varianten A–D als Abschnitte
- Voicing und Spread, Übergänge

**Vorschlag, was nur von der Oberfläche verschwindet:**
- Tonnetz, Fraktal, Transformieren, Harmonische Reise
- Längen-Feineinstellungen (Modus, Raster, Min/Max), die Regler Überraschung/Farbig (ersetzt durch Explore-Karte und Mut)
- Das Feld Tasten-Akkord auf dieser Seite

Die Parameter bleiben im Hintergrund erhalten. Alte Projekte und Presets klingen deshalb gleich.

## Teil 2: Neue Mechaniken nach Scaler-Vorbild

1. **② mit Reitern:**
   - **Tonart:** die Pads wie jetzt.
   - **Explore-Karte:** Akkorde als Punkte, links dunkel, rechts hell, außen mutig, in der Mitte die Tonika. Klick = anhören, ziehen = in die Folge. Ersetzt die drei Regler durch etwas, das man sieht und hört.
   - **Quintenkreis** und **Tonnetz**: von der Experte-Seite hierher.
2. **Abschnitte A–D (wie Scaler „Scenes“):**
   - Jeder Abschnitt hat eine eigene Folge (bisher „Varianten A–D“).
   - Darüber steht eine Arrangement-Zeile, z. B. A A B A, für lange Parts bis 64 Takte.
   - Der MIDI-Clip enthält das ganze Arrangement.
3. **Rhythmus-Fenster (wie „Motions“):**
   - Kategorien links, Liste mit Notenbild rechts.
   - **Gedrückt halten = mit deiner Folge vorhören.**
   - Der Mini-Wähler mit ‹ › bleibt.
4. **Bass folgt:** Die Wahl „Bass: aus / Orgelpunkt / Grundton folgt / Bass-Linie“ läuft live und im Clip, mit den vorhandenen Orgelpunkt-Regeln.
5. **Piano Roll mit Einzelnoten:**
   - Die Folge bekommt ein eigenes Notenmodell. Geänderte Töne werden markiert („von Hand“), „Zurücksetzen“ holt die Akkord-Töne zurück (wie Scaler „Re-attach“).
   - Größter Brocken in Teil 2.
6. **Einführung:** Beim ersten Öffnen erscheinen 4 kurze Hinweise (①②③ und das Ziehen in die DAW).

## Teil 3: Instrumente im Plugin laden

FractalKeys ist bereits ein Instrument mit Stereo-Ausgang. Ein geladenes Instrument kann also direkt in derselben Cubase-Spur klingen, ohne MIDI-Routing.

- **Stufe 1:**
  - „INSTRUMENT ▾“ oben: Ordner scannen (VST3, Windows zuerst) und ein Instrument laden, z. B. Serum.
  - FractalKeys schickt seine Noten hinein, der Klang kommt aus FractalKeys heraus.
  - Das Fenster des Instruments lässt sich öffnen. Sein Klang wird mit dem Projekt gespeichert.
  - „Kein Instrument“ = wie heute (MIDI raus und Vorhören).
- **Stufe 2:**
  - Browser wie Scaler mit Favoriten, Hersteller und Suche.
  - Der Scan läuft im Hintergrund, Instrumente, die abstürzen, kommen auf eine Sperrliste.
- **Risiken:**
  - Stürzt ein geladenes Instrument ab, kann Cubase mit abstürzen. Das gilt bei jedem Host-Plugin, auch bei Scaler.
  - Der erste Scan dauert.
  - Der Mac kommt später, über `main`.

## Reihenfolge (je ein Windows-Build mit Testliste)
1. **Eine Seite:** Experte-Ansicht weg, Funktionen in Fenster (Teil 1). Danach gibt es keine zwei Optiken mehr.
2. **② mit Reitern** inkl. Explore-Karte, Quintenkreis und Tonnetz.
3. **Instrumente laden, Stufe 1.**
4. **Rhythmus-Fenster mit Vorhören** und „Bass folgt“.
5. **Abschnitte A–D und Arrangement.**
6. **Piano Roll mit Einzelnoten.**
7. **Instrumente Stufe 2** und Einführung.

Danach ist die Akkordseite fertig. Weiter geht es mit anderen Teilen des Plugins.

## Offene Entscheidungen für Lucas
- Darf die Experte-Ansicht als eigene Seite verschwinden, wenn alle Funktionen in die Fenster umziehen?
- Sollen die Instrumente früher kommen, zum Beispiel an Stelle 1?
- Gibt es auf der Experte-Seite etwas, das du nie benutzt und das ganz weg darf?

## Stand der Umsetzung (11.12.2026, ein Durchgang auf „los“)
- **Eine Seite:** Die Experte-Ansicht ist abgeschaltet (`chordExpert` immer aus).
  - BIBLIOTHEK ▾ in ① öffnet Bibliothek, Favoriten (öffnen und speichern), Stimmung, Variationen und „Ganze Folge verwandeln“. Das sind dieselben Editor-Funktionen wie bisher, über `onMenu` mit einem Anker.
  - P/L/R stehen im Rechtsklick, LEEREN in ③, Bass als Auswahl „Bass“ (`progPedal`) in „So wird gespielt“.
- **② Reiter:** TONART (Karten), EXPLORE (Karte dunkel→hell × sicher/farbig/mutig, Farbe nach fremden Tönen) und QUINTENKREIS (`ChordWheel`). Explore und Quintenkreis nutzen den Platz von ①.
- **Instrumente:** `src/InstrumentHost.h`, Knopf „INSTRUMENT ▾“ in der Kopfzeile.
  - Ein VST3-Scan läuft beim ersten Klick, gefundene Instrumente gibt es als Favoriten (♥), nach Hersteller und von A bis Z.
  - Nach dem Laden öffnet sich das Fenster des Instruments. Die Noten von FractalKeys gehen hinein, der Klang kommt aus der Spur. Der Zustand wird im Projekt gespeichert (`hostDesc`/`hostState`).
  - CMake: `JUCE_PLUGINHOST_VST3=1`.
- **Rhythmus-Fenster:** Ein Klick auf den Rhythmus-Namen öffnet es, Stile links. Klick wählt, gedrückt halten spielt ihn mit den ersten Akkorden vor (`gsAudition`).
- **Abschnitte A–D:** gespeichert in `progVar0..3`, ein Wechsel geht auch live. Die Arrangement-Zeile ist `chordArr`, z. B. „A A B A“. Der MIDI-Clip enthält das ganze Arrangement (max. 16 Akkorde).
- **Piano Roll mit Einzelnoten:**
  - `Chord.notes`/`nNotes` (bis 8 Töne), gespeichert als `pack:60.64.67`; alte Versionen lesen nur die Zahl. Live, Export und ARP verwenden sie.
  - Klick auf ein leeres Feld setzt einen Ton, ein Klick auf einen Ton entfernt ihn, Ziehen verschiebt ihn. Eigene Töne sind gelb, „Eigene Töne zurücksetzen“ steht im Rechtsklick.
- **Einführung:** Beim ersten Öffnen erscheinen 4 Hinweise (`chordIntroSeen`).
- **Geprüft:**
  - Lokal unter Linux gebaut, die Ansichten per Snapshot angesehen, alle MIDI-Tests bestanden.
  - Das Laden eines echten Instruments ist nicht geprüft, weil hier keine VST3-Instrumente installiert sind. Erst unter Windows.

## Liste für die nächste Runde (gesammelt, noch nicht gebaut)
- **Velocity:** Standard ist bei allen Noten (Bassline, Lead, Akkorde, Arps, MIDI-Clips) Velocity 100, wie in Cubase.
  - Optional lässt sich Groove/Zufall zuschalten, dann kommt die Dynamik wie bisher zurück.
  - Ausdrücklich gewünscht: Auch geladene Bassline-Presets spielen automatisch mit 100.
  - Umsetzung zentral am Velocity-Ausgang (live und `masterVelocity` für Exporte). Damit kommt auch alles aus den Bassline-Presets mit 100 heraus, ohne die Preset-Daten anzufassen.
- **Akkordseite:** Lucas ist noch nicht zufrieden (nicht so übersichtlich wie Scaler 3). Nächster Schritt: Screenshot der Seite, Bereich für Bereich durchgehen, Störpunkte sammeln.
- **Werks-Presets mit gemeinfreien Melodien** (Kategorien Lead und Schnelle Melodie, z. B. Ode an die Freude, Alle meine Entchen, Eine kleine Nachtmusik; Abschnitt „Werks-Presets (gemeinfreie Melodien)“ in der Preset-Liste, `factoryMelodies()`) verschwinden aus der Liste.
  - Bassline-Presets und eigene Presets bleiben.
  - Die Daten bleiben im Code, damit nichts anderes bricht; nur die Liste zeigt sie nicht mehr.
- **Variationen im Clip** (Generator-Seite, `expEvolve`) überzeugen nicht: Man sieht orange Noten, hört sie aber nicht, weil sie nur im exportierten Clip ab der 2. Wiederholung gelten. Live gibt es den getrennten Schalter `liveEvolve`. Lucas überlässt Claude die Lösung.
  - Geplante Lösung: **ein** Schalter „VARIATIONEN“ für live und Clip gleich. Was orange markiert ist, ist live zu hören, in der Wiederholung, in der es auch im Clip kommt.
  - Die Markierung zeigt, in welcher Wiederholung eine Variante kommt (z. B. „2“, „3“). Die Wiederholung, die gerade klingt, leuchtet.
  - Aus = Clip und live spielen genau die Pianoroll.
- **Seite MELODIE spielt nicht selbst:** Heute korrigiert sie nur, was man spielt: Jede Taste wird einzeln in die Skala übersetzt (z. B. C2 → A2 bei Grundton A), so war es ursprünglich gedacht. Lucas sagt, das bringt ihn nicht weiter. Die Seite soll automatisch eine Melodie spielen, die Korrektur bleibt als Option.
  - **Taste halten:** FractalKeys spielt selbst eine passende Melodie-Phrase im Takt, in Tonart und Skala, passend zur Akkordfolge. Die Taste bestimmt die Lage, mehrere Tasten erzeugen eine Variation, Loslassen beendet.
  - **Melodie spielen:** FractalKeys spielt eine Melodie dazu bzw. darauf aufbauend (Ausbau der bestehenden Eingabe-Modi Interpretation/Kombination).
  - Die bisherigen Eingabe-Modi bleiben wählbar.
- **Akkordseite auf 3 Seiten (wie Scaler 3):** Statt einer vollen Seite gibt es drei Reiter oben in der Akkordseite. Jede Seite hat genau eine Aufgabe.
  1. **FINDEN:** Bereich A (Ideen nach Genre, Bibliothek, Favoriten, Stimmung) und Bereich B (Akkorde der Tonart mit Voicing-Menü, Explore, Quintenkreis) oben. Unten die Folge-Leiste (wie Scaler „Main Track“) zum Hineinziehen, mit Klaviatur.
  2. **ARRANGIEREN:** Abschnitte A–D, Arrangement bis 64 Takte, große Piano Roll mit Einzelnoten und Längen, MIDI-Clip ziehen.
  3. **SPIELWEISE:** Rhythmus-Browser mit Vorhören (wie „Motions“), Bass, Übergänge, Akkordlänge/Abwechslung, Wechsel, Voicing-Kosmos, Lebendig.
  - Die Folge-Leiste mit Klaviatur ist auf allen drei Seiten unten gleich, damit man nie den Überblick verliert.
  - Vorbild aus dem Scaler-Tutorial: Skala wählen → 7 Akkorde der Tonart → Voicing-Menü (7, 9, vollere Lagen) für alle auf einmal → in die Spur ziehen; wer es eilig hat, nimmt fertige Folgen (Bibliothek).

## Plan Fassung 4 – Ausrichtung der Akkord-Sektion (11.12.2026 abends)
**Ziel (Lucas):** übersichtlich und professionell wie Scaler 3, aber für **Hitech und Psytrance**, keine Klavierstücke.
- Man lässt sich für ein paar coole Chords inspirieren.
- Tension und Release lassen sich bauen.
- Man kann auch mal Reggae- oder andere Akkorde im Hintergrund als Melodie oder Atmosphäre einspielen.

- **3 Seiten:**
  - FINDEN (Ideen + Akkorde der Tonart/Explore/Quintenkreis, Voicing-Menü)
  - ARRANGIEREN (Abschnitte A–D, Arrangement, Piano Roll)
  - SPIELWEISE (Motions-Browser)
  - Die Folge-Leiste mit Klaviatur ist überall unten.
- **Motions-Browser:**
  - Kategorien: Rhythmen/Gate, Arpeggios, Strumming, Passagen, Akkorde+Melodie, nur Melodie, Bass, **Atmosphäre** (lange, leise Flächen im Hintergrund), **Offbeat/Reggae** (Skank-Akkorde auf der Zwei und Vier als Hintergrund-Ebene).
  - Gedrückt halten = Vorhören, ♥, Suche.
  - **🎲 Zufall** aus dem ganzen Plugin-Wissen (optional innerhalb einer Kategorie).
- **Tension & Release:**
  - Ein Regler/Schalter in FINDEN, der Folgen bewusst Spannung aufbauen lässt (Dominante, verminderte, sus, phrygisch bII) und am Abschnittsende auflöst.
  - Im Arrangement z. B. A = ruhig, B = Spannung, Rückkehr = Auflösung.
- **Mischpult: nicht** (passt nicht zu FractalKeys, die Mischung bleibt in Cubase).
- **Instrumente laden (Serum, Kontakt, VCV Rack …):** ist seit `ca0fe15` gebaut, noch von Lucas in Cubase zu testen.
- Weitere Punkte der Liste: Velocity 100 als Standard (auch Bassline-Presets), Werks-Melodie-Presets ausblenden, Variationen live+Clip zusammenlegen, Seite MELODIE spielt automatisch.
- **Nachtrag:** Lucas meint, es braucht vielleicht nur 1–2 Seiten statt 3, Claude entscheidet. **Entscheidung: 2 Seiten.**
  1. **FOLGE:** Finden und Bauen wie Scalers Browse-Seite (A Ideen/Bibliothek · B Tonart/Explore/Quintenkreis · C deine Folge mit Abschnitten).
  2. **SPIELEN:** Motions-Browser mit Würfel, Bass, Tension & Release, Piano Roll/Arrangement und **Voicing-Kosmos (bleibt, Lucas findet ihn cool, bekommt mehr Platz)**.
  - Unten auf beiden Seiten: Folge-Leiste mit Klaviatur und MIDI-Clip.
- **Voicing-Kosmos mit Knöpfen zurück:** Die früheren Regler der Experte-Seite kommen direkt neben den Kosmos.
  - Bei normalem Voicing: **Spread** (`progSpread`).
  - Bei Voicing „Intelligent“: **Farbe, Breite, Glätte** (`progVColor`, `progVWidth`, `progVSmooth`).
  - Wie bisher wird je nach Voicing automatisch umgeschaltet. Der Kosmos zeigt die Änderung sofort.

## Stand der Umsetzung (11.12., Runde „los“)

- Velocity fest 100 (Schalter „Fest 100“ oben, Standard an): Live-Ausgabe, Clips, Bassline-Presets. Aus = Groove/Dynamik wie bisher.
- Werk-Presets mit Volksmelodien (Lead / Schnelle Melodie) ausgeblendet; Bassline- und eigene Presets unverändert.
- VARIATIONEN: ein Schalter für live und Clip; Live spielt jetzt die gleichen Varianten wie der Clip (orange Noten hörbar), Marker zeigen die Wiederholung.
- MELODIE: Leiste „AUTO-MELODIE: TASTE HALTEN = SPIELT“ + „NEUE MELODIE“; Tastenoktave C2–B3 neutral (C2 spielt nicht mehr A2).
- Akkordseite auf 2 Seiten: ① FOLGE (Ideen, Tonart/Explore/Quintenkreis, Deine Folge) und ② SPIELEN (Motions-Browser mit 9 Kategorien, Favoriten, Zufall, Voicing-Kosmos mit Reglern, Bass, Übergänge, Abwechslung/Spannung/Entwicklung/Chaos).
- Neue Rhythmen: Reggae-Skank, Skank doppelt, Atmosphäre (lange Fläche).
- Tests: alle MIDI-Tests bestanden (lokal), dazu 2 neue Tests „Velocity fest 100“ (Bassline- und Akkord-Clip).
- Offen: Vorhören von Melodie-Motions nur über den Rhythmus angenähert; Instrument laden auf Windows noch ungetestet.

## Liste Runde 11.12. abends (freigegeben mit „los“, umgesetzt – siehe unten)

1. Fehler: Clip mit langer Note startet → Akkorde setzen erst ab dem nächsten Takt ein. Sollen sofort mit der Note starten.
2. Neue Motion „Frage & Antwort“ (Seite SPIELEN): wenige Akkord-Stabs im Loop, dazwischen Stille, die Akkorde antworten einander; Loop-Länge aus Cubase, Würfel verteilt neu, Regler „Dichte“ (2 … 6 Stabs).
3. Vorhören einer Melodie-Motion spielt die echte Melodie über die eigene Folge (nicht nur Rhythmus).
4. Seite FOLGE: kleines Feld neben der Folge zeigt die aktive Spielweise; Klick springt zu SPIELEN.
5. BIBLIOTHEK: Klick öffnet direkt das Fenster; Fenster verschiebbar; nach „Laden“ schließt es.
6. Bibliothek füllen: mehrere Folgen pro Kategorie (Psy, Hitech, Darkpsy, Arpeggios, Motive, Experimental …) plus Genre-Ordner (Reggae, Jazz, Techno, Trance, Pop, Rock). Nur eigene, regelbasiert erzeugte Folgen.
7. Würfel neben „Was passt als Nächstes?“: wählt meist aus sicher/farbig, selten mutig, hängt an die Folge.
8. Grenze 16 Akkorde anheben, damit ein Arrangement bis 64 Takte komplett in den Clip passt.
9. Alle Ein/Aus-Schalter im ganzen Plugin als Schiebeschalter im Apple-Stil (u. a. Orgelpunkt, Variationen Generator-Seite, ARP).
10. Regler „Dunkelheit“ → „Mood“, „Mut“ → englischer Name (Vorschlag „Tension“, Namenskonflikt mit „Spannung“ auf SPIELEN klären).
11. Piano Roll: Zeichnen nur mit Stift-Knopf; ohne Stift Akkorde anklicken/auswählen, kein versehentliches Zeichnen; einzelne Akkorde stumm schalten; Bedienung wie Key-Editor (Raster bis 1/16, Rand ziehen = Länge, Doppelklick löscht, Mausrad-Zoom).
12. Pausen-Blöcke (leere Platzhalter) in der Folge.
13. Großer Würfel oben: würfelt alles (Folge, Länge, Spielweise, Voicing) mit Zurück.
14. Undo/Redo überall, wo sinnvoll.
15. DIALOG „Gegenstimmen live“: rein visuelle Animation (fliegende Noten/Grain Cloud, fraktale Muster, Stil wie die fliegenden Würfel), reagiert aufs Spiel; keine Klang-/Funktionsänderung.

Für später gemerkt: Melodie-Ideen-Karten als Startpunkte für die Auto-Melodie (oder Ideen-Ansicht ganz weg).

## Stand der Umsetzung (11.12. abends)

1. Akkord-Start: Start wird auf das 16tel gelegt, auf dem die Note liegt (knapp daneben = dieses 16tel, sonst das nächste). Vorher wurde abgerundet und der erste Akkord blieb bis zum nächsten Akkord stumm. Test: Note 20 Samples vor dem Takt, Start mitten im Takt.
2. Motion-Kategorie „Frage & Antwort“ (3 Motions, neuer Rhythmus „Einzelner Stab“): verteilt 2–6 Akkorde der eigenen Folge über den DAW-Loop (Cycle; ohne Loop 8 Takte), Rest = Pausen-Blöcke. Regler „Dichte“, „🎲 NEU VERTEILEN“.
3. Vorhören einer Melodie-Motion spielt die echte Melodie (gleicher Algorithmus wie live) über die ersten zwei Akkorde.
4. Seite FOLGE: Feld „▶ Spielweise: …“ in der Arrangement-Zeile, Klick = Seite SPIELEN.
5. BIBLIOTHEK öffnet direkt das Fenster (▾ daneben = Favoriten/Stimmung/Variationen/Verwandeln), Fenster an der Titelzeile verschiebbar, LADEN/Doppelklick schließt es.
6. Bibliothek: 70+ neue eigene Akkordfolgen (u. a. Hi-Tech/Darkpsy, Forest, Progressive, Techno, Melodic Techno, Trance, Reggae, Jazz, Pop, Rock) und 29 Melodien (Psy, Hi-Tech, Arpeggios, Motive, Experimental …); Genre-Liste zeigt nur Ordner mit Einträgen. Datei core/ChordLibraryGen.h.
7. 🎲 neben „Was passt als Nächstes?“ (45 % sicher, 45 % farbig, 10 % mutig).
8. Folge: bis 32 Akkorde pro Abschnitt, Clip/Arrangement bis 64 Akkorde (maxProg 64, HarmonyContext 64).
9. Alle Ein/Aus-Schalter als Apple-Schalter (ToggleButtons in beiden LookAndFeels, ARP-Schalter unten, ARP/STIMMEN/DIALOG-Power, MOTION AN).
10. Regler heißen Mood / Surprise / Tension.
11. Piano Roll: „✎ STIFT“ (nur dann wird gezeichnet), ohne Stift Akkord anklicken = auswählen (gelb), „STUMM“ macht ihn zur Pause. Offen: Noten mit eigener Länge/Rhythmus im 16tel-Raster (das Modell kennt pro Akkord nur Tonhöhen).
12. Pausen-Blöcke (Chord.rest, Bit 19 im gespeicherten Wert): Rechtsklick „Stumm schalten“/„Pause danach einfügen“, „+“-Menü „Pause“. Live und Clip still.
13. „🎲 ALLES WÜRFELN“ oben (Folge, Länge, Motion, Voicing) mit ↶ ↷.
14. Rückgängig/Wiederholen der Akkordseite merkt jetzt Folge + Spielweise (Motion, Voicing, Längen, Regler). Generator hatte schon ↶ ↷.
15. DIALOG „Gegenstimme live“: Fraktal-Mandala + fliegende Noten/Körner/Würfel (nur Anzeige).

Tests: alle MIDI-Tests bestanden, neu: Akkord-Start (3), Pause (3), 40 Akkorde, Frage-&-Antwort-Stab, Bibliothek ohne leere Genres. Voicing-Test zählt jetzt ab dem ersten (jetzt hörbaren) Akkord.
REGDUMP: Akkord-Zeilen ändern sich (erster Akkord klingt jetzt), Referenz war schon seit der letzten Runde nicht mehr aktuell.

## JAM (12.12. nachts, Ideen aus Rhythmizer 5 / R-Konnekt / RK-Cell – eigene Umsetzung)

Freigegeben per Sprache („bau das bitte heute über Nacht ein … auf die jeweils richtige Seite“). Alles startet aus = Ausgabe exakt wie vorher.
- Untere Leiste (gilt für alle Seiten): „JAM“ öffnet das JAM-Fenster (verschiebbar), daneben Schnell-Schalter „LOOP“.
- MIDI-JAM: LOOP festhalten (½/1/2/4 Takte, wiederholt die zuletzt gespielte Ausgabe), MIDI-Glitch (Ratschen im 16tel-Raster, viel = Triolen/64tel), Scatter (bis 40 ms später), Tonsprünge (Oktave / Oktave+Quinte / Quinte).
- CC-ZUFALL → Synth: CC 74/71/1/11/16–19, Tempo 1/4…1/32, Stärke, Mitte, Gleiten.
- INSTRUMENT-JAM (Klang aus dem Plugin: geladenes Instrument / Vorhören): Audio-Glitch (Stutter, viel = halbe/doppelte Tonhöhe), Pan-Jitter.
- MAKROS → Instrument: 4 automatisierbare Regler, Ziel = beliebiger Parameter des geladenen Instruments (Liste in 40er-Blöcken).
- Generator-Seite: „✂ SLICE“ = Muster an den Noten zerschneiden und neu ordnen (gesperrte Steps bleiben, ↶ = zurück).
- Kombi-Presets: eigene Presets speichern das geladene Instrument samt Einstellungen schon immer mit; jetzt sichtbar („♪ Serum“ in der Preset-Liste, Meldung beim Speichern).
- Code: src/JamEngine.h (MIDI + Audio), src/JamPanel.h (Fenster), Parameter jam* am Ende der Parameterliste, InstrumentHost: Makros.
- Tests: --jam (8 Tests), in --midi enthalten, alle bestanden.
- Offen: Werks-Kombi-Presets für Serum/Diva/Pigments können wir nicht mitliefern (keine Synth-Presets vorhanden); MIDI-Glitch wirkt auf Noten, die schon zu Blockbeginn klingen.
