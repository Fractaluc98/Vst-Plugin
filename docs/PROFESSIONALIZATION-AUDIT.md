# PROFESSIONALIZATION-AUDIT – Zustand vor und nach dem Durchgang

Stand 17.12.2026, Zweig `dev/professional` (abgezweigt von `dev/lead-studio`, Commit 844748c). `main` wurde nicht angefasst.

## 1. Ausgangslage (Git)

| Zweig | Verhältnis zu `main` | Verhältnis zu `dev/lead-studio` | Bedeutung |
|---|---|---|---|
| `main` | – | 59 Commits zurück, 4 eigene (Merge-/Rücknahme-Commits vom 10.12.) | stabiler Stand 10.12.2026 |
| `dev/lead-studio` | 59 voraus | – | aktueller Arbeitsstand (Lead, MIDI-Modifier, Serum-Look, GEOMETRIE) |
| `dev/engine` | 36 voraus, 4 zurück | 23 zurück, nichts Eigenes | vollständig in `dev/lead-studio` enthalten |
| `dev/fill-glide-glitch` | 78 zurück, nichts Eigenes | 133 zurück | **vollständig in `main` enthalten** – nichts mehr zu übernehmen |
| `dev/melody-engine` | 68 zurück, nichts Eigenes | 123 zurück | **vollständig in `main` enthalten** – nichts mehr zu übernehmen |
| `dev/voice-to-melody`, `feature/stability` | zurück, nichts Eigenes | zurück | enthalten |

Der Auftrag nennt `dev/fill-glide-glitch` und `dev/melody-engine` als zu prüfende Zweige: beide haben keinen einzigen Commit, der nicht schon in `main` liegt.

## 2. Umfang der Prüfung

- Code: `src/` vollständig über Werkzeuge (Sanitizer, Tests, Messbank, Regressions-Dump), gezielt gelesen: Processor (Ein-/Ausgabe, Sequenzer, ARP, Akkorde, Voicing), JAM, Arp-Engine, Stimmen-Engine, Voicing, Presets, Bibliothek, Editor-Layout.
- 75 Kern-Tests (`tests/*.cpp`), 302 MIDI-Tests mit dem echten Processor, 9 JAM-Tests, Regressions-Dump (129 Zeilen), Loop-Simulation (384 Fälle), Host-Stress (84 Läufe), JAM-Fuzz (60 Läufe), Messbank (17 Szenarien).
- Laufzeitprüfung mit AddressSanitizer, LeakSanitizer und UndefinedBehaviorSanitizer über alle MIDI-, JAM- und Regressions-Läufe.
- Oberfläche: 39 Screenshots aller Seiten, 8 Skins.

## 3. Was gefunden wurde (Kurzfassung, Details in BUGFIX-REPORT.md)

| Schweregrad | Anzahl | Beispiele |
|---|---|---|
| Kritisch | 0 | – |
| Schwerwiegend | 4 | Voicing „Intelligent“ und „Voice Leading streng“ unter Windows wirkungslos; hängende Noten mit Scatter; ARP spielte außerhalb der Skala; Speicheranforderung im Audio-Thread bei jedem Block mit MIDI |
| Funktional | 4 | Skank-Rhythmus stumm bei kurzen Akkorden; Bypass ließ JAM-Noten offen; Regressions-Referenz seit dem 11.12. veraltet; 5 Testdateien liefen nicht mehr |
| Musikalisch | 2 | ARP ignorierte Akkord und Richtung; 4 Bibliotheks-Melodien mit skalenfremden Tönen (belassen, dokumentiert) |
| Oberfläche | 6 | Umlaute in Überschriften klein, ARP-Vorschau abgeschnitten, „+“ über Hinweistext, Wert „7 Alles 16tel“ abgeschnitten, Einführung bei jedem neuen Projekt, Skin-Auswahl |
| Technisch | 5 | Überlauf in Hash-Funktionen, Arp/Stimmen/Zusammenspiel mit Heap pro Step, Messbank zählte nicht alles |

## 4. Was nicht gefunden wurde

- Kein Speicherfehler, kein Leck, keine Zugriffe außerhalb von Feldern in allen Läufen (ASan/LSan sauber).
- Die Loop-Aussetzer aus Cubase ließen sich weiterhin nicht nachstellen (siehe FINAL-TEST-REPORT.md).

## 5. Offene Punkte (ehrlich)

- **Kein Test in einer echten DAW.** Cubase und Ableton stehen hier nicht zur Verfügung. Alles zu Host-Verhalten stammt aus Simulationen.
- **Kein Hörtest.** Musikalische Aussagen stützen sich auf Messwerte und Notenlisten.
- KOSMOS, DIALOG, MELODIE bleiben auf Wunsch ausgeblendet und wurden nur darauf geprüft, dass sie nichts stören. Dort gibt es weiter Speicheranforderungen im Audio-Thread und 9 Zeilen im Regressions-Dump, die sich zwischen Windows und Linux unterscheiden.
- AKKORDE: pro Akkordwechsel noch einzelne Speicheranforderungen (Rhythmus-Treffer, Stimmführung).
- Die Editor-Datei (7 600 Zeilen) und die Processor-Datei (8 200 Zeilen) sind sehr groß; bewusst nicht zerlegt (siehe ARCHITECTURE-REVIEW.md).
