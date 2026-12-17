# PERFORMANCE-REPORT – CPU, Speicher, Messbank

Stand 17.12.2026, Zweig `dev/professional`.

## Messbedingungen

- Werkzeug: `FractalKeysSnapshot --bench` (echter Processor, kein Editor), 2 000 Blöcke zu 512 Samples bei 48 kHz (21 s Musik je Szenario), Host läuft mit 140 BPM, die ersten 10 Blöcke zählen nicht.
- Rechner: Linux-Container, 2 Kerne, g++ 13, Optimierung `-O1` (also eher pessimistisch; Release baut mit `-O3` und LTO).
- „CPU %“ = mittlere Rechenzeit pro Block geteilt durch die Blockdauer (10,67 ms). „Alloc/Bl.“ = Speicheranforderungen im Audio-Thread pro Block, „Alloc max“ = höchster Wert in einem Block.
- **Nicht gemessen:** RAM-Verbrauch im Host, CPU mit geöffnetem Fenster, Werte in Cubase/Ableton. Die Windows-CI führt dieselbe Messbank aus; dort liegen die sichtbaren Module bei 0,1–0,2 %.

## Ergebnis nach dem Durchgang

| Szenario | Mittel µs | 99 % µs | CPU % | Alloc/Bl. | Alloc max |
|---|---|---|---|---|---|
| Leerlauf (Generator, keine Taste) | 7,8 | 16,9 | 0,073 | 0,00 | 0 |
| Bassline Preset Hi-Tech 1 | 7,2 | 13,7 | 0,068 | 0,00 | 0 |
| Lead gewürfelt | 7,1 | 17,1 | 0,067 | 0,00 | 0 |
| GEOMETRIE (Fünfeck + Dreieck + Ball), Auto-Play | 7,2 | 15,1 | 0,067 | 0,00 | 0 |
| Lead + MIDI-Modifier LIVE + Scatter | 7,2 | 15,7 | 0,068 | 0,03 | 4 |
| Bassline + ZUSAMMENSPIEL + 2 LFOs | 8,4 | 20,9 | 0,079 | 0,00 | 1 |
| AKKORDE mit Folge + ARP | 11,0 | 22,5 | 0,103 | 0,26 | 43 |
| AKKORDE, Voicing Intelligent | 10,0 | 23,7 | 0,094 | 0,18 | 14 |
| STIMMEN (5 Stimmen) | 10,5 | 21,2 | 0,098 | 0,19 | 27 |
| *ausgeblendet:* KOSMOS | 11,6 | 23,3 | 0,109 | 14,52 | 33 |
| *ausgeblendet:* KOSMOS Torus | 11,0 | 22,1 | 0,103 | 15,47 | 32 |
| *ausgeblendet:* DIALOG Gegenstimme | 8,0 | 21,7 | 0,075 | 1,09 | 11 |
| *ausgeblendet:* MELODIE Kombination | 8,7 | 23,0 | 0,082 | 0,17 | 1 |

## Vorher / nachher – Speicheranforderungen im Audio-Thread

Die alte Messbank zählte nothrow-`new` nicht mit (damit fehlte genau der Hilfspuffer von `std::stable_sort`). Die Vorher-Zahlen sind deshalb **Untergrenzen**.

| Szenario | vorher (mind.) | nachher |
|---|---|---|
| Bassline (Pattern) | 0,14 | 0,00 |
| Lead (Pattern) | 0,10 | 0,00 |
| STIMMEN | 2,48 | 0,19 |
| Bassline + ZUSAMMENSPIEL | 0,78 | 0,00 |
| AKKORDE + ARP | 0,74 | 0,26 |

**CPU vorher/nachher:** nicht sauber vergleichbar. Die Vorher-Messung lief, während parallel ein Build den Rechner auslastete (0,21 % statt 0,07 % im Leerlauf). Aus dem Code heraus ist keine Änderung dabei, die mehr rechnet; das Einfügesortieren arbeitet auf wenigen, meist schon sortierten Ereignissen.

## Was offen ist

- AKKORDE: beim Akkordwechsel noch bis zu 43 Anforderungen in einem Block (`harmony::hits`, `voiceLead`, Arp-Vorrat). Im Mittel 0,26 pro Block.
- MIDI-Modifier LIVE: einmal pro Pattern-Durchlauf wird das Pattern kopiert (bis zu 4 Anforderungen).
- STIMMEN: `voices::evolve` → `dialog::nextNote` fordert bei der Entwicklung einer Stimme Speicher an.
- Ausgeblendete Module: unverändert.
