# BUGFIX-REPORT – gefundene und behobene Fehler

Stand 17.12.2026, Zweig `dev/professional`. Jeder Eintrag: was, Auswirkung, Korrektur, Nachweis.

## Schwerwiegend

### B1 – Voicing „Intelligent“ und „Voice Leading streng“ unter Windows ohne Wirkung
- **Ursache:** `long bestCost = 1L << 50` bzw. `1L << 40` (`core/SmartVoicing.h`, `core/ChordPlus.h`). Unter Windows hat `long` nur 32 Bit; der Startwert war dort ungültig (praktisch 0), es wurde nie eine Lage gewählt.
- **Auswirkung:** Auf der Akkordseite taten Farbe/Breite/Glätte unter Windows nichts; live klang anders als der gezogene MIDI-Clip. Auf dem Mac funktionierte es – deshalb fiel es nicht auf. Die Windows-Prüfung meldete zwei Fehler, die als „nur Information“ durchliefen.
- **Korrektur:** `int64_t`.
- **Nachweis:** Windows-CI: „Voicing Intelligent“ 4 von 4 bestanden (vorher 2 von 4), alle 300 MIDI-Tests des Stands 8626323 grün.

### B2 – Hängende Noten mit Scatter (JAM / MIDI-Modifier)
- **Ursache:** `JamEngine` sortierte bei gleicher Zeit immer Note-Off vor Note-On. Fiel das Note-Off einer sehr kurzen Note auf dieselbe Stelle wie ihr eigenes Note-On, wurde das Off verworfen – die Note blieb hängen.
- **Auswirkung:** Mit Scatter > 0 konnte eine Note liegen bleiben (im Host-Stress bei STIMMEN in etwa 2 von 12 Läufen). Danach bekamen alle weiteren Noten derselben Tonhöhe ihr Note-Off erst beim nächsten Anschlag.
- **Korrektur:** Reihenfolge des Eintreffens als Sortierschlüssel bei gleicher Zeit (`seq`).
- **Nachweis:** `--jamfuzz`: alte Sortierung 60 von 60 Läufen mit hängenden Noten, neue 0 von 60. Host-Stress 5 Durchgänge × 84 Läufe ohne Fehler.
- **Bezug zum Loop-Aussetzer:** möglich, aber **nicht belegt** – nur wenn Scatter eingeschaltet war.

### B3 – ARP spielte eine Quarten-Kette durch alle 12 Töne
- **Ursache:** Das ARP-Muster stand standardmäßig auf „Stern“ (Seite KOSMOS). Seit KOSMOS ausgeblendet ist, lässt es sich nicht mehr umstellen.
- **Auswirkung:** Auf der Akkordseite („Der ARP ist an – die Akkorde werden als schnelle Einzeltöne gespielt“) und im Noten-Modus spielte der ARP A–D–G–C–F–A#–D#–G#… statt der Akkordtöne: 40 % der Töne außerhalb der Skala, „Richtung“ ohne Wirkung.
- **Korrektur:** Außerhalb des KOSMOS-Moduls spielt der ARP immer die gehaltenen Töne bzw. den Akkord.
- **Nachweis:** `--arpprobe` vorher 58–60 % in der Skala, nachher 100 %; zwei neue MIDI-Tests. **Verhaltensänderung:** 18 Zeilen `arp.*` im Regressions-Dump sind dadurch neu (gewollt).

### B4 – Speicheranforderung im Audio-Thread bei jedem Block mit MIDI
- **Ursache:** `std::stable_sort` holt sich einen Hilfspuffer vom Heap – in `processBlock` (Eingang und Ausgang) und in `JamEngine`.
- **Auswirkung:** Risiko für Knackser/Aussetzer unter Last; widerspricht der Echtzeit-Regel. Die Messbank zählte diese Anforderungen nicht (nothrow-`new`).
- **Korrektur:** stabiles Einfügesortieren ohne Speicher.
- **Nachweis:** Messbank (jetzt mit nothrow-Zählung): Generator Lead/Bassline/GEOMETRIE 0,00 Anforderungen pro Block.

## Funktional

### B5 – Reggae-Skank bei Akkorden kürzer als 2 Beats stumm
`harmony::hits` lieferte für „Skank (2 und 4)“ und „Skank doppelt“ bei 1-Beat-Akkorden keinen einzigen Schlag. Jetzt ein Schlag auf dem Offbeat. Test: `chordplus_test`.

### B6 – Bypass ließ JAM-Noten offen
Im Bypass lief `JamEngine` nicht; verzögerte Scatter-Noten kamen nach dem Bypass ohne Note-Off. Jetzt `jam.panicInto()` beim ersten Bypass-Block. Test: Host-Stress (Bypass an/aus im Zufall).

### B7 – Regressions-Schutz seit dem 11.12. wirkungslos
`tests/regression/referenz.txt` passte zu 110 von 129 Zeilen nicht mehr (Velocity 100 als Standard seit 11.12.), der Vergleich lief nur als Information. Stand der Korrektur: siehe FINAL-TEST-REPORT.md.

### B8 – Fünf Testdateien liefen nicht mehr
`engineapi_test`, `harmonycontext_test`, `melodyintel_test` übersetzten nicht (Folge von 16 auf 64 Akkorde erweitert), `chordplus_test` und `library_test` prüften überholte Zahlen, `tooltips_test` scheiterte an einem zu langen Text. Alle 75 laufen wieder und sind jetzt Teil der CI (`Kern-Tests (Linux)`).

## Technisch

- **B9 – Überlauf in Hash-Funktionen** (`kosmosHash` u. a., `h * 31 + x` mit `int`): rechnerisch undefiniert, praktisch folgenlos. Jetzt vorzeichenlos.
- **B10 – ARP: Speicher pro Step.** `ArpEvent::notes` war ein `std::vector`; jetzt festes Feld `NoteList` (gleiche Bedienung, gleiche Ergebnisse – `arp_test`, `arpsteplen_test`, `arpstepvel_test`, `phraseconvert_test`).
- **B11 – STIMMEN: Speicher pro Step.** `voices::activeMask` legte zwei Vektoren an (3 760 Anforderungen in 21 s); jetzt feste Felder. Ergebnis unverändert (Regressions-Dump gleich).
- **B12 – ZUSAMMENSPIEL: Speicher pro Bass-Step.** `progRootAtBeat` kopierte die Akkordfolge; jetzt ein Puffer pro Thread.
- **B13 – Messbank:** zählt jetzt auch nothrow-`new`; `FK_ALLOCTRACE=<Szenario>` zeigt die Aufrufstellen.

## Oberfläche

- **U1** Überschriften: „HöREN“, „TöNE“ → Umlaute werden groß (`Design::upperDE`).
- **U2** ARP-Leiste: Zeile VORSCHAU war abgeschnitten → Platz reserviert, Leiste 28 px höher.
- **U3** Akkordseite: „+“ des Arrangements lag über dem ARP-Hinweis.
- **U4** Generator: Wert „7 Alles 16tel“ war abgeschnitten.
- **U5** Akkordseite: die Einführung erschien in jedem neuen Projekt; jetzt einmal pro Installation.
- **U6** Neuer Skin „Obsidian Gold“ (hinten angehängt; gespeicherte Skin-Nummern bleiben gültig).

## Bewusst nicht geändert

- **Bassline-Presets:** 274 Stück geprüft, nichts angefasst (Regel). Befund: alle lesbar, alle Skalen gültig; 20 Namen kommen mehrfach vor (je Skala einmal, so gewollt), 2 inhaltsgleiche Patterns, 4 Noten länger als bis zur nächsten Note ohne Glide.
- **Bibliothek:** 4 von 126 Melodien enthalten akkordeigene Töne außerhalb der Skala (Dur-V, Dur-bVII, vermindert): „Sternen-Sequenz“, „Synapsen-Feuer“, „Quecksilber“, „Phrygischer Kreisel“. Musikalisch stimmig zu ihren Akkorden; der Test zählt sie jetzt und schlägt bei jeder weiteren an.
- **JUCE:** ein Hinweis des Sanitizers im FLAC-Leser von JUCE (Fremdcode, nur beim Laden von FLAC für Voice-to-Melody).
