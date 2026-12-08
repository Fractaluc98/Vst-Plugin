# Nachtprotokoll 8./9. Dezember 2026

## Erledigt in dieser Nacht
- **Hitech-Glitch** (Liste 2, Punkt 7) nach der Vorlage `Hitech_16.mid` gebaut: Taste HITECH (nur Bassline), 64stel-Rolls mit durchgehender Velocity-Rampe 15 → 106, Triller mit oberem Nachbarton, Format v5 nur bei Nutzung. Kern-Test und MIDI-Test, Ergebnis siehe Build.
- **Entwurf D1.1 „Hardware-Stil“** (nur Bilder, kein Code): `docs/design-vorschlag/entwurf-hardware.html`, 10 Seiten als Bilder im Chat.

## Offene Fragen und Entscheidungen
| Frage | Meine Annahme bis zur Antwort | Was davon abhängt |
|---|---|---|
| Stilrichtung für D3: Hardware-Stil (Entwurf D1.1) als neuer Standard? Die Antwort im Fragebogen war der Hinweis auf die MIDI-Datei, nicht die Stilwahl. | Nichts gebaut; D3 wartet. | Ganzer D3-Umbau (Farben, Regler-Zeichnung, Flächen). |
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
