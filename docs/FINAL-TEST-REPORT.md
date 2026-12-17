# FINAL-TEST-REPORT – Testmatrix

Stand 17.12.2026, Zweig `dev/professional`. „Bestanden“ steht nur dort, wo der Test wirklich gelaufen ist; die Spalte „wo“ sagt, auf welchem System.

## Stufe A – Kern-Tests (reines C++, `tests/*.cpp`)

| Was | Ergebnis | wo |
|---|---|---|
| 75 Testdateien (Musiktheorie, Skalen, Akkorde, Rhythmus, Notenlängen, Velocity, Pattern, Lead, Bass, ARP, Zufall, Modulation, Geometrie, Tooltips, Presets, Bibliothek …) | **75 von 75 bestanden** | Linux lokal und GitHub-CI („Kern-Tests (Linux)“) |
| davon vorher defekt | 6 (3 übersetzten nicht, 3 schlugen fehl) – korrigiert | |

## Stufe B – MIDI-Tests mit dem echten Processor (`FractalKeysSnapshot --midi`)

| Was | Ergebnis | wo |
|---|---|---|
| 304 Prüfungen: alle Module, Modulwechsel, ARP, Akkorde, Voicing, Melodie-Engine, Note-Off, Überlappung, Transport, Loop, Speichern/Laden, Master Oktave/Velocity, Strum, Zusammenspiel | **304 von 304** | Linux lokal |
| dieselben Prüfungen | **304 von 304** | macOS (GitHub-CI, Intel-Runner) |
| dieselben Prüfungen | **304 von 304** | Windows (GitHub-CI) – vorher 2 Fehler (Voicing Intelligent); der Schritt ist jetzt streng (Fehler = Build rot) |
| JAM-Tests (`--jam`) | 9 von 9 | Linux lokal |

Neu in dieser Runde:
- **Host-Stress** (`--hoststress`): 7 Module × 12 Läufe, je 1 500 Blöcke mit zufälliger Größe 1–2048 Samples bei 44,1/48/96 kHz, dazu im Zufall Tempowechsel, Stop/Start, Sprung im Song, Bypass an/aus, neues Pattern, Modulwechsel, „Alle Noten aus“, Master Oktave. Geprüft: nichts hängt, kein doppeltes Note-On, keine Velocity 0, kein Ereignis außerhalb des Blocks. **Bestanden** (lokal 5 Durchgänge hintereinander, CI Windows und Mac).
- **JAM-Fuzz** (`--jamfuzz`): 60 Zufallsläufe. **Bestanden.** Gegenprobe mit dem alten Code: 60 von 60 Läufen mit hängenden Noten.
- **ARP in der Skala**, **Speichern/Laden GEOMETRIE**, **Grundton = Clip-Note** (18 Prüfungen), **GEOMETRIE → Pattern** (5).

## Loop / Cycle

| Was | Ergebnis | wo |
|---|---|---|
| Loop-Simulation wie Cubase (`--loopstress`): 384 Fälle × 12 Runden (Lead/Bassline, Neustart an/aus, Auto-Play an/aus, Modifier aus/live, Block 441/512, Block am Loop-Ende geteilt/ungeteilt, 4 Reihenfolgen von Note-Off/Note-On, Clip-Note ganz/kürzer) | **384 von 384**: gleich viele Noten in jeder Runde, nichts hängt | Linux lokal |
| dasselbe mit Scatter 0,8 und mit Glitch 0,6 + Scatter 0,5 | 384 von 384 | Linux lokal (17.12. nachmittags) |
| **Der Aussetzer aus Cubase (Takt 241–249)** | **nicht nachgestellt.** Ursache unbekannt. | – |

## Stufe C – Regression

| Was | Ergebnis |
|---|---|
| Regressions-Dump (129 Zeilen) vor und nach den Korrekturen, Linux | identisch **bis auf 18 Zeilen `arp.*`** – gewollte Folge der ARP-Korrektur (B3) |
| Dump zweimal hintereinander | identisch (Linux, macOS) |
| Mac-Referenz `tests/regression/referenz.txt` | war seit dem 11.12. veraltet (70 von 129 Zeilen); **neu erzeugt aus dem Mac-Lauf dieser Runde**. Noch nicht bestätigt: ob der arm64-Mac dieselben Werte liefert wie der Intel-Runner. |
| Windows gegen Linux | 9 Zeilen verschieden, alle in ausgeblendeten Modulen (Kosmos-Reise, Generator-Zentrale 6 und 9) |
| macOS gegen Linux/Windows | 65 Zeilen verschieden: 61 in ausgeblendeten Modulen, dazu **`generator0`, `generator1` (Start-Pattern Lead und Bassline aus festem Seed) und `arp.steps1/2` (ARP mit Zufalls-Schritten)** |

**Was das bedeutet:** Gleicher Seed ergibt auf dem Mac ein anderes Lead-/Bass-Pattern als unter Windows (Zufallsverteilungen der C++-Bibliothek unterscheiden sich). Gespeicherte Projekte sind davon nicht betroffen – das Pattern liegt als Noten im Projekt. Betroffen ist nur: dieselbe Reglerstellung mit demselben Seed würfelt auf beiden Rechnern verschieden. Nicht behoben (würde alle bisherigen Würfel-Ergebnisse ändern) – braucht eine Entscheidung.

## Laufzeitprüfung (Sanitizer)

| Was | Ergebnis | wo |
|---|---|---|
| AddressSanitizer + LeakSanitizer über alle MIDI-, JAM- und Regressions-Läufe | keine Meldung | Linux lokal (Stand nach Runde 1) |
| UndefinedBehaviorSanitizer | 1 Fund im eigenen Code (Hash-Überlauf, behoben), 1 im FLAC-Leser von JUCE (Fremdcode) | Linux lokal |

## Stufe D – Host-Tests

| Host | Ergebnis |
|---|---|
| Cubase unter Windows | **nicht getestet** – keine DAW verfügbar |
| Ableton Live unter Windows | **nicht getestet** |
| Cubase unter macOS | **nicht getestet** |
| Ableton Live unter macOS | **nicht getestet** |

Der letzte Host-Test stammt von Lucas (Release 10.12., und Build 276 am 17.12. installiert – Rückmeldung dazu steht aus).

## Stufe E – Performance

Siehe PERFORMANCE-REPORT.md. Messbank lief unter Linux lokal und unter Windows in der CI.

## Builds

| Plattform | Ergebnis |
|---|---|
| Windows VST3 + Standalone | **gebaut** (GitHub-CI), Test-Download `test-professional` |
| macOS Prüfwerkzeug (gesamter Plugin-Code) | **gebaut und getestet** (GitHub-CI, Intel-Runner) |
| macOS VST3 + AU + Standalone (universal) | **gebaut** (GitHub-CI, Intel-Runner, ad-hoc signiert), Test-Download `test-professional`. Nicht notarisiert, in keiner DAW geladen. |
| Linux | gebaut (nur für Tests) |

Hinweis: Die arm64-Mac-Runner von GitHub waren ausgelastet („job was not acquired by Runner“); der Abschluss-Zweig baut deshalb auf Intel-Runnern.

## Oberfläche

39 Screenshots aller Seiten und 8 Skins × 2 Seiten unter Linux erzeugt und durchgesehen (Generator, Geometrie, Stimmen, Akkorde, ARP-Leiste, Einstellungen, Obsidian Gold). Gefundene Fehler: BUGFIX-REPORT U1–U6. **Nicht geprüft:** Aussehen im echten Plugin-Fenster unter Windows/macOS, Bedienung mit der Maus, Fenstergrößen 125/150 %.

## Erfüllt der Stand die „Definition of Done“?

| Bedingung | Stand |
|---|---|
| Kritische und schwerwiegende bekannte Fehler behoben | ja – bis auf den nicht nachstellbaren Loop-Aussetzer |
| Alle Module geprüft | sichtbare Module ja; ausgeblendete nur auf Störungen |
| MIDI-Engine zuverlässig | in allen Simulationen ja; **in der DAW nicht geprüft** |
| Keine bekannten hängenden Noten | ja (zwei Ursachen gefunden und behoben) |
| Regressionstests bestanden | ja, mit der dokumentierten ARP-Änderung |
| Musikalische Ergebnisse geprüft | nur gemessen, **nicht gehört** |
| Presets geprüft | ja (nichts geändert) |
| Oberfläche konsistent | Screenshots ja, echtes Fenster nein |
| Performance gemessen | ja |
| Windows-Build | ja |
| macOS-Build | ja (gebaut, nicht in einer DAW geladen) |
| Dokumentation vollständig | ja (8 Berichte) |

**Fazit:** Das ist ein **Kandidat für deinen DAW-Test**, kein fertiger Release-Kandidat im Sinn des Auftrags: Es fehlen der Test in Cubase/Ableton, der Hörtest und die Klärung des Loop-Aussetzers.
