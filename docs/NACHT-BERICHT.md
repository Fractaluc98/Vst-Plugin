# Nachtbericht 10.12.2026 (dev/engine)

Laufender Bericht der autonomen Nachtarbeit. Nach jedem Paket aktualisiert. `main` und die offiziellen Downloads sind unberührt.

## Branches
| Branch | Basis | Inhalt | Status |
|---|---|---|---|
| `feature/stability` | dev/engine `0b79890` | Speicheranforderungen im Audio-Thread entfernt | in dev/engine übernommen (`cfcdc75`) |
| `feature/reise-tempo` | feature/stability | Stern-Reise: Tempo halten, Kapitel verlängern | in dev/engine übernommen (`5440083`) |

## Paket 1 – Stabilität (abgeschlossen, lokal geprüft)

**Ursache gefunden** (lokale Messung mit Aufrufstapeln je Speicheranforderung, nur lokales Werkzeug, nicht eingecheckt):
- ARP: `currentArpSettings()` baute pro Block 16 × 7 Parameternamen als Text („arpS3A“ …) → 112+ Anforderungen.
- STIMMEN: `voiceSettings()`/`voiceGlobals()` bauten „v1On“ … pro Block als Text.
- Akkordfolge: `runProgression()` legte mit `getProgression()` pro Block eine neue Liste an.

**Behebung** (`cfcdc75`): Parameter-Zeiger einmal im Konstruktor auflösen (wie schon bei den LFOs), Akkordfolge in einen vorab reservierten Puffer lesen. Es werden dieselben Werte gelesen, LFO-Modulation wirkt über `modulatedRaw` wie bisher.

**Messung** (lokal, `--bench`, 2000 Blöcke à 512 Samples, 48 kHz, 140 BPM):

| Szenario | Alloc/Block vorher | nachher | Mittel µs vorher | nachher |
|---|---|---|---|---|
| AKKORDE mit Folge + ARP | 147 | 0,74 | 17,8 | 4,7 |
| STIMMEN (5 Stimmen) | 172 | 2,5 | 18 | 4,5 |
| KOSMOS | 14,7 | 14,7 (unverändert, s. offen) | 5 | 4,8 |

**Tests:** REGDUMP alter Stand gegen neuen Stand (beide Linux) byte-identisch · MIDI-Tests 218/218 bestanden.

**Ableton-Absturz 01:10:** Kein Bericht im Ordner „Fractalkeys Project“ gefunden (Stand 01:55). Ohne Bericht keine belastbare Ursache. Plausibler Zusammenhang: Speicheranforderungen im Audio-Thread können bei hoher Last zu Aussetzern führen, ein Absturz lässt sich damit aber nicht belegen.

## Paket 2 – Stern-Reise „Tempo halten, verlängern“ (abgeschlossen, lokal geprüft)

`5440083`: Bei fester Kapitel-Länge (1/2/4/8 Takte) wurde jedes Kapitel bisher in diese Länge gestaucht. Jetzt gilt immer das Reise-Tempo; kurze Kapitel werden aufgefüllt, dichte auf das nächste Vielfache der Länge verlängert. Kein Ton wird abgeschnitten. „Natürlich“ unverändert.

- Bewusste Verhaltensänderung (freigegeben): REGDUMP `kosmos.reise` und `reise.chaos` neu (beide nutzen feste Kapitel-Länge). Alle anderen Zeilen identisch. Die Linux-Werte dieser beiden Zeilen waren bisher identisch mit Mac, daher wurden die neuen Linux-Werte in `tests/regression/referenz.txt` übernommen – CI prüft auf dem Mac.
- Tests: `journey_test` angepasst (Kapitel = Vielfaches der Länge, Abstände wie Natürlich), neuer MIDI-Test (180 BPM, 1/8, Kapitel 1 und 4 Takte → 0,500 Schläge). Alle 60 Kern-Tests und alle MIDI-Tests bestanden.
- Tooltip „Länge pro Kapitel“ beschreibt das neue Verhalten.

## CI / Test-Download
- 02:05 Test-Build für `dev/engine` `5440083` gestartet (workflow_dispatch). Ergebnis: siehe nächster Eintrag.

## Offen
- KOSMOS: ~15 kleine Anforderungen pro Block (`musterSequence` liefert pro Schritt einen neuen Vektor). CPU unkritisch (4,8 µs). Behebung erfordert Signaturänderung im Muster-Kern → später, eigener Branch.
- Ableton-Absturz: Bericht nötig.
