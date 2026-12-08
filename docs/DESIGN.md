# FractalKeys – Design-System (Vorschlag D1)

Stand: 8. Dezember 2026. Quelle der Werte: `src/Design.h` (einzige Stelle für Farben und Maße).
Entwurfsbilder aller Seiten: `docs/design-vorschlag/entwurf.html`. Aus den Referenzen (Vital, Surge, Odin) nur Prinzipien, kein Code und keine Grafiken.

Vorgehen (vom Nutzer festgelegt):
1. D1: Design-System fertigstellen und freigeben lassen.
2. D2: nur die gemeinsamen Bausteine umstellen (Farben, Regler, Tasten, Menüs, Raster), nicht die Seiten einzeln.
3. D3: Feintuning Seite für Seite erst am Schluss, wenn die Funktionen stehen.
4. Alles Neue ab jetzt gleich nach diesem System.

## Farben (`Design::C`)

| Rolle | Wert | Bedeutung |
|---|---|---|
| bg | #0C0F14 | Hintergrund |
| surface | #12161D | Fläche eines Bereichs |
| raised | #181D26 | Titelzeile, Bedienfläche |
| track | #232A35 | Regler-Spur, feine Linie |
| borderStrong | #2E3643 | Rand von Bedienelementen |
| text | #E6EAF0 | Text, Werte |
| textDim / textMute | #9AA4B5 / #5F6A7B | Namen / Hinweise |
| **accent** | #45C7F0 | Wert, aktiv, an |
| **mod** | #A78BFA | nur Modulation und ihre Quellen (LFO) |
| **play** | #FFB648 | klingt gerade, Playhead |
| **danger** | #F2605C | nur PANIC, Löschen, Fehler |

Eine Farbe bedeutet überall dasselbe. Die vier LFOs werden über ihre Nummer unterschieden, nicht über eigene Farben.

## Regeln

1. Grundeinheit 4 px: 4 in der Gruppe, 8 zwischen Gruppen, 16 zwischen Hauptzonen, Innenrand 12.
2. Farben und Maße nur als Rollen aus `Design.h`, nie als Zahl in einer Komponente.
3. Zustände: Hover eine Stufe heller, gedrückt eine Stufe dunkler, deaktiviert entsättigt + 40 % Deckkraft, Bereich aus = ganzer Bereich abgedunkelt.
4. Seitenaufbau (an die echte Struktur angepasst): feste Kopfzeile (Tonart, Ausgabe, MIDI-LEDs, Vorhören), zweite Zeile (Tastenmodus, Presets, PANIC rechts). Reiterleiste mit 6 Arbeitsseiten (GENERATOR, KOSMOS, DIALOG, STIMMEN, AKKORDE, MATRIX) und EINSTELLUNGEN als Zahnrad rechts. Unten die feste Leiste mit ARP und LFO (ausklappbar) und den LFO-Quellen zum Ziehen.
5. Ein Bereich pro Funktion: Titelzeile (eine Stufe heller), optional An/Aus-Schalter links. Höchstens 8 Regler pro Bereich, Weiteres unter „Mehr“.
6. Ein Regler-Typ: Wert-Bogen in Akzent, bipolar von der Mitte; Modulation als dünner äußerer Ring in Modulationsfarbe mit Punkt für den aktuellen Wert. Bedienung überall gleich: ziehen, Strg/Cmd = fein, Doppelklick = Standard, Rechtsklick = Menü.
7. Diskrete Werte nie als Drehregler: Segment-Schalter bis 5 Optionen, Liste für mehr, Zahlfeld für Oktave, Steps, Kanal.
8. Werte immer mit musikalischer Einheit (1/16, Okt., %, Beats, Takte).
9. Raster: einheitliche Step-Breite, Taktlinie stärker als Beatlinie, ungenutzte Steps abgedunkelt.
10. Bewegung nur mit Bedeutung (Playhead, gespielte Noten, LFO-Punkt, MIDI-LEDs); Schrift mindestens 11 px bei 100 %.

## Stand der Umsetzung

- `Design.h` enthält die D1-Werte. Sichtbar zuerst auf der Musterseite EINSTELLUNGEN und in der Musterkarte `ui_26.png`.
- Neu in D1 (Vorschlag, noch nicht gebaut): MIDI-LEDs in der Kopfzeile, Schalter „Animationen“.

## Skins (Vorbereitung, D3)
- Vorgaben (Nutzer, 8.12.): Skin-System wie in Serum. Skins ändern **nur die Optik** (Farben, Flächen, Regler-Zeichnung), nie Funktionen, Werte, Bedienung oder Layout-Logik.
- Später: zentrale Auswahl im Plugin, eigene Skins importierbar. Beispielnamen: Obsidian Black & Gold, Titanium Studio, Quantum Interface, Cybernetic Hardware, Fractal Geometry.
- Technik: `Design::Skin` hält alle Farbwerte, `Design::activeSkin()` ist der aktive Skin; `Design::C::…` sind nur Verweise darauf. Komponenten lesen Farben beim Aufbau, ein Wechsel baut den Editor neu auf.
- Signalfarben behalten in jedem Skin ihre Bedeutung (Akzent = Wert/aktiv, Modulation, Gespielt, Warnung).
- Freigegebene Grundrichtung (9.12.): Hardware-Stil nach Entwurf D1.1 (`docs/design-vorschlag/entwurf-hardware.html`).
