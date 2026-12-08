# FractalKeys – Design-System

Stand: Phase 2 des Masterplans V1.1. Umgesetzt in `src/Design.h`, zuerst nur auf der Musterseite EINSTELLUNGEN.
Die anderen Seiten folgen erst nach der visuellen Freigabe (Phasen 3, 5, 7).

Grundsatz: So einfach wie möglich, so umfangreich wie musikalisch sinnvoll. Ruhe und klare Hierarchie vor Effekten.

## Identität

- Nachtblauer Grund, **Teal** als einziger Akzent für Werte und „an“, **Gold** nur für „ausgewählt“ (aktive Seite, Auswahl).
- Das Fraktal-Logo und die Fraktal-Ansichten (KOSMOS, Stern, Geometrie) bleiben die Signatur. Bedienbereiche bekommen keine Ornamente, Leuchteffekte oder Verläufe mehr.
- Die vier LFO-Farben bleiben, weil sie eine Bedeutung tragen (welcher LFO moduliert).

## Farben (`Design::C`)

| Name | Wert | Verwendung |
|---|---|---|
| bg | #070B16 | Seitenhintergrund |
| surface | #0C1324 | Bereich (Panel) |
| raised | #141D33 | Bedienfläche: Taste, Menü, Knopf |
| hover | #1B2641 | Bedienfläche unter der Maus |
| border | #1D2942 | Rand von Bereichen |
| borderStrong | #2D3D60 | Rand von Bedienelementen, Regler-Spur |
| text | #E6EEFB | Werte, Tasten-Text |
| textDim | #8B9AB8 | Regler-Namen, Bereichstitel |
| textMute | #5F6D8A | Hinweise |
| accent | #6FD6E4 | Wert-Bogen, „an“, aktive Taste |
| gold | #FFCF6E | ausgewählte Seite / Auswahl |
| danger | #E0566A | PANIC, Löschen |

## Schrift (`Design::T`)

| Rolle | Größe | Stil |
|---|---|---|
| Bereichstitel | 11 | fett, Großbuchstaben, leicht gesperrt, textDim |
| Regler-Name | 11 | normal, textDim, über dem Regler |
| Wert | 12 | normal, text, unter dem Regler, ohne Kasten |
| Tasten, Menüs, Schalter | 12,5 | normal, text |
| Hinweis | 10,5 | normal, textMute |

Tasten-Texte in normaler Schreibweise („Standard laden“), nicht in Großbuchstaben.

## Abstände und Maße (`Design::S`, 4er-Raster)

- Abstände: 4 · 8 · 12 · 16 · 24. Innenabstand eines Bereichs 12, Abstand zwischen Bereichen 12, Seitenrand 16.
- Höhe von Taste, Menü, Schalter: 26. Kopfzeile eines Bereichs: 30.
- Regler: 52 (Standard), 40 (klein). Name 16 darüber, Wert 16 darunter.
- Ecken: 5 für Bedienelemente, 8 für Bereiche.
- Bereiche sind so hoch wie ihr Inhalt und oben ausgerichtet; keine leeren, gestreckten Flächen.

## Bedienelemente und Zustände

- **Regler:** Spur in borderStrong, Wert-Bogen in Teal; bei Reglern mit negativem und positivem Bereich beginnt der Bogen in der Mitte. Flacher Knopf mit Zeiger-Strich. Unter der Maus: leichter Teal-Schimmer am Bogen. Verhalten soll überall gleich sein (ziehen, Wert eintippen, Doppelklick); heute ist das noch nicht auf allen Seiten einheitlich und wird in den Phasen 3, 5 und 7 angeglichen.
- **Modulation:** Ring außen um den Regler in der LFO-Farbe, Bereich als Bogen, aktueller Wert als Punkt; mehrere LFOs = mehrere Ringe; Bypass = gestrichelt. (Bestehend, gilt einheitlich auf allen Seiten.)
- **Taste:** flach, raised mit Rand. An = Teal-Rand, schwach Teal gefüllt, Teal-Text.
- **Schalter:** Kästchen 15 px; an = Teal gefüllt mit Haken; Text daneben.
- **Menü:** wie eine Taste, feiner Pfeil rechts.
- **Ausgewählt** (Seite, Auswahl): Gold. Nicht für „an“ verwenden.
- **Aus / nicht verfügbar:** 35 % Deckkraft, sonst unverändert.
- **Hinweise:** nur kurz, gedämpft, nie über Bedienelementen. Erklärungen kommen später über Tooltips (Phase 8).

## Seitenaufbau

1. Wichtiges oben links, Seltenes unten oder rechts.
2. Zusammengehöriges in einem Bereich; ein Bereich hat einen kurzen Titel.
3. Erweiterte Einstellungen einklappbar statt dauerhaft sichtbar.
4. Kein Element ohne Funktion; keine Dekoration in Bedienbereichen.
