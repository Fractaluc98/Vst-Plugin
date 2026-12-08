# FractalKeys – Langfristige Vision: Abgleich mit der bestehenden Architektur

Stand 9.12.2026. Nur Analyse, **kein Code geändert**. Grundlage: Visionsdokument „The Infinite Musical Instrument“ (vom Nutzer, 9.12.).
Kennzeichnung: ✅ vorhanden · 🟡 teilweise / Grundlage da · ⬜ nur Vision.

## 1. Was schon eine gute Grundlage ist

**Getrennter Musik-Kern.** Alle musikalischen Module liegen in `src/core/` als reines C++ ohne JUCE: 34 Dateien, mit eigenen Tests (`tests/`, 46 Dateien). Damit ist die in Abschnitt 15 geforderte Trennung von Musiklogik, Oberfläche und MIDI-Ausgabe im Kern bereits umgesetzt.

**Reproduzierbarkeit.**
- Zufall ist mit festen Startwerten (Seed) gesteuert, dazu kommt der zustandslose Hash in `Density.h`.
- Ein Regressionstest (REGDUMP) prüft bei jedem Build, ob bestehende Ergebnisse gleich bleiben.

**Stabile Erweiterung.** Neue Parameter werden nur hinten angehängt. Neue Funktionen sind abschaltbar und standardmäßig aus. Das Speicherformat hat Versionen (Pattern v5 nur bei Nutzung). Das ist die nötige Disziplin für die vielen späteren Module.

| Visions-Bereich | Heute vorhanden | Status |
|---|---|---|
| Music Theory Engine | `Theory.h`, `Scales.h` (Skalen, Modi, Tasten-Mapping, Akkorde), `ChordDetect.h` | ✅ Grundlage |
| Melody Engine | `Pattern.h` (Würfeln), `LeadBlocks.h`, `LeadVary.h`, `Transform.h`, `Melody.h` (Import, Tonart-Erkennung) | 🟡 Hitech/Psy-geprägt |
| Harmony Engine | `Harmony.h`, `HarmonyStyles.h` (Styles, Spannung, Smart Mutation), `ChordLibrary.h`, `ChordPlus.h`, `ChordFx.h`, `ChordLayer.h`, Quintenkreis | ✅ breit |
| Bass Engine | `BassStyles.h` (gelernt aus 100 Basslines), Presets, `BassDice.h`, Hitech-Glitch | ✅ für Psy/Hitech · ⬜ Walking Bass u. a. |
| Rhythm Engine | `RhythmGuards.h`, Swing, Ratchets, `StepArp.h`, Polymeter in `Voices.h` | 🟡 · ⬜ Taktarten, Microtiming |
| Counterpoint Engine | `Voices.h` / `VoiceEngine.h` (5 Stimmen, hören aufeinander), Lead-Partner in `Relations.h` | 🟡 · ⬜ echte Stimmführungsregeln |
| Expression Engine | Velocity (Lead, ARP-Steps, Hitech-Rampe), Gate/Staccato, Akzente, LFO/Matrix | 🟡 |
| Fractal Engine | `Geometry.h`, `Muster.h`, `MusterPlay.h`, `Helix.h`, `Journey.h` (Stern-Reise), KOSMOS | ✅ Alleinstellungsmerkmal |
| Zusammenspiel der Engines | `Relations.h` (Kick, Akkord-Grundton, Duo, Energie) | 🟡 erster Baustein |
| Musical DNA | Tonart-Erkennung, Akkord-Erkennung, `noteCount`, Dichte | 🟡 Einzelteile, keine DNA-Struktur |
| Evolution (Evolve / Mutate / Transform / Variation) | Transform, LeadVary, Smart Mutation, ARP-Evolve, „Entwicklung“-Regler | 🟡 |
| Musical Conversation | `Dialog.h` (hört zu, antwortet) | 🟡 |
| Composer Mode | Generator-Zentrale (13 Generatoren), Stern-Reise, Export mit mehreren Spuren (`MidiExport.h`) | 🟡 |
| Infinite Variations (Verzweigung, Rückkehr) | Rückgängig im Generator, Variationen A/B | 🟡 · ⬜ Versionsbaum |
| Ideenbibliothek | Presets, Akkord-Library, MIDI-Import | 🟡 · ⬜ eigene Motiv-Bibliothek |
| Genre Intelligence / Fusion | Harmony Styles, Bass-Stile (nur Psy-Welt) | ⬜ |
| Music History Explorer | – | ⬜ |
| Discovery-Modus | Tooltips, KOSMOS-Bilder | ⬜ |
| Visuelle Identität / Skins | Design-System (`Design.h`), Skin-Objekt, Hardware-Stil (D3) | ✅ begonnen |

## 2. Erkennbare Architekturkonflikte
1. **Kein gemeinsames Notenformat zwischen den Engines.**
   - Pattern, ArpEvent, Reise-Noten, Stimmen und Akkord-Ebene haben jeweils eigene Typen.
   - Damit Engines miteinander reden können (Gegenmelodie zur Bassline, DNA einer beliebigen Idee), braucht es ein neutrales Format, etwa „Phrase“: Liste von Noten mit Start, Länge, Tonhöhe bzw. Stufe, Velocity und Stimme.
   - Bestehende Typen würden nur *übersetzt*, nicht ersetzt.
2. **Raster im Pattern.**
   - `Pattern` ist ein einstimmiges Raster mit festen Steps pro Beat.
   - Andere Taktarten, Triolen-Feeling und Microtiming passen da nicht hinein.
   - Das Phrase-Format sollte deshalb freie Zeitpositionen erlauben; das bestehende Raster bleibt für die bestehenden Funktionen.
3. **Großer Prozessor.**
   - `PluginProcessor.cpp` hat etwa 5800 Zeilen, Ablaufsteuerung und Verdrahtung aller Module liegen dort.
   - Neue Engines sollten über eine schmale Schnittstelle andocken (Eingabe: Kontext wie Skala, Akkord am Beat, Energie, andere Stimmen; Ausgabe: Phrase), statt den Prozessor weiter wachsen zu lassen.
   - Das ist kein Umbau des Bestehenden, nur eine Regel für Neues.
4. **Anzahl der Parameter.**
   - Jede Funktion hängt Host-Parameter an. Bei Genre-, DNA- und Composer-Modulen würden es sehr viele.
   - Vorschlag: Musikalische Einstellungen ohne Automationsbedarf im Plugin-Zustand speichern (versioniert) statt als Host-Parameter.
5. **Genres und Theorie.**
   - Die Skalen- und Stufenlogik ist gut, aber auf Tonleitern und Modi ausgerichtet.
   - Jazz-Harmonik (Akkordskalen, Tensions), Atonalität (Zwölftonreihen) und Mikrotonalität bräuchten Erweiterungen in `Theory.h`.
   - Diese müssen neben dem Bestehenden stehen und dürfen nichts verändern.
6. **Echtzeit und CPU.**
   - Aufwendige Analysen (DNA, Komposition) dürfen nicht im Audio-Thread laufen.
   - Heute geschieht Würfeln und Erzeugen meist auf Tastendruck. Das sollte Regel bleiben: Berechnung im Hintergrund, Audio-Thread spielt nur fertige Phrasen.
7. **KI und Cloud.** Nichts Bestehendes hängt von einem Netz ab. Das sollte für alle Grundfunktionen so bleiben (Vision Abschnitt 15).

## 3. Technische Voraussetzungen (Fundament, vor den großen Modulen)
1. Neutrales **Phrase-Format** mit Übersetzern von und zu Pattern, ArpEvent und den Reise-Noten (rein C++, mit Tests).
2. **Musikalischer Kontext** als ein Objekt: Skala, Akkord pro Beat, Energie, Taktart, andere Stimmen. `Relations.h` ist der Anfang davon.
3. **Engine-Schnittstelle:** erzeugen, variieren und analysieren, jeweils mit Kontext und Seed, zurück kommt eine Phrase.
4. **DNA-Analyse** als reine Funktion von Phrase zu Eigenschaften. Sie wäre auch ohne Oberfläche testbar.
5. **Versionsbaum** für Ideen, als Erweiterung des bestehenden Rückgängig-Systems.
6. Zustand für viele Einstellungen außerhalb der Host-Parameter.

## 4. Einordnung in die aktuelle Arbeit
- Die laufenden Phasen (D3-Design, Schluss-Prüfung Phase 9) sind **Vision-Phase 1 „Professional Musical Instrument“**. Daran ändert sich nichts.
- Nichts aus Abschnitt 3 wird ohne gemeinsame Priorisierung gebaut. Sinnvoller Einstieg danach wäre das Phrase-Format mit DNA-Analyse: klein, gut testbar, und fast jede spätere Engine hängt daran.
- Für den Music History Explorer gilt: nur Prinzipien und Techniken, keine Werke nachbauen.
