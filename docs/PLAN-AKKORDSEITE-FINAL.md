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
