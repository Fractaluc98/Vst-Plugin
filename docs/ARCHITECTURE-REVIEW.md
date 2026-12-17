# ARCHITECTURE-REVIEW – Aufbau, Schwachstellen, Verbesserungen

Stand 17.12.2026, Zweig `dev/professional`.

## 1. Aufbau heute

- **Kern (`src/core/`, 60 Dateien, ca. 16 000 Zeilen):** reines C++ ohne JUCE – Musiktheorie, Pattern, Lead, Bass, Akkorde, Voicing, ARP, Stimmen, Geometrie (Orbit). Jede Datei hat einen eigenen Test in `tests/`. Das ist der stärkste Teil der Architektur: testbar, plattformneutral, schnell.
- **Processor (`PluginProcessor.cpp`, 8 200 Zeilen, 377 Parameter):** Parameter, Zustand, alle Sequenzer-Schleifen, Ein-/Ausgabe, Export.
- **Editor (`PluginEditor.cpp`, 7 600 Zeilen) plus Ansichten** (`ChordSimpleView.h`, `ArpPages.h`, `OrbitView.h` …).
- **Ausgabe-Kette:** Module → `outEvents` → `writeOutput` (Buchhaltung pro Kanal/Tonhöhe, Master Oktave/Velocity, Wächter gegen hängende Noten) → `JamEngine` → Vorhör-Synth / geladenes Instrument.
- **Thread-Regeln:** Pattern über Spin-Lock und Versionszähler in eine Audio-Kopie; Akkordfolge über Atomics; Engine-Details über `Exchange` (lock-frei); `apvts.state` nur im Nachrichten-Thread (geprüft: alle 30 Funktionen, die den Zustandsbaum anfassen, gehören zur Oberfläche oder zum Speichern/Laden).

## 2. Was gut ist

1. **Zentraler Ausgang mit Wächter** (`writeOutput`): jede Note hat einen Besitzer; fehlt er, wird sie beendet. Deshalb fanden Host-Stress und Loop-Simulation im Processor selbst keine hängende Note.
2. **Reproduzierbarkeit:** eigener Ganzzahl-Zufall (`Rng.h`) mit Plattform-Check; die sichtbaren Module liefern unter Windows und Linux identische Regressions-Zeilen.
3. **Parameter nur hinten anhängen** – alte Projekte bleiben ladbar.
4. **Testwerkzeug mit echtem Processor** (`tools/Snapshot.cpp`): MIDI-Tests, Regressions-Dump, Messbank, Screenshots aus einem Programm.

## 3. Schwachstellen

| Nr. | Schwachstelle | Risiko | Stand |
|---|---|---|---|
| A1 | `long` als 64-Bit-Zahl verwendet | Windows-Fehler (B1) | behoben; gesamter Kern danach durchsucht, keine weitere Stelle |
| A2 | `std::stable_sort` und `std::vector`-Rückgaben im Audio-Thread | Aussetzer unter Last | Sortieren, ARP, STIMMEN, ZUSAMMENSPIEL behoben; AKKORDE (Rhythmus-Treffer, Stimmführung) offen |
| A3 | `JamEngine` nach dem zentralen Ausgang mit eigener Noten-Buchhaltung | zweite Stelle, an der Noten hängen können (B2, B6) | zwei Fehler behoben, Fuzz-Test dazu |
| A4 | Zufall über `std::shuffle` / `std::uniform_*_distribution` | Ergebnis je Compiler verschieden | betrifft nur ausgeblendete Module (Kosmos-Reise, Generator-Zentrale): 9 Regressions-Zeilen Windows ≠ Linux; **nicht behoben** |
| A5 | Parameter-Zugriff im Audio-Thread über Namen (`param ("mode")`) | CPU | gemessen: 0,07–0,11 % pro Instanz – kein Handlungsbedarf |
| A6 | Zwei Dateien mit je rund 8 000 Zeilen | Wartbarkeit, lange Übersetzungszeit | **bewusst nicht zerlegt** (siehe 4) |
| A7 | Tests liefen nur von Hand, Windows-Fehler nur „zur Information“ | Fehler bleiben liegen (B1, B7, B8) | Kern-Tests jetzt in der CI |
| A8 | Ausgeblendete Module (KOSMOS, DIALOG, MELODIE, Generator-Zentrale) bleiben im Code und in der Parameterliste | 377 Parameter in der DAW-Automationsliste, viel toter Pfad | offen – Entscheidung nötig (siehe 5) |
| A9 | Einstellungen pro Installation als einzelne Textdateien in Dokumente/FractalKeys | unübersichtlich, aber robust | belassen; `Design::globalFlag` als einheitlicher Zugriff ergänzt |

## 4. Warum kein großer Umbau

Der Auftrag sagt: „Refactore nicht blindlings funktionierende Komponenten.“ Ein Zerlegen von Processor und Editor ändert tausende Zeilen, ohne dass ein Nutzer etwas davon hört, und jede verschobene Zeile kann einen der 302 MIDI-Tests kippen. Ohne DAW-Test wäre das ein Risiko ohne Gegenwert. Stattdessen wurden die Stellen korrigiert, an denen die Architektur tatsächlich Fehler erzeugt hat (A1–A3, A7).

## 5. Empfehlungen für danach (nicht umgesetzt, brauchen eine Entscheidung)

1. **Ausgeblendete Module ganz entfernen oder in eine „Labor“-Version auslagern.** Spart rund ein Drittel des Codes und über 100 Parameter. Alte Projekte laufen heute schon auf dem Generator weiter.
2. **`JamEngine` in den zentralen Ausgang ziehen** (eine Buchhaltung statt zwei).
3. **AKKORDE allokationsfrei machen:** `harmony::hits` und `voiceLead` in feste Felder.
4. **Processor nach Modulen aufteilen** (Pattern, ARP, Akkorde, Stimmen als eigene Klassen mit gemeinsamer Ausgabe-Schnittstelle) – erst wenn eine DAW-Testrunde möglich ist.
5. **Windows-Prüfung streng schalten:** Die MIDI-Tests laufen dort jetzt alle durch; der Schritt sollte den Build rot machen dürfen.
