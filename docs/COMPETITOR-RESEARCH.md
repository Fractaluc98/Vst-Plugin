# COMPETITOR-RESEARCH – Markt- und Konkurrenzanalyse

Stand 17.12.2026. Quellen am Ende. Wo eine Aussage nicht aus einer heute gelesenen Quelle stammt, sondern aus allgemeinem Produktwissen, steht **(Vorwissen, nicht neu geprüft)** dabei. Es wurden keine Plugins installiert oder ausprobiert – nur Tests, Handbuch-Angaben und Nutzerstimmen gelesen. Kein Code, kein Design und keine Inhalte anderer Hersteller wurden übernommen.

## 1. Die Plugins im Überblick

| Plugin | Was es ist | Stärken | Schwächen laut Tests / Nutzern |
|---|---|---|---|
| **Rhythmizer Ultra** (Futurephonic) | MIDI-Zufallsgenerator: gehaltene Note → neue Sequenz. Reiter Rhythmus (16tel-Basis, Groove-Wahrscheinlichkeiten für 8tel/4tel/Halbe, Dichte, Shuffle), Melodie (Skala, Wahrscheinlichkeit, Schritte), Gate- und Velocity-Zufall, Poly Stack, Loop. | Sehr schneller Weg zu Psy-Leads und Basslines; wenige Regler; Loop hält einen guten Durchlauf fest. | SOS: eher ein „musikalischer Anstoß“ als ein Werkzeug für ganze Parts; Ergebnis ist Zufall in Echtzeit, man nimmt auf und sucht die guten Stellen heraus. |
| **Scaler 3** | Akkord- und Songwriting-Umgebung: Browser (860 Akkord-Sets, 929 Motions), Create (Quintenkreis, Modulation, Explore, Colors, Sketch), Arrange mit MIDI-Editor und Mixer, lädt Instrumente und Effekte. | Riesige Inhalte, mehrere Arbeitswege, gut zum Lernen, eigenständiger Skizzenblock. | MusicTech: „quite technical“, ein zusätzlicher Schritt in der Kette. Forum: doppelt bis viermal so viele Klicks wie Scaler 2, kleine unbeschriftete Symbole, uneinheitliche Bedienung (ziehen hier, Pfeile dort), Tooltips versteckt und standardmäßig aus, dunkles Design schwer lesbar, ein gemeldeter Absturz beim Speichern mit Fremd-Plugin. |
| **Cthulhu** (Xfer) | Akkord-Speicher (eine Taste = ein Akkord) plus Arpeggiator. | Günstig, schnell, sehr direkt; Arp mit Muster-Zeichnen **(Vorwissen)**. | Alt, kaum Updates, keine Harmonie-Hilfe über die Presets hinaus **(Vorwissen)**. |
| **InstaChord 2** (W.A. Production) | Akkorde aus einer Taste, 60+ Akkordformen mit Lagen/Umkehrungen, bis 24 Akkorde per Taste, 5 Spiel-/Halte-Modi, Pattern-Sequenzer. | „Gitarren-Griff“-Bedienung: eine Hand wählt den Akkord, die andere schlägt an **(Vorwissen)**. | Schlechter bewertet als Cthulhu (7,4 gegen 8,4 in der gelesenen Übersicht), keine Generierung. |
| **Captain Plugins** (Mixed In Key) | Chords (Tonart + Skala, Song-Abschnitte Verse/Pre/Chorus/Drop, Rhythmus, Strum, Swing), Deep (Bass folgt den Akkorden), Melody, Play (Akkorde mit einem Finger, Aufnahme als MIDI-Clip). | Die Plugins sind verbunden: ändert man die Akkorde, folgen Bass und Melodie automatisch. Leicht zu bedienen. | SOS: Bass „ziemlich statisch“ (eine Note pro Akkord), Ergebnisse ähneln sich, zum Testzeitpunkt keine Noten-Bearbeitung im Plugin, braucht Internet, offiziell nur Logic/FL/Live. |
| **Orb Producer Suite 3** | Vier Plugins (Akkorde, Melodie, Bass, Arpeggio), KI-Vorschläge. | Schnell ganze Ideen; Regler wie Komplexität und Dichte **(Vorwissen)**. | KVR-Forum: Ändern der Taktlänge würfelt den Akkord neu; Regler hin und zurück stellt die alte Melodie nicht wieder her; Wunsch nach „Takt sperren“ und Thema kopieren; Support schwer erreichbar. |
| **HY-RPE2 / HY-SEQ32** (HY-Plugins) | 8-Spur-MIDI-Sequenzer mit Raster- und Euklid-Engine, Modulationsquellen und -ziele, Skalen-Sperre, MIDI-Kanal pro Spur. | Sehr flexibel, Entwickler antwortet schnell. | Euklid-Oberfläche „voll und einschüchternd“, Wunsch nach Skins und klarerer Grafik; unklar, welche Note bei Überlagerung gewinnt. |

## 2. Vergleichsmatrix (Stand dieses Zweigs)

| Thema | Beste Lösung am Markt | FractalKeys heute | Bewertung |
|---|---|---|---|
| Psy/Hitech-Lead aus einer Note | Rhythmizer: Groove-Wahrscheinlichkeiten, Dichte, Loop | Lead nach Block-Methode (7 Stufen), Kick-Regel, Schere, Variation, Sperren, MIDI-Modifier (Länge/Velocity wie Cubase), JAM-Loop | **gleichwertig bis besser**: Ergebnis steht als editierbares Pattern in der Pianoroll und lässt sich in die DAW ziehen – Rhythmizer erzeugt nur Zufall in Echtzeit. |
| Bassline, die sich über den Track entwickelt | Captain Deep: statisch | 274 Bassline-Presets, Bass-Evolve (fein dosiert, Vorgeschmack), Home (tonhöhenstabil), Bass folgt der Akkordfolge | **FractalKeys besser** |
| Reproduzierbarkeit | Orb: Regler zurück ≠ altes Ergebnis | Seed-basiert, Rückgängig überall, gesperrte Noten bleiben | **FractalKeys besser** |
| Akkorde finden | Scaler 3: 860 Sets, Explore, Quintenkreis, Vorschläge | Ideen-Karten nach Genre/Stimmung, Akkorde der Tonart, Explore, Quintenkreis, „Was passt als Nächstes?“, Bibliothek (126 Einträge) | **Scaler besser im Umfang**, FractalKeys übersichtlicher (2 Seiten). |
| Spielweisen (Motions) | Scaler 3: 929 Motions | Motions-Browser, Rhythmen, Strum, ARP | **Scaler deutlich mehr Inhalt** |
| Voicing / Stimmführung | Scaler „Colors“ | Voice Leading, Voicing „Intelligent“ (Farbe/Breite/Glätte) – **war unter Windows wirkungslos, in dieser Runde repariert** | gleichwertig, jetzt auf beiden Plattformen |
| Euklid / Geometrie | HY-RPE2: Euklid-Engine mit Orbit-Grafik | Seite GEOMETRIE: Formen auf dem Kreis, zweite Form, Drehung pro Takt, Schwerkraft auf den Grundton, Ball-Fill | **eigenständig**: HY hat mehr Spuren, FractalKeys verbindet den Rhythmus mit einer Tonhöhen-Physik und schreibt direkt ins Pattern. |
| Modulation | HY-RPE2, Serum | 4 LFOs, Matrix, bipolar/unipolar, alle Regler als Ziel | gleichwertig |
| Instrumente im Plugin laden | Scaler 3: ja, mit Mixer | vorhanden, laut Lucas noch nicht zuverlässig; am 17.12. „wahrscheinlich doch nicht gewünscht“ | Scaler besser – bewusst nicht weiterverfolgt |
| Bedienung | Captain: am einfachsten | Viele Seiten und Regler; Scaler-3-Kritik (viele Klicks, versteckte Tooltips) trifft FractalKeys teilweise nicht: Tooltips sind standardmäßig an | Mittelfeld |
| Verbundene Module | Captain: Akkorde ↔ Bass ↔ Melodie | ZUSAMMENSPIEL (Bass folgt der Akkordfolge, Lead-Partner, Kick-Raster, Energie) in **einem** Plugin | **FractalKeys besser** (kein zweites Plugin nötig) |
| DAW-Unterstützung | Captain: offiziell 3 DAWs | VST3 Windows/Mac, AU; Cubase und Ableton als Zielhosts | gleichwertig |

## 3. Was sich sinnvoll übernehmen lässt (nur als Konzept)

1. **Rhythmizer – „Loop“-Gedanke weiterziehen:** Ein guter zufälliger Durchlauf wird festgehalten. FractalKeys hat das als JAM-Loop; der Weg „Loop festhalten → als Pattern in die Pianoroll übernehmen“ fehlt noch.
2. **Captain – Song-Abschnitte:** Verse/Pre/Chorus/Drop als feste Ebene. FractalKeys hat Abschnitte A–D nur auf der Akkordseite; für Lead und Bassline gibt es das nicht.
3. **Orb-Nutzerwunsch „Takt sperren“:** in FractalKeys schon vorhanden (Noten sperren) – ein Sperren ganzer Takte per Klick auf die Taktnummer wäre die schnellere Variante.
4. **HY-RPE2 – mehrere Spuren mit eigener Länge:** Die Seite GEOMETRIE hat zwei Formen auf demselben 16er-Kreis; Formen mit eigener Kreisgröße (z. B. 12 gegen 16) würden echte Polymeter ergeben.
5. **Scaler 3 – Inhalte:** Der Abstand liegt bei Menge und Qualität der Motions und Akkord-Sets, nicht bei der Technik.

## 4. Was nicht zu FractalKeys passt

- Scaler-3-Mixer und eigener Mini-DAW-Teil: macht das Plugin schwer und doppelt die DAW.
- Online-Zwang wie bei Captain.
- KI-Vorschläge ohne Reproduzierbarkeit wie bei Orb – widerspricht dem Grundsatz „gleiche Einstellung = gleiches Ergebnis“.

## 5. Grenzen dieser Recherche

- Keine eigenen Hörtests der Konkurrenz, keine CPU-Messungen der Konkurrenz (in den gelesenen Quellen stehen dazu keine Zahlen).
- Für Cthulhu, InstaChord und Orb lieferten die heute erreichbaren Seiten nur wenig; diese Zeilen stützen sich teils auf Vorwissen und sind so gekennzeichnet.

## Quellen

- [Sound On Sound – Futurephonic Rhythmizer Ultra](https://www.soundonsound.com/reviews/futurephonic-rhythmizer-ultra?amp)
- [MusicTech – Scaler 3 Review](https://musictech.com/reviews/plug-ins/scaler-3-review/)
- [Scaler-Forum – My general impression about SC3](https://forum.scalermusic.com/t/my-general-impression-about-sc3/20478)
- [Dubspot – Cthulhu vs InstaChord 2](https://blog.dubspot.com/plugins/compare/cthulhu-vs-instachord-2)
- [Sound On Sound – Mixed In Key Captain Plug-ins](https://www.soundonsound.com/reviews/mixed-key-captain-plug-ins)
- [KVR-Forum – Introducing Orb Producer Suite plugins](https://www.kvraudio.com/forum/viewtopic.php?p=8216864)
- [KVR – HY-RPE2 Reviews](https://www.kvraudio.com/product/hy-rpe2-by-hy-plugins/reviews)
