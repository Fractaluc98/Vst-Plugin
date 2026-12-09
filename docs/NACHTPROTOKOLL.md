# Nachtprotokoll 8./9. Dezember 2026

## Erledigt in dieser Nacht
- **Hitech-Glitch** (Liste 2, Punkt 7) nach der Vorlage `Hitech_16.mid` gebaut: Taste HITECH (nur Bassline), 64stel-Rolls mit durchgehender Velocity-Rampe 15 → 106, Triller mit oberem Nachbarton, Format v5 nur bei Nutzung. Build: Windows ✅, MIDI-Tests ✅ (64stel-Rolls mit Rampe, keine hängenden Noten), REGDUMP identisch mit Referenz ✅. Hörtest steht aus.
- **Entwurf D1.1 „Hardware-Stil“** (nur Bilder, kein Code): `docs/design-vorschlag/entwurf-hardware.html`, 10 Seiten als Bilder im Chat.

## Offene Fragen und Entscheidungen
| Frage | Meine Annahme bis zur Antwort | Was davon abhängt |
|---|---|---|
| ~~Stilrichtung für D3~~ **Entschieden 9.12. 00:08:** Hardware-Stil (Entwurf D1.1) ist freigegeben als Grundlage für D3; spätere Änderungen möglich. | – | D3 kann starten; Design-Werte zentral halten, damit spätere Änderungen und Skins billig bleiben. |
| Hitech-Glitch: Trifft der Klang deine Vorlage? | Rhythmus, Rampe und Triller wie in der Datei; Triller-Häufigkeit am Takt-/Phrasenende geschätzt. | Feinabstimmung der Häufigkeiten. |
| Bild „Akkordfolge hell“ (23:43) | Als irrtümlich gesendet behandelt, nicht verwendet. | – |

## Bereits entschieden (Fragebogen 8.12., „alle Empfehlungen“)
MIDI-Anzeige IN/OUT ja · kein Animationen-Schalter · ZUSAMMENSPIEL in die Kopfzeile · Generator-Zentrale und Reise 2.0 bleiben versteckt · KOSMOS-Bilder bleiben bunt · LFOs in Abstufungen der Modulationsfarbe · Matrix-Spalten Quelle · Ziel · Stärke · Polarität · Kurve · Skalierung · An/Aus · Löschen · Fenstergrößen 75/90/100/115/130/150 %. Skin-System später: Design-Werte in D3 umschaltbar anlegen.

## D3-Vorbereitung (Plan, nichts gebaut)
1. Design-Werte als umschaltbares Objekt (Grundlage Skin-System), Standard-Skin = freigegebener Stil.
2. Kopfzeile: MIDI-Anzeige, Dichte, ZUSAMMENSPIEL, INIT, PANIC; Fenstergrößen.
3. GENERATOR: Pattern Live als Zeile mit Listen/Zahlfeldern; Werkzeugleiste (Würfeln, Glitch, HITECH, Fill, Flat); Regler-Reihe mit „Mehr“.
4. KOSMOS: linke Spalte mit Akkord-Ebene neu gliedern; Kosmos-Spieler als feste Leiste.
5. AKKORDE: größerer Voicing-Kosmos mit eigenem Bereich; Easy/Expert.
6. MATRIX: feste Spalten wie entschieden.
7. ARP/LFO-Leisten: Höhe für VELOCITY-Zeile, LFO-Editor nach Entwurf.
8. DIALOG, STIMMEN, EINSTELLUNGEN nach Entwurf; Infoleiste zeigt bei Bassline 100 %.

## D3 begonnen (nach Freigabe 00:08)
- **Schritt 1** `f05a553`: Alle Farben in `Design::Skin` gebündelt (Grundlage Skin-System). Optik unverändert.
- **Schritt 2** `730ef95`: Hardware-Stil „Graphit“ ist Standard-Skin: gebürstetes Metall, gewölbte Kopfzeile, gravierte Bereiche mit Eck-Markierung, gefräste 3D-Regler mit Display-Bogen, Metall-Taster, LEDs statt Häkchen, eingelassene Menüs, Reiter mit warmer Linie. Nur Optik (`Design::hw()`-Zweige), der flache Stil bleibt als Skin erhalten.
  - CI: Build ✅, MIDI-Tests ✅, REGDUMP identisch ✅, Screenshots angesehen (GENERATOR, KOSMOS): Stil greift auf allen Seiten.
  - Hinweis: Durch einen zu frühen Push wurde der CI-Lauf des reinen Doku-Commits `d694769` abgebrochen. Folgenlos, der nächste Lauf hat alles neu gebaut.
- **Schritt 3**: Werte unter Reglern als Display-Schrift in Cyan ohne Rahmen (eigenes `drawLabel` für Drehregler im Hardware-Stil). CI ✅, REGDUMP identisch ✅, Screenshot geprüft.
- **Analyse Vision** in `docs/VISION.md` (nur Doku).
- **Schritt 4** (9.12. früh): Kopfzeile – ZUSAMMENSPIEL auf allen Seiten neben INIT, MIDI-Anzeige IN/OUT (leuchtet bei ein-/ausgehenden Noten), Fenstergrößen 75/90/100/115/130/150 %. Seitenreiter dafür schmaler.
- **Schritt 5**: Infoleiste zeigt bei Bassline die gespielte Velocity 127; LED-Fassung im Aus-Zustand sichtbar.
- **Schritt 6/6b**: Generator – Unterbereich „RHYTHMUS & TÖNE“ (Trennlinie mit Titel). Erster Versuch überlappte die Hinweiszeile, korrigiert und im Screenshot geprüft.
  - Jeweils CI ✅, MIDI-Tests ✅, REGDUMP identisch ✅. Ungeprüft: MIDI-LEDs mit echter Wiedergabe (Screenshot zeigt nur den Aus-Zustand), Fenstergrößen 75 % und 150 % im Host.
- **Schritt 7**: MATRIX-Spalten in der beschlossenen Reihenfolge Quelle · Ziel · Stärke · Polarität · Kurve · Skalierung · An/Aus · Löschen, Spaltenköpfe angepasst. Ungeprüft im Bild (kein Matrix-Screenshot im CI).
- **Schritt 8**: Design::Look und Design::panel im Hardware-Stil (EINSTELLUNGEN, ZUSAMMENSPIEL-Fenster). Screenshot EINSTELLUNGEN geprüft.
  - CI ✅, MIDI-Tests ✅, REGDUMP identisch ✅.
- **Schritt 9**: Melody-&-Chord-Library im Hardware-Stil (Metall-Gehäuse, LADEN = Hauptaktion, Schließen = Warnrolle). Ungeprüft im Bild.
- **Schritt 10**: LFO-Regler-Raster mit Abstand zwischen Wert und nächster Beschriftung. Screenshot geprüft.
- **Schritt 11**: ARP-Steps in der unteren Leiste: Zeilen werden gestaucht, wenn die Höhe nicht reicht, damit LÄNGE und VELOCITY sichtbar sind (Vollbild-ARP unverändert). Screenshot geprüft.
  - CI ✅, MIDI-Tests ✅, REGDUMP identisch ✅.
- **Schritt 12**: AKKORDE – eigener Bereich VOICING links unten: Voicing-Kosmos mit Voicing-Menü und Spread in einem Bereich (beides aus KREATIV verschoben). Umkehrung, Offene Lage und Bass dazu bleiben im AKKORD-MODUS, weil sie den Tasten-Akkord betreffen, nicht den Kosmos. Easy-Modus unverändert. CI ✅, REGDUMP identisch ✅, Screenshot geprüft.
- **Akkord-Ausbau-Idee** festgehalten in `docs/AKKORDE-AUSBAU.md` (nur Planung).
- **Schritt 13**: KOSMOS – linke Spalte als eigener eingelassener Bereich, Trennlinie vor der Akkord-Ebene. Screenshots (Stern-Reise, Kosmos-Reise, Geometrie) geprüft. CI: Design-Job brach einmal beim Hochladen ab (GitHub-Zeitüberschreitung, kein Code-Fehler), Wiederholung ✅; MIDI-Tests ✅, REGDUMP identisch ✅.
- **D3 Stand:** Hauptpunkte erledigt. Nächster Haltepunkt: Schluss-Prüfung (Phase 9) – nur nach Freigabe. Offene Frage: Akkord-Ausbau vor oder nach Phase 9?
- **Offen in D3** (nächste Schritte): Kopfzeile nach Entwurf neu ordnen (MIDI-Anzeige, ZUSAMMENSPIEL, Fenstergrößen); dann seitenweise nach Plan oben (Punkte 3–8); Infoleiste Bass 100 %.
