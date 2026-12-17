# RELEASE-NOTES – Änderungen gegenüber dem stabilen Stand

Zweig `dev/professional`, 17.12.2026. Vergleich: `main` (Release 10.12.2026) und `dev/lead-studio` (Stand 17.12. nachmittags, Build 276).

## Neu gegenüber Build 276 (`dev/lead-studio`)

**Behoben**
- Akkordseite unter Windows: Voicing „Intelligent“ (Farbe · Breite · Glätte) und „Voice Leading streng“ wirken jetzt (vorher ohne Wirkung, live ≠ MIDI-Clip).
- Scatter (MIDI-Modifier / JAM): keine hängenden Noten mehr bei sehr kurzen Noten; Bypass beendet auch verzögerte Noten.
- ARP auf der Akkordseite und im Noten-Modus spielt die Akkordtöne bzw. die gehaltenen Töne. Richtung und Oktaven wirken wieder. **Hörbare Änderung:** vorher lief eine Quarten-Kette durch alle zwölf Töne.
- Rhythmus „Reggae-Skank“ bleibt bei kurzen Akkorden nicht mehr stumm.
- Kein Speicher-Anfordern mehr im Audio-Thread beim Sortieren der MIDI-Ereignisse, im ARP, in STIMMEN und bei „Bass folgt der Akkordfolge“.

**Oberfläche**
- Neuer Skin **Obsidian Gold** (EINSTELLUNGEN › Oberfläche › Skin).
- Überschriften mit Umlauten korrekt groß („HÖREN“).
- ARP-Leiste: Zeile VORSCHAU vollständig sichtbar.
- Generator: Wert „7 Alles 16tel“ nicht mehr abgeschnitten.
- Akkordseite: „+“ liegt nicht mehr über dem ARP-Hinweis; die Einführung erscheint nur noch einmal pro Installation.

**Unter der Haube**
- Alle 75 Kern-Tests laufen wieder und bei jedem Build automatisch.
- Neue Prüfungen: Host-Stress (Blockgrößen 1–2048, Tempowechsel, Stop/Start, Sprung, Bypass, Modul- und Preset-Wechsel), JAM-Fuzz, ARP-Probe.
- Messbank zählt jetzt alle Speicheranforderungen.

## Neu gegenüber `main` (zusätzlich, aus `dev/lead-studio`)

- Seite **GEOMETRIE**: Formen auf dem Kreis (Rhythmus), Schwerkraft (Töne), Ball (Fill).
- **Grundton = Clip-Note**: G1 im Cubase-Clip → Pattern in G ab G1.
- Lead: Block-Methode mit 7 Stufen, Kick-Regel, Schere, Variation-Regler, Sperren beim Würfeln.
- **MIDI-Modifier** (Random Länge/Velocity wie Cubase, Scatter, Raster 1/32).
- Akkordseite neu (FOLGE / SPIELEN), Motions, Bibliothek, Voicing Intelligent, 64 Akkorde.
- Bass-Evolve, Lock-Taste, LFO auf alle Regler, JAM.
- Serum-artiger Look mit Skins; KOSMOS, DIALOG, MELODIE ausgeblendet.
- Loop: sauberer Schnitt am Loop-Sprung, MIDI-Log schreibt die Ausgabe mit.

## Verhaltensänderungen, die du hören kannst

1. **ARP** (siehe oben). Wer das alte „Stern“-Muster im ARP wollte: es läuft weiter im (ausgeblendeten) KOSMOS-Modul.
2. **Voicing Intelligent unter Windows** klingt jetzt wie auf dem Mac – Projekte, die es unter Windows benutzt haben, klingen dadurch anders (vorher wirkungslos).
3. **Skank bei 1-Beat-Akkorden** klingt jetzt (Offbeat).

## Bekannte offene Punkte

- **Loop-Aussetzer in Cubase:** nicht nachgestellt, Ursache weiter unbekannt. Bitte beim nächsten Auftreten `Dokumente/FractalKeys/MIDI-Log.txt` schicken und dazusagen, ob Scatter an war.
- Kein Test in Cubase oder Ableton von meiner Seite.
- Psy-Genres der Akkord-Ideen passen nicht gut zu Dur-Tonarten; Statistik-Genres wiederholen sich schnell (MUSICAL-QUALITY-REPORT.md).
- AKKORDE: beim Akkordwechsel noch einzelne Speicheranforderungen.
- Ausgeblendete Module unverändert (dort Unterschiede Windows/Linux in 9 Regressions-Zeilen).
