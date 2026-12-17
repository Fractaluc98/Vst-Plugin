# MUSICAL-QUALITY-REPORT – musikalische Prüfung

Stand 17.12.2026, Zweig `dev/professional`.

**Wichtig vorab:** Hier hat niemand zugehört. Alle Aussagen stammen aus Notenlisten und Messwerten (`FractalKeysSnapshot --metrics`, `--arpprobe`, eigene Auswertungen der Kern-Bibliothek). Ob etwas „cool“ klingt, kann nur der Hörtest in Cubase zeigen.

## 1. Messwerte der sichtbaren Module (Tonart F# Phrygisch, 140 BPM)

| Konfiguration | Noten | in der Skala | verschiedene Taktmuster | Veränderung Takt zu Takt | Unterschied zwischen 5× Würfeln | gleiche Einstellung = gleiches Ergebnis |
|---|---|---|---|---|---|---|
| Generator Lead | 129 | 100 % | 0,44 | 0,55 | 0,44 | ja |
| Generator Bassline | 192 | 100 % | 0,44 | 0,73 | 0,79 | ja |
| Generator Schnelle Melodie | 129 | 100 % | 0,44 | 0,55 | 0,80 | ja |
| Akkorde (Block) | 192 | 83 % * | 0,31 | 0,96 | – | ja |
| Akkorde + ARP **vorher** | 257 | **59 %** | 0,44 | 0,94 | – | ja |
| Akkorde + ARP **nachher** | 257 | 83 % * | 0,44 | 0,99 | – | ja |

\* Die Test-Folge enthält absichtlich einen leiterfremden Dur-Akkord (C#-Dur als Dominante). Mit einer rein leitereigenen Folge (F#m–G–A–Bm): Block 100 %, ARP vorher 59 %, nachher 100 %.

## 2. Was verbessert wurde

### ARP spielt wieder die Akkorde (BUGFIX-REPORT B3)
Vorher: `A1 D2 G2 C2 F2 A#1 D#2 G#2 C#2 F#2 B1 E2 …` – eine Quarten-Kette durch alle zwölf Töne, egal welcher Akkord lief und welche Richtung eingestellt war. Nachher: `A1 C#2 F#2 A1 C#2 F#2 …` (F#m), mit Richtung und Oktaven wie eingestellt. Das ist die hörbar größte musikalische Korrektur dieser Runde.

### Voicing „Intelligent“ und „Voice Leading streng“ unter Windows (B1)
Farbe hell/dunkel verschiebt die Lage jetzt auch unter Windows um rund 20 Halbtöne (Mitte 49,8 gegen 69,8), Stimmbewegung nicht größer als beim Standard.

### Reggae-Skank bei kurzen Akkorden (B5)
War bei 1-Beat-Akkorden stumm.

### Seite GEOMETRIE (vom 17.12. nachmittags, hier mitgeprüft)
Formen auf dem Kreis ergeben die gleichmäßigste Verteilung der Schläge (nur zwei verschiedene Abstände). Mit Schwerkraft 1 liegen die Töne im Mittel 2,7 Stufen vom Grundton, mit Schwerkraft 0 bei 6,8 – der Regler tut also, was er sagt. Kick-Regel in allen 16 × 6 × 6 × 3 × 3 geprüften Kombinationen eingehalten.

## 3. Akkord-Ideen nach Genre (100 Ideen je Zeile: 25 Würfe × 4 Karten)

| Genre | F# Phrygisch: in der Skala | A Moll | C Dur | schon gesehene Folge (F# Phrygisch) |
|---|---|---|---|---|
| Psytrance | 95 % | 94 % | **59 %** | 35 % |
| Hitech | 95 % | 98 % | **72 %** | 59 % |
| Darkpsy | 89 % | 86 % | **60 %** | 31 % |
| Progressive | 94 % | 99 % | **58 %** | 44 % |
| Techno | 94 % | 99 % | 98 % | 75 % |
| Trance | 94 % | 100 % | 99 % | 80 % |
| Pop | 96 % | 100 % | 99 % | 73 % |
| Rock | 95 % | 99 % | 98 % | 73 % |
| Reggae | 95 % | 99 % | 99 % | 70 % |
| Jazz | 93 % | 96 % | 89 % | 59 % |

Alle Ideen beginnen auf der Tonika. Mittlere Stimmbewegung 2,3–3,8 Halbtöne pro Akkordwechsel (ruhig).

**Zwei offene musikalische Befunde (nicht geändert):**

1. **Psy-Genres in Dur-Tonarten:** Psytrance, Hitech, Darkpsy und Progressive arbeiten mit einem festen Moll-Vokabular (i, bII, bVII …). In C-Dur liegen deshalb nur 58–72 % der Töne in der Skala. Für Psy in Moll/Phrygisch ist das richtig, in Dur klingt es nach Tonartwechsel. Vorschlag: in Dur-Tonarten leiterfremde Akkorde deutlich abwerten.
2. **Wenig Abwechslung bei den Statistik-Genres:** Bei Techno, Trance, Pop, Rock und Reggae sind 70–84 % der gewürfelten Folgen schon einmal gekommen – nach wenigen Klicks auf „4 NEUE IDEEN“ wiederholt es sich (Standard-Einstellung Surprise 0,3). Das Vokabular dieser Genres ist klein; der Regler Surprise hilft, aber die Grundmenge bleibt schmal.

Beides habe ich ohne Hörtest nicht angefasst: Die Gewichte sind von Hand abgestimmt, eine blinde Änderung kann die guten Fälle verschlechtern.

## 4. Bewertungssysteme: werden sie benutzt?

- `ChordScore` (Funktion, Stimmführung, Spannung, Skalen-Treue): **ja** – steuert „Was passt als Nächstes?“ und die Funktions-Beschriftung (Tonika/Dominante) auf der Akkordseite.
- `ChordIdeas::scoreIdea`: **ja** – sortiert die vier Ideen-Karten.
- `MelodyIntel` (Melodie-Engine): läuft nur auf der ausgeblendeten Seite MELODIE und in der Auto-Melodie; Test `melodyintel_test` besteht (1,5 µs pro Entscheidung, keine Speicheranforderung).
- Gewichte: nicht verändert (siehe oben).

## 5. Andere Genres als Psy

Der Auftrag verlangt Trance, Techno, Ambient, Cinematic, Klassik. Stand:
- **Akkorde:** 10 Genres vorhanden und gemessen (Tabelle oben). Ambient/Cinematic/Klassik gibt es als Genre nicht; die Bibliothek hat dafür Einträge („Cinematic“, „Classical & Traditional“, „Dark & Atmospheric“).
- **Lead/Bassline-Generator:** ist bewusst auf Psy/Hitech gebaut (Block-Methode, Rolling-Bass, Kick-Regel). Für andere Genres gibt es keinen eigenen Rhythmus-Generator. Das ist eine Produktentscheidung, kein Fehler – aber die Aussage „überzeugt in allen musikalischen Welten“ trifft heute nur auf die Akkordseite teilweise zu.

## 6. Presets

274 Bassline-Presets, 20 Kategorien, nach Skalen sortiert (Phrygisch, Phrygisch-Dur, Moll, Harmonisch Moll, Ungarisch Moll je Grooves und Riffs; dazu Rolling, Offbeat, Triolen, Hitech, Broken, Glitch). Alle lesbar, alle Skalen gültig, keine leeren. Notenlängen: 100 (volle Sechzehntel) 3 691×, 88 1 071×, 93 375×, 200 (Achtel) 274×. Velocity im Preset 0,11–1,00 (am Ausgang standardmäßig fest 100). Nichts geändert.
