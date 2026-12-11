# Plan: Akkordseite im Scaler-Stil, Fassung 2 (11.12.2026)

**Status: nur Plan.** Vor dem Start gehen Lucas und Claude den Plan gemeinsam durch. Gebaut wird erst nach „los“.

## Grundsätze
- Die **einfache Akkordseite ist die Hauptseite.** Sie wird übersichtlicher, nicht voller.
- Von Scaler 3 übernehmen wir den **Aufbau und die Bedienideen**, nicht die Optik. Das Design bleibt FractalKeys.
- Keine bestehende Funktion wird entfernt. Was umzieht, braucht vorher Lucas' Freigabe.
- Pro Runde gibt es eine Verbesserung, einen Windows-Build und 5 bis 8 Testpunkte.

## Zielbild der Hauptseite

```
┌───────────────────────────────────────────────────────────────────────────┐
│ ① IDEEN        Genre [Psytrance ▾]  Dunkelheit ◐  Mut ◐  Länge [4 ▾]  [4 NEUE IDEEN] │
│   ┌────────┐ ┌────────┐ ┌────────┐ ┌────────┐                              │
│   │ Am  F  │ │ Am  G  │ │ Am Dm  │ │ Am  E  │   ☆ Favorit, ▶ Vorhören      │
│   │ düster │ │treibend│ │ hypnot.│ │ mutig  │   Klick = wird deine Folge   │
│   └────────┘ └────────┘ └────────┘ └────────┘                              │
├───────────────────────────────────────────────────────────────────────────┤
│ ② AKKORDE DER TONART  (A-Moll)                                             │
│   [Am i] [Bdim ii°] [C III] [Dm iv] [Em v] [F VI] [G VII]   → in die Folge ziehen │
├───────────────────────────────────────────────────────────────────────────┤
│ ③ DEINE FOLGE   ▶  ↶ ↷   Länge: 8 Takte        [💡 Was passt als Nächstes?] │
│   ┌──────────┬──────────┬────┬────┬ ─ ─ ─ ─ ┐                              │
│   │ Am  i    │ F  VI    │ G  │ E  │ + hierher│  Rand ziehen = Länge         │
│   └──────────┴──────────┴────┴────┴ ─ ─ ─ ─ ┘  Rechtsklick = Farben/Bearbeiten │
│   Klaviatur (Bass orange)                     [ MIDI-Clip hierher ziehen ] │
├───────────────────────────────────────────────────────────────────────────┤
│ SO WIRD GESPIELT  Rhythmus ‹ Trance-Gate ▦▦▦ › · Orgelpunkt · Voicing · Übergänge │
└───────────────────────────────────────────────────────────────────────────┘
```

## Scaler 3 und FractalKeys im Vergleich

| Scaler 3 | FractalKeys heute | Lücke / Plan |
|---|---|---|
| **A Chord Set:** Bibliothek nach Genre, Stimmung, Künstler, Favoriten | 4 erzeugte Ideen pro Genre, ★ als Favorit, Begründung pro Karte | Stimmungswörter gut lesbar auf die Karten; eine Bibliothek fester Folgen kommt später |
| **B Current Scale:** die 7 Akkorde der Tonart, mit Stufe | nur auf der Experte-Seite (Quintenkreis) | **neue Zeile ② auf der Hauptseite** |
| **C Main Track:** freie Länge, Einfügen/Ersetzen per Ziehen, Länge am Rand ziehen, Duplizieren, Löschen, Rechtsklick-Menü | Folge = gewählte Ideenkarte, Länge global per Regler | **Folge frei bearbeitbar** (größte Lücke) |
| **Suggest (Glühbirne):** passende Akkorde als Blasen, Filter passend / geborgt / abenteuerlich | „Variieren“ tauscht einen Akkord zufällig | Vorschläge zur Auswahl statt Zufall |
| **Explore:** links dunkel, rechts hell, außen mutig | Regler Dunkelheit und Mut | gleiche Idee, nur grafisch; später |
| **Colors / Variations:** Umkehrungen, Open, Drop 2/3 pro Akkord | Voicing nur global für alle Akkorde | **Rechtsklick pro Akkord** |
| **Edit Chord:** Töne an- und abklicken | fehlt | im Rechtsklick-Menü |
| **Motions:** Kategorien, Mini-Notenvorschau, Reinhören | 18 Rhythmen in einer langen Liste, Strum, ARP | **Rhythmus-Auswahl mit ‹ › und Notenbild**, nach Genre sortiert |
| **Bass Follow** | Orgelpunkt (folgt jetzt auch Gate und Arpeggio) | vorhanden |
| **Keys Lock** (richtige Töne auf allen Tasten) | Kern von FractalKeys (Live-Spielmodi) | vorhanden, eher besser |
| **Voice Grouping Dynamic** | Voicing „Intelligent“ | vorhanden |
| **MIDI-Editor:** geänderte Noten werden rot, „Re-attach“ | fehlt | **Piano Roll** |
| **Scenes:** Teile wie Strophe/Refrain | „Wechsel: Songform“ | Teile im Piano Roll für bis 64 Takte |
| **Drag & Drop in die DAW** | ja, seit Runde 1 ganze Folge mit Rhythmus | vorhanden |
| **Undo/Redo** | nur „↶ ZURÜCK“ | ↶ ↷ |
| **Einführung beim ersten Start** | fehlt | später, kurze geführte Tour |
| **Synths im Plugin laden** | nein | Idee, nicht freigegeben |

## Runden auf dem Weg zum Zielbild
1. ✅ **MIDI-Clip:** ganze Folge, Rhythmus und Gate wie live, Ziehfeld auf der Experte-Seite, Orgelpunkt im Arpeggio zerhackt (`c8e6779`). Der Hörtest steht noch aus.
2. **Aufbau und Lesbarkeit:**
   - Bereiche ①, ② und ③ werden nummeriert.
   - Unter jedem Akkord steht die Stufe.
   - Die Stimmungswörter stehen gut lesbar auf den Karten.
   - ↶ ↷ ersetzt „ZURÜCK“.
   - Es ändert sich noch nichts an der Musik.
3. **Akkorde der Tonart (②):**
   - Die Zeile mit den 7 Akkorden der Tonart kommt dazu.
   - Ein Klick spielt den Akkord an, Ziehen setzt ihn in die Folge, ans Ende oder an eine Stelle.
4. **Folge frei bearbeiten (③):**
   - Die Länge jedes Akkords lässt sich am Rand ziehen.
   - Akkorde lassen sich verschieben, duplizieren und per X löschen.
   - Die Folge kann beliebig lang werden.
5. **Rechtsklick „Farben“:** Umkehrung, Voicing, Erweiterung (7, 9, sus) und Ersatzakkord pro Akkord, dazu Töne bearbeiten.
6. **Rhythmus-Auswahl:** ‹ › und Mini-Notenbild, nach Genre sortiert und verständlich benannt, mit Vorhören.
7. **💡 Was passt als Nächstes?:**
   - Zeigt passende Akkorde zur Auswahl, gefiltert nach passend, geborgt oder mutig.
   - Nutzt die vorhandene Genre-Engine.
8. **Piano Roll:** bis 64 Takte, mit Teilen wie Strophe und Refrain. Einzelne Noten sind editierbar, geänderte Noten werden markiert.
9. **Experte-Seite aufräumen:** Vorher gibt es einen Vorschlag, was gruppiert, eingeklappt oder verschoben wird.
10. **„Melodie aus Akkorden“** zieht auf die Seite MELODIE um. Die Funktion bleibt unverändert.

Später:
- Dunkelheit und Mut als Grafik (wie Explore)
- Bibliothek fester Folgen
- Einführungs-Tour
- Synths laden

## Quellen
- Scaler 3 User Guide (PDF, offizieller Download des Herstellers)
- Tests von Sound On Sound und MusicTech
- Video „What's New in Scaler 3“ (Aufnahme von Lucas)
