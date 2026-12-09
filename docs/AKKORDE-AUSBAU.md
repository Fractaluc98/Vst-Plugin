# Akkord-Bereich: Ausbau-Idee (Nutzer, 9.12.2026) – nur Planung, nichts gebaut

Grundlage: das Konzept „Intelligent Chord Progression Generator“ des Nutzers und eine Bildschirmaufnahme eines Werbespots für ein fremdes Akkord-Plugin. Davon werden nur Prinzipien übernommen, keine Optik und keine Inhalte.
Vorgabe: Der bestehende Akkord-Bereich funktioniert und bleibt erhalten. Er soll professioneller und nützlicher werden, mit Zufall auf mathematischer Grundlage. Alles Neue kommt zusätzlich und ist abschaltbar.

## Abgleich: Wunsch → heute vorhanden
| Wunsch | Heute | Lücke |
|---|---|---|
| Folgen nach Stimmung, Stil, Tonart, Komplexität, Länge | RANDOM, STIMMUNG-Menü, Harmonie-Styles, Chord-Library mit Favoriten, Skalen-Pads | Stimmung und Komplexität nicht als Regler; Bibliothek nicht nach Stimmung durchsuchbar |
| Einzelnen Akkord ersetzen, Varianten probieren | MUTATE, VARIATION-Menü, P/L/R (Tonnetz), LOCK | **Alternativen-Raster pro Akkord** fehlt (Klick auf Akkord → passende Ersatzakkorde mit Begründung) |
| Erweitern, kürzen, hinzufügen, entfernen | Letzten löschen, Leeren, Pads anhängen | Einfügen und Löschen an beliebiger Stelle; „Fortsetzung vorschlagen“ |
| Harmonische Funktionen und Beziehungen verstehen | Stufen und Funktion auf Pads (Zuhause, Spannung …), Quintenkreis, Tonnetz, Spannung | Bewertung von Übergängen (siehe Mathematik) |
| Humanize / Strumming / Anschlag | Akkord-Rhythmus, Übergänge, ARP, Velocity-Streuung | **Strum** (versetzter Anschlag auf/ab), Timing-Streuung, Velocity-Kurve pro Akkordton |
| Halb/doppelt, Stabs, Gates, Arps | Akkord-Längen, Rhythmus-Presets, ARP | halbe/doppelte Geschwindigkeit als Taste |
| Spannungstöne, Voicings, Umkehrungen | ChordPlus/Erweiterungen, Voicing-Bereich, Umkehrung | – |
| MIDI-Export mit allen Eigenschaften | Export, Ziehen in die DAW | **einzelnen Akkord** ziehen/exportieren |
| Zusammenspiel mit Kosmos, Generator, Dialog, Stimmen, ARP, LFO | Akkord-Ebene (Kosmos, Stern-Reise), ZUSAMMENSPIEL (Bass folgt Akkord), Matrix | – (Grundlage vorhanden) |

## Mathematische Grundlage (Vorschlag)
Jeder mögliche Ersatz- oder Folgeakkord bekommt eine Punktzahl aus messbaren Größen:
- **gemeinsame Töne** mit dem Vorgänger und dem Nachfolger
- **Stimmführungs-Abstand**: Summe der Halbtonbewegungen bei bester Zuordnung der Töne
- **Quintenkreis-Abstand** und **Tonnetz-Abstand** (P/L/R-Schritte)
- **Funktion**: Tonika, Subdominante, Dominante, Wechsel der Funktion
- **Spannung**: Dissonanzgrad nach Intervallklassen
- **Skalen-Treue**: leitereigen oder chromatisch geliehen

Die Regler „Überraschung“, „Farbig“ und „Mut“ gewichten diese Werte. Der Zufall wählt gewichtet aus den bestbewerteten Kandidaten, mit Seed, also reproduzierbar. Ergebnis: Zufall, der trotzdem musikalisch begründet ist, und jede Alternative zeigt, *warum* sie passt (z. B. „2 gemeinsame Töne · Stimmführung 3 HT“).

## Vorgeschlagene Reihenfolge (nach D3 und Schluss-Prüfung, nur nach Priorisierung)
1. ✅ Bewertungsfunktion im Kern: `src/core/ChordScore.h` mit `tests/chordscore_test.cpp` (9.12.). Noch von keiner Plugin-Funktion benutzt. Gewichte sind ein erster Stand und werden mit dem Alternativen-Raster nach Gehör nachgestellt.
2. Alternativen-Raster pro Akkord mit Vorschau und Begründung.
3. Strum und Humanize für Akkorde (eigener Schalter, Standard aus).
4. Fortsetzung vorschlagen; Einfügen und Löschen an beliebiger Stelle; halbe/doppelte Geschwindigkeit; einzelnen Akkord exportieren.
5. Bibliothek nach Stimmung und Komplexität filtern.
