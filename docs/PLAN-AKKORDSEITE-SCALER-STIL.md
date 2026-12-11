# Plan: Akkordseite im Scaler-Stil (Stand 11.12.2026)

Noch nichts davon ist gebaut. Umgesetzt wird erst, wenn Lucas „los“ sagt.

## Grundsatz
- Die **einfache Akkordseite ist die Hauptseite**. Wir bauen auf ihr auf, ohne sie zu verkomplizieren.
- Vorbild ist der Aufbau von Scaler 3, aber nur die **Ideen**. Optik und Design bleiben unsere eigenen.
- Keine bestehende Funktion wird entfernt. Was umzieht oder wegfällt, braucht vorher Lucas' Freigabe.

## Zielaufbau der einfachen Seite (drei Bereiche untereinander)
1. **IDEEN** (wie Scaler „Chord Set“): Genre, Dunkelheit, Mut, Länge, Orgelpunkt und die 4 Ideenkarten.
   - Jede Karte zeigt optional Stimmungswörter (z. B. „düster · treibend“).
2. **AKKORDE DER TONART** (wie Scaler „Current Scale“): die 7 passenden Akkorde als Karten.
   - Per Klick oder Ziehen kommen sie in die eigene Folge, so lässt sich die Folge auch selbst bauen.
3. **DEINE FOLGE** (wie Scaler „Main Track“): Karten in beliebiger Reihenfolge und Länge, mit einem freien Feld „Akkord hierher ziehen“.
   - Darunter liegen Klaviatur, Ziehfeld in die DAW und SO WIRD GESPIELT als eine Leiste.

Für alle Akkordkarten gilt:
- Der Name steht oben, die Stufe unten (z. B. „Am / i“).
- Ein Rechtsklick zeigt Alternativen: Umkehrung, Erweiterung, Ersatzakkord, dunklere Variante.

Weitere Bausteine:
- **Rhythmus-Auswahl** mit ‹ ›-Pfeilen und Mini-Notenbild, nach Genre sortiert und verständlich benannt.
- **Favoriten-Herz** für Ideen, Folgen und Rhythmen.
- **Undo/Redo** statt nur „ZURÜCK“.

## Reihenfolge der Runden (je ein Windows-Build, 5 bis 8 Testpunkte)
1. ✅ MIDI-Clip: ganze Folge, Rhythmus und Gate wie live, Ziehfeld auf der Experte-Seite, Orgelpunkt im Arpeggio zerhackt (Commit `c8e6779`).
   - Lucas' Hörtest steht noch aus.
2. Einfache Seite in drei Bereiche gliedern, mit Stufen unter den Akkorden und Rhythmus-Auswahl mit Pfeilen.
3. Zeile „Akkorde der Tonart“ und freies Zusammenbauen der Folge, dazu Alternativen per Rechtsklick.
4. Experte-Seite komplett aufräumen. Vorher gibt es einen Vorschlag, was gruppiert, eingeklappt oder verschoben wird.
5. „Melodie aus Akkorden“ zieht auf die Seite MELODIE um. Die Funktion bleibt dabei unverändert.
6. Piano Roll in DEINE FOLGE, bis 64 Takte, einzelne Noten editierbar.

## Idee, noch nicht freigegeben
- Synths direkt im Plugin laden (wie Scaler „Sounds“). Technisch geht das, JUCE kann VST3-Plugins hosten.
- Der Aufwand ist aber groß: Plugin-Scan, Absturzschutz und Fenster. Deshalb kommt das frühestens nach den Runden oben.
