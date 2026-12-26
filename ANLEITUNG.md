# FractalKeys (by Fractaluc) – Anleitung

FractalKeys ist ein Lead-Werkzeug für Hitech und Psytrance. Es sitzt zwischen deinem Keyboard und deinem Synth (Serum, Vital, …) und sorgt dafür, dass immer die musikalisch richtigen Noten gespielt werden.

## Installation

**Windows:** Kopiere den Ordner `FractalKeys.vst3` nach
`C:\Program Files\Common Files\VST3`

**Mac:** Kopiere `FractalKeys.vst3` nach `~/Library/Audio/Plug-Ins/VST3`
(und `FractalKeys.component` nach `~/Library/Audio/Plug-Ins/Components` für Logic/Ableton).
Weil das Plugin nicht bei Apple registriert ist, beim ersten Mal ggf. im Terminal:
`xattr -cr ~/Library/Audio/Plug-Ins/VST3/FractalKeys.vst3`

Danach in Cubase: **Studio → VST-PlugIn-Manager → Neu scannen** (oder Cubase neu starten).

## Einrichtung in Cubase (einmalig)

1. **Spur 1 – FractalKeys:** Neue Instrumentenspur mit **FractalKeys** anlegen. Dein Keyboard spielt auf diese Spur (Spur auswählen bzw. Monitor an).
2. **Spur 2 – dein Synth:** Neue Instrumentenspur mit z. B. **Serum** anlegen.
3. Bei Spur 2 im Inspector den **MIDI-Eingang** von „All MIDI Inputs“ auf **„FractalKeys“** umstellen.
4. Bei Spur 2 **Monitor** (Lautsprecher-Symbol) einschalten.

Jetzt spielst du auf dem Keyboard, FractalKeys korrigiert bzw. erzeugt die Noten, und Serum spielt sie.
**Aufnehmen:** Auf Spur 2 aufnehmen – dort landen die fertigen, korrigierten Noten.

**Hängt doch mal ein Ton?** Rechts in der Seitenleiste auf **PANIC** klicken – alle Noten aus.
FractalKeys beendet außerdem selbst jede Note, die keine Taste und kein Sequencer-Schritt mehr hält.
Falls es trotzdem hakt: in Cubase unter *Studio-Einstellungen → VST → Plug-ins* „VST3-Plug-in-Verarbeitung unterbrechen, wenn keine Audiosignale empfangen werden“ ausschalten.

Tipp: Mit **Vorhören** oben rechts hat FractalKeys einen eingebauten einfachen Sound, damit du auch ohne zweite Spur etwas hörst.

## Aufbau (neu): Seiten oben, Leiste unten
Oben: **GENERATOR · KOSMOS · DIALOG · STIMMEN**.
Unten auf **jeder** Seite (wie in Serum): **ARP ▴ · LFO ▴ · AKKORDE ▴** – anklicken klappt auf, nochmal klicken klappt zu.
Rechts unten liegen die vier **LFO-Griffe** (LFO 1–4).

### LFO & Modulation (wie in Serum)
**Zuweisen:** LFO-Griff (unten rechts) auf einen beliebigen Regler ziehen – oder Rechtsklick auf den Regler → „Modulieren mit“.
Ein LFO darf viele Regler steuern, ein Regler mehrere LFOs bekommen (16 Verbindungen).
**Am Regler:** farbige Ringe zeigen Quelle (LFO 1 blau, 2 pink, 3 grün, 4 orange), Bereich und Bewegung; gestrichelt = Bypass.
**Alt + ziehen** am Regler = Modulationsstärke (auch negativ).
**Rechtsklick** auf einen modulierten Regler: pro LFO Bypass · Entfernen · Stärke bearbeiten · In Matrix zeigen · Quelle ändern · Zum LFO,
dazu „Alle bypassen“ und „Alle Modulationen entfernen“.

**LFO-Fenster** (Leiste unten → LFO): links die 4 LFOs (Doppelklick = umbenennen, Power = an/aus, Kopieren/Einfügen/Reset/Presets),
Mitte die große Kurve, rechts alle Regler.
- Form: Sinus, Dreieck, Säge auf/ab, Rechteck, Puls (Breite), Sample & Hold, Zufall weich, Sample & Glide, Zufall gestuft, Rauschen, Exponentiell, Logarithmisch, Fibonacci, **Eigene Kurve**
- Eigene Kurve: Klick = Punkt setzen, Punkt ziehen (Shift = Raster), Doppelklick = löschen, Rechtsklick = Linear / Weich / Stufe; „Stift“ = frei malen;
  Spiegeln, Invertieren, Umkehren, Wiederholen. Andere Form anklicken = wird zur eigenen Kurve.
- Modus: Frei (zum Song) · Pro Taste · One Shot · Frei laufend.  **Hz** an = Hertz-Regler, aus = **Tempo** in Notenwerten (1/1 … 1/64, punktiert, Triolen, mit dem Host-Tempo).
- **Unipolar** (0…+1) oder bipolar (−1…+1), Depth, Offset, Phase (0–360°), Skew/Pulsbreite, Smooth, Delay, Fade-in, Fall (Ausblenden nach dem Loslassen), Zufall, Stufen (Quantisierung).
- LFO → LFO: einen LFO-Griff auf Tempo, Depth oder Phase eines anderen LFO ziehen. Rückkopplungen werden verhindert.
- Presets: Dokumente/FractalKeys/LFO Presets.

**MATRIX** (Leiste unten): alle Verbindungen – Quelle, Ziel (Suche), Stärke ±, Kurve, Bypass, „Regler“ (springt hin), „LFO“, X = entfernen; Suchfeld und „Nur aktive“.

**EINSTELLUNGEN** (Leiste unten): Tempo vom Host oder eigenes BPM, LFO-Tempo global und Phasen-Versatz, alle LFOs synchronisieren,
Modulation gesamt und Glätten, alle Modulationen entfernen, Fenstergröße, Standard speichern/laden, Werkseinstellungen.

### KOSMOS (früher „Stern & Akkorde“)
Eine Taste halten – das Muster spielt sich selbst, ganz ohne ARP.
Muster: Klassisch (gehaltene Töne; eine Taste = Terzen deiner Skala), Stern, Torus, Helix, Coltrane, Messiaen, Stern-Reise.
KOSMOS-SPIELER (unten auf der Seite):
- **Richtung**: Hoch, Runter (von oben), Hoch-Runter, Runter-Hoch, Spirale aus der Mitte, Pendel, Zufallsweg
- **Figur**: Linear, Terzsprünge, 3er-/4er-Gruppen, Fraktal (Muster im Muster), Spiegel, Echo (Ton + Oktave)
- **Rhythmus**: Gerade, Psy-Rolling (Platz für die Kick), Galopp, Offbeat, Euklid 3/8, 5/8, 7/16, Zufall
- **Tempo** (1/64 bis 1/1), **Chaos** (jede Wiederholung anders), **Entwicklung** (das Motiv wird transponiert, gespiegelt, rotiert und kehrt zurück), **Dichte**, **Länge**, **Gate**, **Oktaven**, **Swing**
- **NEUES MOTIV**: gleiche Regler, neue Melodie
Ist der ARP an, spielt stattdessen der Arp das Muster. Stern-Reise und Helix haben ihre eigenen Regler (Reise-Tempo ist jetzt ein Knopf).

### AKKORDE (untere Leiste) – ohne Theorie
- **Pads**: die 7 Akkorde deiner Skala (Farbe = Gefühl: Zuhause, Dunkel, Bewegung, Licht, Spannung, Weite). Alles passt. Klick = anhängen.
- **RANDOM**: neue Folge aus 6 Bauweisen (Stimmung, Psy-Pendel, Quinten-Wanderung, Filmisch, Orgelpunkt, Ausflug) – Anzahl, Längen, Farben gewürfelt.
  **Überraschung** = wie anders als die letzte, **Farbig** = sus/7/add9, **Mut** = kurze Ausflüge außerhalb der Skala. Die letzten Folgen kommen nicht wieder.
- **MUTATE** tauscht einen Akkord. **< >** blättert durch den Verlauf, **FAV +** merkt die Folge (Dokumente/FractalKeys/Akkordfolgen.txt), **FAVORITEN ▾** lädt.
- **STIMMUNG ▾**: Dunkel & treibend, Hypnotisch, Psy-Pendel, Spannung → Drop, Episch, Mystisch, Melancholisch, Schwebend, Orgelpunkt, Aufstieg, Ritual, Weltraum.
- Akkord in der Folge anklicken = **LOCK** (bleibt bei RANDOM/MUTATE). Rechtsklick: Länge, Farbe, ersetzen, entfernen.
- **Auto-Wechsel**: Aus / Frei / Song-Form (A A B A' C …), alle 4/8/16 Takte.
- **Akkord-Rhythmus**: Fläche, Psy-Stabs, Trance-Gate, Pumpen, Gebrochen – mit weicher Stimmführung.
- **Akkorde hören** und **Melodien folgen den Akkorden** (KOSMOS-Spieler, Stern-Reise, Helix wandern mit dem Akkord) – getrennt schaltbar.
- Der Quintenkreis bleibt; passende Akkorde leuchten, fremde sind gedimmt.

### AKKORDE – Erweiterungen (Dezember 2026, Standard = Klang wie bisher)
**Chord Length** (Knob, unten im Bereich AKKORD-LÄNGEN): stufenlos von 1/8 Takt bis 4 Takte, rastet auf musikalische Längen ein.
Die alte Auswahl „Länge pro Akkord“ (½ / 1 / 2 Takte) bleibt und stellt den Knob ein. Per LFO, Matrix und Host-Automation steuerbar.
- **Längen-Modus**: *Pro Akkord* (wie bisher – Rechtsklick auf einen Akkord → Länge, jetzt auch ¼, ¾ und 1½ Takte) · *Fest* (alle wie der Knob) ·
  *Zufall* (zwischen Minimum und Maximum, **Zufall** = Intensität) · *Muster* (lang-lang-kurz-kurz …) · *Progressiv* (von lang nach kurz, jede 2. Runde zurück).
- **Raster** (1/16 … 1 Takt) quantisiert die Zufalls-Längen, **Jede Runde neu** würfelt pro Durchlauf neu, **NEUE LÄNGEN** würfelt sofort.
- Gesperrte Akkorde (LOCK) behalten immer ihre eigene Länge.

**Spread** (Knob in KREATIV): 0 % = eng (Close Voicing), 50 % = wie bisher, 100 % = weit auseinander (äußere Stimmen zuerst, in Oktaven –
die Harmonie bleibt). Neue Voicings: *Eng*, *Zufall (jeder Akkord anders)*, *Voice Leading streng* (kleinste Bewegung zum vorigen Akkord).
Der **VOICING-KOSMOS** (links unter WIEDERGABE) zeigt live, wie sich die Töne auseinanderziehen: innen tief, außen hoch, Winkel = Quintenzirkel,
Pfeile = Weg von der normalen Lage zur Spread-Lage. Der KOSMOS-Bereich selbst ist unverändert.

**Melodie aus Akkorden** (Bereich MELODIE AUS AKKORDEN): Raster 8tel/16tel, **Modus** *Über den Akkorden* (wie bisher) oder *Statt der Akkorde*
(nur die Melodie klingt, keine gehaltenen Flächen). **Töne** (alle / Grundton / Terz / Quinte / Septime / Grundton + Quinte), **Richtung**
(Phrase / aufwärts / abwärts / abwechselnd / Zufall), **Notenlänge** (Raster, Legato, gemischt), **Dichte**, **Sprünge**, **Rhythmik**, **Gate**.

**Akkord-Rhythmus**: neu Viertel, Achtel, Sechzehntel, Synkopiert, Punktiert, Triolen, Zufalls-Rhythmus, Akzent wandert – die Folge bleibt gleich,
passt zu jeder Akkordlänge.
**Übergänge** (WIEDERGABE): Durchgangston, Chromatische Annäherung, Vorbereitender Ton, Melodische Verbindung, Rhythmischer Fill, Gemischt –
**Stärke** = wie oft. Die Folge selbst wird nicht verändert.
**Harmonische Reise** (KREATIV): über 4/8/16 Runden Anfang (ruhig) → Entwicklung → Höhepunkt (Septimen, mehr Spannung, etwas weiter) → Auflösung
(letzter Akkord zurück zur Tonika). Nutzt Spannung und Chaos als Höhe des Bogens – keine extra Regler.

**VARIATION ▾**: nur einen Akkord tauschen, zwei benachbarte verändern, Harmonische Variation, Mehr Spannung, Experimentell, Weiterentwickeln
(immer nur freie Akkorde), **Varianten B/C/D automatisch aus A** (A = Original bleibt) und **RANDOM / MUTATE wirken auf …**
Akkorde (wie bisher) · Akkord-Längen · Voicing · Rhythmus · Melodie · Alles.

### MELODY & CHORD LIBRARY (Knopf LIBRARY auf der Seite AKKORDE)
Eigene Bibliothek für Melodien und Akkordfolgen – komplett getrennt von den Bassline-Presets (eigener Ordner Dokumente/FractalKeys/Melody-Chord-Library).
- Reiter **MELODIEN** / **AKKORDE**, Filter: Genre, Tonart, BPM, Stimmung, nur ★-Favoriten. Doppelklick oder **LADEN**, **< >** schaltet durch und lädt.
- **VORSCHAU** spielt das Preset einmal über den MIDI-Ausgang (und Vorhören). **★ FAVORIT** merkt es dir.
- Laden: *Melodie + Akkorde* / *nur Melodie* / *nur Akkorde*; **Tonart** = in deine Tonart transponieren oder Original übernehmen; **Oktave**; **Tempo**
  (die Presets laufen immer im Projekt-Tempo, halbe/doppelte Geschwindigkeit wählbar). Melodien landen im GENERATOR-Pattern, Akkorde in der Akkordfolge.
- **MIDI IMPORTIEREN …**: erkennt Melodie, Akkorde und Bassline-Spuren. Basslines werden aussortiert, Melodie und Akkorde als eigene Presets gespeichert.
- **AKTUELLES SPEICHERN**: aktuelles Pattern (Reiter Melodien) bzw. aktuelle Akkordfolge (Reiter Akkorde) unter einem Namen sichern.
- Werks-Presets: eigene Kompositionen (Psytrance, Hi-Tech, Forest, Progressive, Melodic Techno, Trance, Dark, Cinematic, Arpeggios, Experimental) – frei mitlieferbar.

### Modulation: Bipolar / Unipolar pro Zuweisung (wie Serum)
**Shift + Alt** (Mac: **Shift + Option**) + Klick auf einen modulierten Regler schaltet seine Modulation zwischen **bipolar** (−100 … +100 %, Ring nach
beiden Seiten) und **unipolar** (0 … +100 %, Ring in eine Richtung) um. Auch im Rechtsklick-Menü pro LFO und in der MATRIX (Spalte **POL**:
Wie LFO → BI → UNI). Die Stärke-Balken der Matrix laufen jetzt von der Mitte aus; das LFO-Fenster listet alle Ziele mit Stärke und BI/UNI.
Neue Ziele: **Spread** und **Chord Length** (wie jeder Regler: LFO-Griff daraufziehen oder Rechtsklick → Modulieren mit).

### STERN-REISE 2.0 (alles zuschaltbar, Standard = wie bisher)
**NEUE REISE** würfelt eine komplett andere Reise (Name wie „Andromeda 4812“): Kapitel-Reihenfolge, Strahlen, Rhythmen, Tempo, Oktaven.
< > Verlauf, FAV + / REISEN ▾ (Dokumente/FractalKeys/Reisen.txt). **Vielfalt** = wie anders, **Bogen** = Spannungsbogen (ruhig → Höhepunkt → Breakdown),
**Leitmotiv** = ein Motiv vom Anfang kommt verwandelt wieder, **Endlos** = jede Runde entwickelt sich weiter, **Kapitel halten** = aktuelles Kapitel loopen,
**WARP** = sofort ins nächste Kapitel. Neue Kapitel 8–13: Supernova, Schwarzes Loch, Pulsar, Komet, Spiralnebel, Mondphasen (unten zuschalten).
Unten im Bild: die Sternenkarte (Weg der Reise).

### KOSMOS-REISE (neues Muster)
Alle Muster (Stern, Torus, Helix, Coltrane, Messiaen) wandern endlos durch Kapitel – jedes mit eigener Richtung, Figur und eigenem Rhythmus, mit Spannungsbogen.
Kapitel-Länge und Bogen im KOSMOS-SPIELER, NEUE REISE würfelt neu. Bei den anderen Mustern: **Varianten** = Richtung/Figur wechseln über die Zeit.

### Nur was hörbar ist
Stern-Strahl nur bei Stern, Messiaen-Modus nur bei Messiaen, Pol und Skalen-Modus nur wo sie etwas ändern.
Der KOSMOS-Spieler spielt die Töne in der Reihenfolge der Struktur – jeder Strahl klingt anders.

Die Seite GENERATOREN ist vorerst entfernt.

## Oben: Tonart, Notenlänge, Oktave

**Reihe 1:**
- **Grundton + Skala:** 50 Skalen, sortiert: zuerst die gängigen (Dur, Moll, Moll-/Dur-Pentatonik, Blues, Harmonisch/Melodisch Moll), dann Kirchentonarten (Phrygisch, Dorisch …), dann Psy/orientalisch (Phrygisch-Dur, Ungarisch Moll, Doppelt Harmonisch …), dann exotische.
- **Tasten:**
  - *Einrasten* – jede Taste ist erlaubt, falsche Töne werden auf den nächsten passenden Ton korrigiert.
  - *Nur weiße Tasten* – jede weiße Taste ist ein Ton der Skala. **C3 = Grundton**, D3 = 2. Stufe usw. Schwarze Tasten sind stumm.
  - *Aus* – keine Korrektur.
- **Notenlänge** (10–200 %): macht alle erzeugten Noten kürzer oder länger – Pattern, Arp und MIDI-Export. 100 % = wie im Pattern, über 100 % überlappen die Noten (Legato/Slide bei Mono-Synths).
- **Oktave** (−2 … +2): verschiebt alles. Ausgangspunkt automatisch: **Rolling Bass in Oktave 0** (z. B. G0), **Leads/Melodien in Oktave 3** (C3).
- **Grundton aus** (MIDI-Eingang): welche der gehaltenen Tasten der Ausgangston für Pattern, Stern-Reise, Helix und Generatoren ist – *Erste Taste*, *Tiefste Taste*, *Akkord-Grundton* (du hältst z. B. E-G-C → Grundton C) oder *Letzte Taste*.
- **Akkord-Anzeige**: hältst du zwei oder mehr Tasten, zeigt die Statuszeile den erkannten Akkord (z. B. Am, C/E, C7, Ddim).

**Reihe 2:** Modus (Noten / Akkorde / Arp / Pattern) und **Presets**.

- **NOTEN** – einzelne Noten, immer richtig.
- **AKKORDE** – ein Finger spielt einen ganzen Akkord aus der Skala.
- **ARP** – gehaltene Tasten (oder deren Akkorde) werden im Songtempo arpeggiert.
- **PATTERN** – Taste halten → die Sequenz aus dem Generator läuft ab diesem Ton. **Tempo** (Drehknopf) meist auf 1/16.

## Presets & MIDI laden

- **MIDI-Datei aufs Plugin ziehen** (oder **MIDI laden…**): FractalKeys erkennt Grundton und Skala, stellt sie oben ein und macht aus der Melodie ein Pattern (bis 8 Takte, höchste Note = Melodie, Drums werden ignoriert). Danach kannst du es mit **Variieren**, **Nur Töne**, **Nur Rhythmus** oder in der Pianoroll weiterentwickeln.
- **Werks-Presets:** gemeinfreie Melodien – Mozart (Kleine Nachtmusik, Rondo alla Turca, Sinfonie Nr. 40), Beethoven (Ode an die Freude, Schicksalsmotiv), Bach (Toccata, Menuett in G), Vivaldi (Frühling), Pachelbel (Kanon in D als Bassline), Korobeiniki (Tetris), Alle meine Entchen. Beim Laden wird die passende Kategorie gewählt.
- **Preset speichern…** speichert alles (Tonart, Pattern, alle Regler) in `Dokumente/FractalKeys/Presets`. Eigene Presets erscheinen in der Liste unter „Eigene Presets“.
- Hinweis: MIDI-Dateien bekannter Songs sind urheberrechtlich geschützt. Für dich privat zum Üben/Experimentieren kannst du sie laden; in veröffentlichten Tracks bräuchtest du für erkennbar übernommene Melodien die Erlaubnis der Rechteinhaber.

## Modi & ARP

Oben gibt es drei Modi: **NOTEN**, **AKKORDE** und **PATTERN**. Daneben ist der **ARP**-Knopf, ein An/Aus-Schalter.

- **NOTEN + ARP:** Die gehaltenen Tasten werden arpeggiert.
- **AKKORDE + ARP:** Jede Taste wird zum Akkord, und der Akkord wird arpeggiert.
- **PATTERN:** Taste halten spielt das Pattern aus der Pianoroll, so wie es dort angezeigt wird. C3 bzw. der Grundton in Oktave 3 spielt es unverändert, andere Tasten transponieren es.

In NOTEN und AKKORDE zeigt der untere Bereich den **ARP-SEQUENZER** mit bis zu 16 Steps. Pro Step stellst du ein:

- **Aktion:** Weiter, Zurück, Gleich, Zufall, Akkord (alle Töne), Pause, Halten (vorige Note klingt weiter)
- **Tempo:** „—“ = Arp-Tempo, oder ein eigener Notenwert nur für diesen Step
- **Chance:** Wahrscheinlichkeit, dass der Step spielt. Über mehrere Balken ziehen „malt“ die Werte.
- **Oktave:** −2 bis +2

Globale Regler:

- **Steps:** Anzahl der Steps
- **Chance:** gilt für alle Steps
- **Repeats:** ∞ oder eine feste Anzahl Durchläufe
- **Offset:** Start-Step
- **Transpose / Range:** Der Arp steigt pro Durchlauf um Skalen-Stufen und springt nach *Range* Durchläufen zurück.

Die Vorschau unten zeigt, was aus dem Grundton bzw. Grundakkord wird. Ist ARP an, exportieren das Drag-Feld und „MIDI speichern“ den Arp (1 Takt pro Wiederholung).

## Generator – drei Kategorien

Oben im Generator wählst du die **Kategorie**. Jede zeigt nur ihre passenden Regler, hat ihre eigene Oktave und würfelt beim Umschalten sofort ein passendes Pattern.

### LEAD (Oktave 3)
Methode „erst Rhythmus, dann Töne“. Am Anfang liegen alle Noten auf dem Grundton.

1. **Phrase:** 2 Beats (Standard), 1 Takt oder 2 Takte. Die Phrase wiederholt sich über das Pattern.
2. **Stufe:**
   1. Pro Kick
   2. Geteilt (ein Viertel wird zu zwei Achteln)
   3. Achtel
   4. Sechzehntel (klein, mittel, groß)
   5. Wörter
   6. Fallen (Noten neben dem Beat, groovig)
3. **WÜRFELN** erzeugt einen neuen Rhythmus der gewählten Stufe. Die Töne bleiben dabei gleich.
4. **Blöcke tauschen:** gleiche Blöcke, andere Reihenfolge.
5. **Teilen:** ein Block wird feiner. **Zusammenfügen:** zwei Blöcke werden zu einem.
6. **Abschluss:** Die Phrase endet mit einer längeren Note und hat dadurch Balance.
7. **Wiederholung:**
   - *Gleich:* jede Phrase identisch
   - *Antwort:* Jede zweite Phrase behält den Anfang und endet anders.
8. **Töne** erst danach: *Ein Ton* → *Oktaven* → *Grundton-Quinte-Oktave* → *Melodie*. „Nur Töne“ würfelt neue Töne, der Rhythmus bleibt.

### BASSLINE (Oktave 0)
Gelernt aus deinen Basslines (Outerverse + VB-1). Im Plugin stecken nur die Regeln, keine Original-Patterns.

- **Bass-Stil:**
  - *Rolling (K-B-B-B):* Die erste Note nach der Kick ist fast immer der Grundton, auf den anderen Plätzen liegen Oktave, Quinte, Sexte, Septime oder None.
  - *Offbeat*
  - *Broken*
  - *Triolen:* Das Tempo springt dabei automatisch auf 1/8 T.
- **Länge:** Standard 2 Takte. **Takt 2:** *Gleich*, *Ende anders* (der letzte Beat ändert sich, wie meist in den Dateien) oder *Mehr Variation*.
- **Melodie-Anteil:** wie oft die Bassline vom Grundton weggeht.
- **Beat-Wechsel:** Ganze Beats rücken auf einen Nachbar-Grundton, z. B. H H H | C C C | A A A.
- **Roll:** Noten werden in schnelle 32stel/64stel zerhackt, vor allem am Phrasenende. In der Pianoroll: Noten auswählen und **R** drücken.
- **Glide** + **Glide-Anteil**, **Bass-Fill**, **Fill wo**, **Entwicklung** wie gehabt.
- **Fractaluc – eigene Basslines** (218 Stück) stehen ganz oben in der Preset-Liste, sortiert nach Skala: Moll, Harmonisch Moll, Phrygisch, Phrygisch-Dur, Ungarisch Moll (je „Riffs“ von einfach nach komplex und „Grooves“: Offbeat → Broken → Triolen) und Hitech. Beim Laden wird die passende Skala eingestellt, der Grundton bleibt deiner.
- Darunter die **Generator-Presets** (aus dem gelernten Generator). Der Broken-Generator würfelt seine Rhythmen jetzt nach dem Vorbild deiner Broken-Grooves.
- **Bibliothek:** „Ordner…“ wählt deinen MIDI-Ordner. Danach stehen alle Basslines nach Unterordner sortiert in der Liste. Ein Klick lädt die Bassline **in deine Tonart und Skala**. Die Dateien bleiben nur auf deinem Rechner.

### SCHNELLE MELODIE (Oktave 4)
Viele kurze Noten: Ein kleines **Motiv** (2–8 Töne) läuft durchgehend und wandert durch die Skala.
- **Motiv-Richtung:** *Aufwärts*, *Abwärts*, *Welle*, *Pendel*, *Zufall*
- **Dichte** (wie viele Pausen), **Sprünge** (Oktav-Spitzen), **Spannung** (Spannungston am Phrasenende)
- Tipp: **Pattern-Tempo 1/32** für richtig schnelle Hitech-Melodien.

### Regler mit Live-Vorschau
Wenn du einen Generator-Regler drehst, ändert sich die Pianoroll **sofort mit** – ohne neu zu würfeln (es bleibt derselbe Zufallswert, nur der gedrehte Aspekt ändert sich). Unten rechts in der Kopfzeile steht dabei, **was der Regler macht**. Fährst du mit der Maus über einen Regler, erscheint die Erklärung ebenfalls.
Geladene Melodien (Presets, MIDI-Dateien, gespeicherte Projekte) werden von den Reglern **nicht überschrieben** – die wirken dann erst beim nächsten WÜRFELN.

### Glide
- **Glide:** 0 = aus. Aufdrehen lässt die Töne ineinander gleiten, je weiter, desto länger. Die geschwungene Linie zeigt es.
  - Der Wert geht auch als **MIDI-CC 5** raus. In Serum legst du Porta per Rechtsklick → MIDI Learn auf CC 5.
- **Glide-Anteil:** bei wie vielen Noten der Glide **zufällig** angewendet wird. Voll = alle Noten, halb = 50 %.
- Im Synth **Mono + Legato + Porta** einschalten.

### Buttons (alle Kategorien)
- **WÜRFELN** – immer das ganze Pattern neu (gesperrte Steps bleiben), nie zweimal fast dasselbe hintereinander. Nur den markierten Bereich neu: **⌥/Alt + WÜRFELN**. Ist **FLAT** an (leuchtet gold), ändert sich nur der Rhythmus.
- **Nur Rhythmus** / **Nur Töne** – nur einen Teil neu würfeln
- **Variieren** – Rhythmus bleibt, einige Töne wandern in der Skala
- **< >** – durch die letzten Würfe blättern; **Sperren lösen**, **Leeren**

**Pianoroll (wie in Ableton/Cubase):**
- Klick auf leere Stelle = neue Note (gleich weiterziehen = Länge einstellen)
- Klick auf Note = auswählen · Note ziehen = verschieben (Zeit und Tonhöhe)
- Rechten Rand ziehen = Länge ändern (rastet auf 1/4 Step, mit Cmd stufenlos)
- Alt/⌥ + ziehen = Kopie · Cmd+D = duplizieren (direkt dahinter)
- Doppelklick oder Entf/Backspace = löschen · Pfeiltasten = verschieben (Shift+↑/↓ = Oktave)
- Rechtsklick = Step sperren · Shift+Klick = Glide an/aus
- Von Hand bearbeitete Patterns werden von den Reglern nicht überschrieben – erst beim nächsten WÜRFELN.

## Entwicklung über den Track

Damit der Track spannend bleibt, muss sich das Pattern nicht stur wiederholen:
- **Entwicklung (beim Export):** Bei mehreren **Wiederholungen** bekommt jeder Durchlauf eine eigene Variante – mit der Zeit mehr Bewegung, in der zweiten Hälfte Oktav-Spitzen, vor jedem 4. Durchlauf Spannung und danach wieder nah am Original, damit man es wiedererkennt. Mit **16x** bekommst du z. B. 16 oder 64 Takte, die sich entwickeln.
- **Entwicklung live** (im PATTERN-Bereich): dasselbe beim Live-Spielen bzw. mit Auto-Play – 8 Varianten laufen nacheinander.

## Ins Projekt bringen

- Das Feld **„MIDI-Clip hierher ziehen“** mit der Maus direkt auf eine Spur in Cubase ziehen.
- Oder **MIDI speichern…** und die Datei importieren.
- **Wiederh.** legt fest, wie oft das Pattern im Clip wiederholt wird. Die Oktave kommt vom Regler **Oktave** oben.

## Auto-Play

Im PATTERN-Modus mit **Auto-Play mit Song** spielt das Pattern auch ohne Taste, sobald Cubase läuft – praktisch zum Würfeln, während der Loop läuft.

## Grundton = Clip-Note (17.12.)

Schalter im Bereich PATTERN LIVE, Standard **an**. Zeichnest du in Cubase eine Note in den Clip der FractalKeys-Spur, wird sie zum Grundton: **G1 im Clip = Pattern in G ab G1**, C4 = in C ab C4. Der Grundton-Regler oben zieht sichtbar mit und wird mit dem Projekt gespeichert. Gilt nur, solange Cubase läuft (Clip-Wiedergabe) – live am Keyboard ohne laufende DAW transponiert die Taste wie bisher tonleitereigen. Bassline mit „Taste startet nur“: der Grundton folgt der Note, die Oktave bleibt die der Pianoroll (Oktave 1).

## ARP spielt die Akkorde (17.12. abends)

Der ARP spielt auf der Akkordseite den laufenden Akkord und im Noten-Modus die gehaltenen Töne – mit der eingestellten **Richtung** und den **Oktaven**. (Vorher lief dort das KOSMOS-Muster „Stern“, eine Kette durch alle zwölf Töne, die sich seit dem Ausblenden von KOSMOS nicht mehr umstellen ließ.)

## Skin Obsidian Gold (17.12. abends)

EINSTELLUNGEN › Oberfläche › Skin: **Obsidian Gold** – tiefes Schwarz mit goldenen Akzenten. Die Auswahl gilt für alle Projekte und wird beim nächsten Öffnen des Fensters ganz übernommen.

## KREIS im LEAD-Generator (18.12.)

Die Seite GEOMETRIE gibt es nicht mehr. Was davon wirklich etwas tut, sitzt jetzt klein im LEAD-Generator, rechts unter „RHYTHMUS & TÖNE“. Die Schwerkraft ist raus – Töne macht wie immer die Auswahl **Töne** und der Regler **Variation**.

- **Kreis = ein Takt** mit 16 Punkten (Sechzehntel), die vier größeren Punkte sind die Kicks, oben ist die Eins. Die Ecken der Form sind die Anschläge, so gleichmäßig verteilt, wie es auf 16 Plätzen geht.
- **1: Form** – mit **−** / **+** die Ecken wählen (Dreieck, Fünfeck, Siebeneck …). **2: Form** – eine zweite Form dazu (gestrichelt): zwei Formen übereinander ergeben einen Polyrhythmus, z. B. Dreieck gegen Viereck. „aus“ = nur eine Form.
- **Am Kreis:** ziehen = Form drehen (der Rhythmus verschiebt sich), Mausrad = Ecken, mit Shift = zweite Form, Klick = Rhythmus ins Pattern.
- Jede Bewegung schreibt den Rhythmus **sofort ins Pattern**; gesperrte Noten bleiben, eine Bewegung = ein Rückgängig-Schritt. Staccato, Tiefste Oktave und die Kick-Regel gelten wie im Lead. Der Würfel erzeugt danach wieder ein normales Lead-Pattern.
- **● BALL-FILL** – ein Knopf: der letzte halbe Takt wird zum fallenden Ball. Die Noten kommen immer schneller, am Ende ein Zweiunddreißigstel-Roll; mit Töne = Skala oder Grundton + Quinte fällt die Tonhöhe dabei auf den Grundton. ↶ holt den alten Schluss zurück.

## Seite XYZ-PAD (24.12.) – drei Regler im Synth mit einem Punkt steuern

Oben in der Leiste: **GENERATOR · STIMMEN · XYZ-PAD**. Ein Klick öffnet das Pad, noch ein Klick schließt es. Die Musik spielt dabei weiter, und das Pad läuft auch weiter, wenn die Seite zu ist.

**Was es tut:** Ein Punkt bewegt sich im Raum. Links/rechts = **X**, unten/oben = **Y**, die dritte Achse **Z** stellst du mit dem Mausrad ein (der Kreis um den Punkt wird größer und heller). Jede Achse geht als MIDI-CC an deinen Synth – auf derselben MIDI-Spur wie die Noten. Standard: X = CC 20, Y = CC 21, Z = CC 22.

**So kommt es in Serum an**
1. Am Pad oben **XYZ-PAD AN** einschalten.
2. In Serum: Rechtsklick auf einen Regler (z. B. WT POS) → **MIDI Learn**.
3. In FractalKeys bei der Achse auf **LERNEN** klicken. Jetzt sendet nur diese eine Achse und wandert langsam hin und her – Serum lernt genau diesen CC. Nach 10 Sekunden hört das Lernen von selbst auf. Dann die nächste Achse.

**Bewegung**
- **HAND** – der Punkt bleibt, wo du ihn hinziehst. Lässt sich in Cubase automatisieren (Parameter „XYZ-Pad: X / Y / Z“).
- **KREIS** – der Punkt kreist. **Form** macht aus dem Kreis eine schräge Ellipse.
- **LISSAJOUS** – Schleifen aus zwei Schwingungen. **Form** wählt das Verhältnis (1:2, 2:3, 3:4 …).
- **PLANET** – Planet mit Mond, es entstehen Rosetten. **Form** wählt die Zahl der Schleifen oder Blätter.
- **STERNE** – das Spiel, siehe unten.

**Regler**
- **Eine Runde dauert** – ¼ Takt bis 16 Takte, immer im Songtempo. Die Position hängt nur von der Stelle im Song ab: im Cubase-Loop und beim Export kommt jedes Mal dieselbe Bewegung.
- **Größe** – wie weit sich der Punkt bewegt. Im Pad ziehen verschiebt den **Mittelpunkt**. Mittelpunkt + Größe bestimmen, in welchem Bereich sich der Regler im Synth bewegt (z. B. Wavetable nur zwischen 30 und 60 %).
- **Z-Tiefe** – wie stark Z mitläuft. 0 = Z bleibt stehen.
- **Glätten** – macht die Bewegung weicher.
- **CC 20 / 21 / 22** – am Feld ziehen oder Mausrad = andere CC-Nummer. Ganz nach unten = „aus“ (die Achse sendet nichts).
- Alle Drehregler und die drei Mittelpunkt-Schieber lassen sich wie überall mit einem LFO-Griff modulieren.

**STERNE – deine eigene Bahn**
- Im Pad liegen neun Sterne. **Ziehen und loslassen** schleudert eine Kugel vom Punkt weg (wie eine Schleuder: je weiter du ziehst, desto schneller; die gepunktete Linie zeigt die Flugbahn).
- Jeder Stern, den die Kugel trifft, kommt in deine **Bahn** – in der Reihenfolge, in der du ihn getroffen hast. Ab zwei Sternen fliegt der Punkt die Bahn im Songtempo ab und zieht seine Milchstraße hinter sich her.
- **✦ NEUE STERNE** = neues Feld, die Bahn beginnt von vorn. **BAHN LEEREN** = gleiche Sterne, neue Bahn. Eine Bahn hat höchstens 12 Sterne. Sie wird im Projekt gespeichert.
- **🎲 ÜBERRASCH MICH** würfelt eine Bewegung (Art, Form, Größe, Tempo).

Wenn das Pad aus ist, zeigt es die Bewegung als Vorschau – gesendet wird dann nichts, und die Ausgabe von FractalKeys ist exakt wie vorher.

## Neu am 26.12. – Akkordseite EINFACH, XYZ-Pad mit Formen, Tonhöhen-Kurve, Zauberwürfel, neue Skins

### AKKORDE · ① EINFACH (die neue Startseite der Akkordseite)

Aufmachen, eine Taste halten – es klingt. Von oben nach unten:

1. **WAS MACHT EINE TASTE?**
   - **DIE FOLGE SPIELT** – irgendeine Taste halten, deine Akkordfolge läuft genau so, wie sie unten steht (auch im MIDI-Clip). Welche Taste du nimmst, ist egal.
   - **JEDE TASTE = EIN AKKORD** – jede Taste ist ein Akkord deiner Skala, schwarze Tasten auch. Du spielst die Akkorde selbst, falsche Töne gibt es nicht. Die Oktave der Taste bestimmt die Lage (C3–H3 = normal).
   - Ist noch keine Folge da, gilt automatisch „Jede Taste = ein Akkord“ – vorher blieb die Seite in diesem Fall stumm.
   - Lässt du die letzte Taste los, enden die Akkorde sofort (vorher klangen sie bis zum Ende ihrer Länge weiter).
   - Das gilt auch für Projekte von vorher. Früher verschob die gehaltene Taste die Lage der Akkorde (tiefe Clip-Noten = sehr tiefe Akkorde); das gibt es nur noch als Wert „Taste bestimmt die Lage (wie bisher)“ des Parameters „Akkorde: Tasten“ (z. B. über die Automation der DAW).
2. **STIL** – acht Kacheln (PSY GATE, HITECH STABS, DARK FLÄCHE, PROGRESSIVE PUMP, TRANCE ARPEGGIO, HOUSE CHORDS, AKKORDE + MELODIE, FRAGE & ANTWORT). Ein Klick macht eine neue Akkordfolge mit passender Spielweise und Länge und spielt sie kurz an.
3. **WÜRFELN** – NEUE AKKORDE (Spielweise bleibt), NEUE SPIELWEISE (Akkorde bleiben; bleibt in der Familie des gewählten Stils), ALLES. Die Pfeile holen den vorigen Stand zurück. **Stimmung** (hell ↔ dunkel) und **Überraschung** (sicher ↔ gewagt) gelten für den nächsten Wurf. **Länge pro Akkord**: ½, 1, 2 oder 4 Takte.
4. **DIE AKKORDE DEINER TONART** – Klick = anhören, Doppelklick = hinten an die Folge. Bei „Jede Taste = ein Akkord“ steht dabei, welche Taste welchen Akkord spielt, und der klingende Akkord leuchtet.
5. **DEINE FOLGE** – Klick = anhören. Rechts: als MIDI-Clip in die DAW ziehen.

Die bisherigen Seiten heißen jetzt **② FOLGE (bauen)** und **③ SPIELEN (Motions & Klang)** und sind unverändert – dort sitzt alles für Feinheiten.

### XYZ-PAD – neue Formen, Raum, Ziele, Aufnahme, Welt

- **Z ist jetzt ein großer Kreis** um den Punkt: Mausrad drehen = der Kreis wächst deutlich und leuchtet heller.
- **Neue Bewegungen:** **TORUS** (der Punkt wickelt sich um einen Ring, vorn groß, hinten klein), **BLUME** (Blume des Lebens: jedes Blatt führt durch die Mitte, dort geht Z hoch), **STERN** (Pentagramm, Dreieck, Quadrat, Sechseck, Sieben-, Acht-, Zwölfstern), **SPIRALE** (aus der Mitte hinaus und wieder hinein), **AUFNAHME** (deine eigene Bewegung). **Form** wählt jeweils die Variante.
- **Kippen / Drehen** – die Form im Raum drehen. Bei 90° tauschen zwei Achsen die Rollen: dieselbe Bewegung steuert plötzlich andere Regler.
- **Form 2 / Überblenden / im Takt** – blendet zur zweiten Form über. „im Takt“: die Form pendelt in 2, 4, 8 oder 16 Runden zur zweiten Form und zurück.
- **Ziele** (zweite Zeile jeder Achse): bis zu drei CC-Nummern pro Achse, jede mit **Stärke** von −100 bis +100 %. 100 % = voller Weg, 50 % = halber Weg um die Mitte, negativ = umgekehrt. Beispiel: X = CC 20 mit 100 % (Wavetable auf) und CC 74 mit −30 % (Filter ein wenig zu).
- **● AUFNEHMEN** – drücken, dann im Pad ziehen (Mausrad = Z). Loslassen = fertig: die Bewegung läuft als Loop, auf die nächste passende Länge gelegt (¼ Takt bis 16 Takte), das Ende gleitet weich zum Anfang. Sie wird im Projekt gespeichert.
- **WELT** – Galaxie oder Zen-Garten (Koi-Teich mit Seerosen, Steinen, Ahorn und Laterne). Im Zen-Garten ist der Punkt ein Koi; die Sterne des Spiels sind Lotusblüten. Ändert nur das Bild.
- **? SERUM** – die Schritte fürs MIDI-Learn als Einblendung über dem Pad.
- Das Pad zeichnet sparsamer: Hintergrund und Bahn liegen als Bild vor, neu gezeichnet wird nur das Pad und nur, wenn sich etwas bewegt.

### XYZ-PAD – ARCADE: Pong, Asteroids, Snake, Maze (26.12., zweite Fassung)
Spiel in der Zeile ARCADE wählen, ins Feld klicken, los. Das Spielfeld füllt immer den ganzen Bildschirm. Die Knöpfe an den Rändern zeigen, wo X, Y und Z gerade stehen.

- **● SELBER SPIELEN** (Standard): du steuerst mit der **Maus**. X, Y und Z kommen aus deinem Spiel und gehen als CC an den Synth. Die Spiele laufen in Notenlängen im Songtempo, aber nie zu schnell zum Spielen. **Maus aus dem Feld = Pause**, zurück ins Feld = weiter. Rekorde bleiben gespeichert, auch über Projekte hinweg. Zum Festhalten in der DAW die MIDI-Spur (CCs) oder das Audio des Synths aufnehmen.
- **AUTOMATIK**: das Spiel läuft von selbst im Songtempo, im Cubase-Loop und beim Export jedes Mal gleich. „Eine Runde dauert“ = Tempo, „Form“ = Variante. Ein Klick ins Feld schaltet auf Selber spielen.

Mittelpunkt und „Größe“ bestimmen den Bereich, den die Regler im Synth ablaufen – nicht mehr das Bild. „Z-Tiefe“ = wie stark Z ausschlägt.
- **PONG**: Maus rauf und runter = dein Schläger (links). Außen getroffen fliegt der Ball steiler, lange Ballwechsel werden schneller. Bis 7 Punkte. X und Y sind der Ball, **Z springt bei jedem Treffer nach oben**.
- **ASTEROIDS**: das Schiff dreht sich zur Maus und fliegt hin, **Maustaste halten = Dauerfeuer**. Ist die Maus nah am Schiff, zielst du im Stand. Ab der zweiten Welle fliegt eine Untertasse vorbei (500 Punkte). **Z = Gefahr und Treffer**.
- **SNAKE**: die Schlange biegt zur Maus ab. Kristall = 100 Punkte und ein Stück länger, lila Bonus = 500. Drei Leben, alle sechs Kristalle ein Level. **Z = Länge**.
- **MAZE**: das Alien läuft auf dem kürzesten Weg zur Maus und frisst die Punkte. Drei Jäger mit eigener Art: die Untertasse läuft dir nach, die Qualle schneidet dir den Weg ab, die Stachelkugel ist launisch. **Lila Kugel = du jagst die Jäger**. Vier Labyrinthe. **Z = Gefahr**; in der Power-Phase springt Z nach oben und sinkt mit der restlichen Zeit.

### GENERATOR – Tonhöhen-Kurve, Ton-Würfel, Zauberwürfel, Klaviatur, Live-Memory

- **NOTEN-LFO** (Feld unten rechts, direkt neben dem Kreis; in allen drei Kategorien): hier zeichnest du eine Form wie in einem LFO, und daraus entstehen die Töne. **Unten = tiefster Ton, oben = höchster Ton der Skala.** Der Rhythmus kommt wie immer von Würfel, Blöcken und Kreis – der Würfel macht den Rhythmus, die Form die Melodie; nach jedem Wurf gilt die Form weiter. Die kleinen Balken im Feld sind die Noten, die entstehen; der Strich zeigt, wo das Pattern gerade spielt. Bereich = „Tiefste Okt.“ bis „Umfang Okt.“.
  - **STIFT**: frei mit der Maus malen. Nur das gemalte Stück ändert sich; beim Loslassen werden daraus wenige Punkte.
  - **PUNKTE**: Klick = Punkt setzen, ziehen = verschieben (seitlich und in der Höhe, Shift = Raster), Doppelklick oder Rechtsklick auf einen Punkt = löschen. Erst grob mit dem Stift malen, dann mit PUNKTE zurechtschieben geht auch.
  - Unten im Feld: fertige LFO-Formen (Sinus, Dreieck, Säge auf/ab, Rechteck, Treppe, Zufall, Flach), **Runden** (1× / 2× / 4× / 8× – so oft läuft die Form durch das Pattern) und der **Übergang** (Linie / Weich / Stufen).
  - Zeichnen schaltet den Noten-LFO von selbst ein. Die Lampe links oben im Feld und **∿ KURVE** in der Titelzeile schalten ihn an und aus. Aus = das Pattern bleibt, wie es ist, und lässt sich wieder Note für Note bearbeiten. Rechtsklick ins Feld: „Form an das Pattern anlegen“, „Flach“, „Ausschalten“.
  - Über der Pianoroll liegt die Form als Linie (nur Anzeige). Gesperrte Noten (🔒) bleiben, wo sie sind.
- **TON-WÜRFEL** mit Auswahl **Skala / Nur Oktaven / Nur Halbtöne**: würfelt nur die Tonhöhen, der Rhythmus bleibt. Ändert immer mindestens eine Note – auch wenn alles auf dem Grundton liegt (dort tat „Nur Töne“ vorher nichts). Der Regler **Variation** bestimmt, wie viele Noten sich ändern. Im LEAD und in der SCHNELLEN MELODIE oben neben SLICE, in der BASSLINE in der Experten-Zeile.
- **ZAUBERWÜRFEL**: dein Pattern sitzt in acht Blöcken auf den Ecken eines Würfels (oben = erste Hälfte, unten = zweite). Eine Seite anklicken = drehen (Shift oder Rechtsklick = andere Richtung). OBEN und UNTEN sortieren nur eine Hälfte um; die Seiten mischen beide Hälften und heben verdrehte Blöcke eine Terz oder Quinte an (immer in der Skala). **VERDREHEN** = drei Zufalls-Drehungen, **ZURÜCK** = eine Drehung zurück, **LÖSEN** = dein Original. Viermal dieselbe Seite = wieder wie vorher. Würfelst du neu oder änderst das Pattern, ist das der neue Ausgangspunkt.
- **SPIELT GERADE** (oben rechts): kleine Klaviatur, die zeigt, welche Töne FractalKeys gerade spielt.
- **LIVE-MEMORY**: FractalKeys merkt sich alles, was es spielt. Länge wählen (2 bis 32 Takte) und das Feld in die DAW ziehen = die letzten Takte als MIDI-Clip, immer auf der Eins. Zehn Minuten spielen ergibt trotzdem nur den gewählten Ausschnitt.

### Neue Skins und neues Zeichen

EINSTELLUNGEN → Skin: **Blackwork** (Schwarz-Weiß mit Punktarbeit), **Heilige Geometrie** (Indigo und Gold, Blume des Lebens), **Labyrinth** (verschlungene Linienwege; angeregt von der Linienkunst der Shipibo, die Muster selbst sind eigene Zeichnungen), **Schamane** (Erdfarben, Zickzack und Rauten). Oben links sitzt das neue Fractaluc-Zeichen: eine Koch-Schneeflocke mit der Saat des Lebens in der Mitte.

## Tonnetz-Würfel auf der Akkordseite (18.12.)

In der Leiste „DEINE FOLGE“, rechts neben dem 🎲: **△** hängt einen Akkord an, der über das Tonnetz mit dem letzten Akkord verbunden ist. Pro Schritt wandert nur ein Ton, die anderen zwei bleiben liegen – deshalb klingt jeder Wechsel verbunden. Die Hinweiszeile sagt, welcher Ton gewandert ist.

- **×1 … ×4** daneben = die Weite (Klick schaltet weiter): ×1 ist der direkte Nachbar, ×4 liegt vier Schritte weit weg und überrascht mehr.
- Der Tonnetz-Würfel darf die Tonart verlassen (z. B. von A-Moll nach A-Dur). Wer in der Tonart bleiben will, nimmt den 🎲 oder „WAS PASST ALS NÄCHSTES?“.
- Das Ergebnis ist immer ein reiner Dur- oder Moll-Dreiklang; bei leerer Folge kommt zuerst die Tonika dazu.

## ARP & AKKORDE (Unterseiten)

**MUSTER** – der Arp spielt ein Muster ab der Taste, die du hältst (Arp an):
- **Stern**: 8 Mutter-Muster (Unisono, Chromatisch, Ganztöne, Vermindert, Übermäßig, Quarten, Tritonus, Quinten). Mitte anklicken oder „+ Pol“ aus = gespiegelt nach unten.
- **Torus**: Dreiklänge wandern weich (immer nur ein Ton bewegt sich) – klingt sehr flüssig.
- **Helix**: deine Skala als Spirale über mehrere Oktaven.
- **Coltrane**: drei Dur-Akkorde im Abstand großer Terzen – typischer „Giant Steps“-Klang.
- **Messiaen**: symmetrische Skalen (Ganzton, Halbton/Ganzton, Modus 3).
- **Skalen-Modus** – wie die Mutter-Skala (Unisono, Chromatisch, Ganzton, Vermindert, Übermäßig, Quarten, Tritonus, Quinten; mit + / − Pol alle 12 Intervalle) mit deiner Skala zusammenlebt:
  - **Strict Mother Scale**: die Struktur pur, kein Ton wird verändert (Ganzton auf C = C D E F# G# A#).
  - **Constrain to Selected Scale**: nur Strukturtöne, die in deiner Skala liegen. Fremde fallen weg – sie werden nie verschoben. Grundton und das prägende Intervall (erster Schritt, z. B. C–F# beim Tritonus) bleiben immer.
  - **Hybrid**: fremde Strukturtöne bleiben als Akzent auf der leichten Zählzeit, davor steht jeweils der nächste Skalenton auf der schweren (in c-Moll: C D Eb **E** F **F#** Ab Bb).
  - Gilt für Stern, Torus, Coltrane, Messiaen und die Stern-Reise (inkl. Chaos-Regler). Alte Projekte: „Einrasten an“ wird zu Constrain, sonst Strict.

**AKKORDE** – Quintenkreis (außen Dur, innen Moll) oder Tonnetz. Klicken = Akkord anhängen, Klick auf einen Akkord in der Leiste = entfernen. P / L / R ändern den letzten Akkord (nur ein Ton bewegt sich). „Akkordfolge spielen“ an, Taste halten: Folge läuft (mit Arp an wird sie arpeggiert). Länge pro Akkord ½ / 1 / 2 Takte. MIDI speichern / ziehen exportiert die Folge.

**SEQUENZER** – die Arp-Steps wie bisher.

## Würfeln, Experte, Velocity
- **WÜRFELN** erzeugt ein neues Pattern. Die Velocity landet automatisch im Bereich **Min..Max** (die Betonungen bleiben erhalten).
- **Zufall** (neben Min/Max) würfelt nur die Velocity neu – für die markierten Noten oder alle.
- **EXPERTE ▸** klappt die Profi-Knöpfe auf: Blöcke tauschen / teilen / zusammenfügen, Nur Töne (Lead) bzw. Nur Rhythmus / Nur Töne / Variieren.
- Auf der Seite **ARP & AKKORDE** läuft der Generator nicht: eine Taste spielt das Muster (Unterseite MUSTER) bzw. die Akkordfolge (Unterseite AKKORDE). Zurück auf GENERATOR ist alles wie vorher.

## Seite GENERATOREN (Multi-Generator-Engine)
Bis zu **4 Generatoren laufen gleichzeitig**, jeder mit eigenem Tempo, Output-Modus und MIDI-Kanal.
- **MASTER ON** schaltet die Engine ein (grün). Dann ist eine gehaltene Taste der **Grundton** – die Generatoren entwickeln daraus Melodien, Arpeggios, Rhythmen und Akkorde. Mit „Mit Song spielen“ laufen sie auch ohne Taste, sobald der Song läuft. MASTER OFF = das Plugin arbeitet wie vorher.
- **Generatoren**: Golden Spiral (Fibonacci-Intervalle und -Rhythmen, Spirale kehrt zum Motiv zurück) · Mirror Star (Motiv, Spiegel, Krebs, Krebs-Spiegel) · Fractal Branches (Motiv verzweigt sich über Generationen) · Concentric Circles (3 Kreise mit 3/4/5 Schritten = Polyrhythmus) · Triad Generator (Dur/Moll, Septakkord, Quarten, Quinten, offen, erweitert) · Dual Helix (zwei Stränge, gegenläufig, Abstand atmet) · Torus (Weg über das Tonnetz, Nachbar-Dreiklänge) · Stern (Mutter-Skala, ± Pol).
- **Output**: Melody (ein Ton pro Schritt) · Arpeggio (Strukturtöne gebrochen) · Rhythm (Ton bleibt, Struktur = Timing/Akzente) · Harmony (Akkorde aus der Struktur).
- **Tempo** pro Generator: 1/1 … 1/64, Triolen, punktiert, frei in Hz; **Faktor** 0.25x … 4x. Änderbar während der Wiedergabe. Läuft der Song, sitzen die Generatoren im 4-Takt-Raster (DAW-Sync), sonst ab dem Tastendruck (Free Running).
- **Zeile pro Generator**: ON (grün) · G1–G4 (gelb = Details unten) · M = Mute · S = Solo · Oktave · Dichte · Chance · MIDI-Kanal.
- **Details** (unten, für den gelb markierten): Kombination (Independent · Follow = folgt dem Generator davor · Response = spielt in dessen Pausen · Evolution = entwickelt dessen Motiv weiter · Layer = eigene Oktav-Ebene), Velocity, Kreativität, Chaos, Evolution, Intervall-Bereich, Gate, Swing, Humanize, Startversatz, Phase, Hz.
- **Musical Intelligence** (oben): Tonraum (Strict Scale = nur Skalentöne · Mother Scale = chromatische Strukturen · Hybrid = Skala + chromatische Nachbartöne auf leichten Zeiten), Intelligenz (hoch = Akkordtöne auf schweren Zeiten), Spannung, und globale Kreativität/Chaos/Evolution/Dichte – Mitte = neutral, sie verschieben die Werte der Generatoren nur.
- Rechts: die **echten Noten** jedes Generators für 4 Takte, Playhead weiß; Spur anklicken = auswählen. Jeder Durchlauf entwickelt sich weiter (Evolution).
- **MIDI-Export / Ziehen**: alle hörbaren Generatoren, auf Wunsch eine Spur pro Generator mit eigenem MIDI-Kanal.

## HELIX (STERN & AKKORDE → MUSTER / STERN → Muster „Helix“)
Eine gehaltene Taste ist der Grundton – die Helix spielt **auch ohne ARP** (in NOTEN/AKKORDE; mit ARP an liefert sie die Töne für den Arp).
- **Helix-Modus**: **Spirale** (wie bisher: Tonleiter für den ARP) · **Pitch Helix** (jeder Schritt kann ein neuer Skalenton sein) · **Rhythmic Helix** (Ton bleibt, Rhythmus wandert) · **Dual Helix** (Stimme A hinauf, Stimme B gespiegelt hinunter).
- **Pitch**: Richtung (auf / ab / Pendel / Zufall), Tempo, Oktav-Bereich, Intervall (größter Schritt in Skalen-Stufen), Noten-Chance, Wiederholung, Dichte, Gate, Swing.
- **Rhythmic**: Tempo, Gate, Swing, Velocity-Welle, Wiederholung (= Rolls), Rhythmus-Chance.
- **Dual**: Tempo A und B, Intervall A und B, Oktave A und B, Dichte, Wiederholung, Gate; **Export: 2 Spuren (A / B)**.
- Die Skala kommt von oben (Grundton/Skala). Jede 4 Takte windet sich die Helix weiter – endlos, nie gleich. **HELIX WÜRFELN** = neue Melodie bei gleichen Einstellungen.
- Das Bild zeigt die **echten MIDI-Noten** (A türkis, B violett), der gerade gespielte Ton leuchtet weiß. „MIDI speichern“ / Ziehen exportiert 4 Takte Helix.

## STERN-REISE (ARP & AKKORDE → MUSTER → Muster „Stern-Reise“)
Eine Taste halten = die ganze Geschichte der zwei Pole erklingt, auf deinem Ton, und das Bild baut sich mit:
1 Spirale · 2 Mutter-Skalen (+ Pol) · 3 Spiegel (− Pol) · 4 Quarten → Quinten · 5 Dur & Moll · 6 Terz-DNA · 7 Torus.
- **Reise-Tempo**: 1/4 … 1/32 (zum Song-BPM) oder „Frei (ms)“.
- **Länge pro Kapitel**: Natürlich (auf ganze Takte aufgefüllt) oder genau 1/2/4/8 Takte – passt ins Arrangement.
- **Kapitel-Knöpfe** unten: an/aus. Nur eins an = dieses Kapitel in Schleife (z. B. „Dur & Moll“ als Pad).
- **Oktave**, **Cluster weich** (Zusammenklänge max. 4 Töne), **Skalen-Modus** (Strict / Constrain / Hybrid – in Hybrid sind die Akzent-Töne etwas leiser und kurz), Velocity Min/Max gilt auch hier.
- **Intelligenz ↔ Chaos**: 0 = die Reise wie gebaut. Höher = aus den Tönen der Sterne entstehen neue Melodien (im Modus Strict aus den Tönen der jeweiligen Struktur, sonst aus deiner Skala) (Motive mit Frage & Antwort, neue Rhythmen, Oktaven, gebrochene Akkorde), 100 % = ganz neu, mit Ratchets. Akkordtöne auf den schweren Zählzeiten, Phrasen enden auf Grundton oder Quinte, keine Sprünge über eine Oktave. Die Länge der Kapitel bleibt gleich.
- **NEU WÜRFELN**: neue Melodie bei gleicher Einstellung – das Ergebnis wird mit dem Projekt gespeichert.
- **Entwickeln**: (mit Chaos über 0) jeder Durchlauf der Reise klingt ein Stück anders.
- Loslassen stoppt; mit „Halten (Latch)“ läuft sie weiter. **MIDI speichern / ziehen** exportiert die ganze Reise.

## Auswahl: Würfeln & Fill
- Noten markieren + **⌥/Alt + WÜRFELN** = nur dieser Bereich wird neu (Rhythmus und Töne), der Rest bleibt.
- Bassline: Noten markieren + **FILL** = in genau diesen Bereich kommt ein Bass-Fill (Art über den Regler „Bass-Fill“, Zufall = jedes Mal anders, manchmal als durchgehender Lauf).

## Seite ARP (eigene Seite, wie der Arp in Serum 2)
Der Arp ist unabhängig: Oben **ARP ON / ARP OFF** (grün = an, grau = aus) – bei OFF erzeugt der Arp keine Noten, normales Spielen geht weiter. Einschalten – er arpeggiert deine Tasten (NOTEN), Akkorde (AKKORDE), die Akkordfolge oder die **Stern-Reise** (jeder Ton/Zusammenklang der Reise wird arpeggiert). Aus = du hörst die Quelle unverändert.
- **GLOBAL**: Bank ◀▶ (eigene Factory-Bänke: Basis, Psy/Hitech, Melodisch, Rhythmus), Launch Quant (wann der Arp startet), Latch.
- **PATTERN**: Shape ◀▶ (Hoch, Runter, Hoch-Runter, Runter-Hoch, Zufall, Wie gespielt, Zusammenlaufend, Oktav-Pingpong, **Spiegel, Umkehrung, Fraktal, Fibonacci, Spirale, Pendel, Euklid, Wahrscheinlichkeit**), Tempo (BPM oder Hz), Oktaven, Triole, Punktiert.
- **TRANSPOSE**: Richtung (Hoch, Runter, Hoch-Runter, Zufall), **Shift** = um wie viele Skalen-Stufen jeder neue Durchlauf verschoben wird, **Range** = nach wie vielen Durchläufen es wieder von vorn beginnt.
- **PLAYBACK**: Thru (Originalnote klingt mit), Offset, Repeats (∞ oder Anzahl), Gate (Länge), Chance.
- **RETRIGGER**: Launch (neue Phrase), Jede neue Note, Alle 1/2/4 Takte.
- **STEPS** unten: bis 16 Steps, jeder mit eigener Aktion, Tempo (Global, 1/4 … 1/32, Triolen), Chance, Oktave.
- **AN / AUS** pro Step: grün = aktiv, grau = aus (spielt nie), gelb = spielt gerade, rot = beim letzten Durchlauf durch die Chance übersprungen. Alt-Klick = alle Steps umschalten.
- **Aktionen**: Weiter, Zurück, Gleich (Repeat), Zufall, Akkord, Pause (Rest), Halten (Hold), **Skip** (einen Ton überspringen), **Okt. hoch**, **Okt. runter**, **Spiegel** (Ton von der Gegenseite).
- **Statusleiste** über den Steps: PATTERN, TRANSPOSE, PLAYBACK, RETRIG, HOLD, TRIPLET, DOTTED – grün = wirkt gerade, grau = aus (im Hz-Modus sind Triole/Punktiert aus, weil sie dort nicht wirken).
- **RANDOMIZE** = neues Step-Pattern. **EVOLVE** = verändert einzelne Steps (je eine Eigenschaft), **EVO %** bestimmt wie viele – der Rest der Struktur bleibt. Ziehen oder Mausrad auf EVO.

## VERWANDELN (Generator → EXPERTE ▸ → VERWANDELN ▾)
Formt die Melodie musikalisch um – mit Auswahl nur den markierten Bereich, sonst das ganze Pattern. Cmd+Z macht es rückgängig.
- **Spiegel**: Tonfolge rückwärts, der Groove bleibt auf dem Beat.
- **Umkehrung (negative DNA)**: jeder Schritt in die Gegenrichtung, Achse = erster Ton.
- **Transponieren ±1 Stufe**.
- **Quart-Verwandlung (x5) / Quint-Verwandlung (x7)**: Halbtonschritte werden zu Quarten bzw. Quinten (wie die Strahlen im Stern), danach in deine Skala gelegt.
- **Intervalle dehnen / stauchen**: alle Abstände zum ersten Ton doppelt bzw. halb so groß.
- **Rhythmisch verschieben ◀ / ▶**: um einen Step versetzen.
- **Fragmentieren**: ein kurzes Motiv herausnehmen und wiederholen.
- **Wiederholen + variieren**: zweite Hälfte = leicht veränderte Wiederholung der ersten.
- **Skalen-Neukombination**: Rhythmus bleibt, die Töne werden neu verteilt.
- **Rhythmus-Werkzeuge**: Krebs komplett, Euklid-Rhythmus, Fibonacci-Rhythmus, Polymeter 3 gegen 4 / 5 gegen 4, Ghost Notes, Synkopieren, Akzente, Ratchets (Wirbel), Velocity variieren, Tonhöhe variieren, Mutieren (kleine Zufallsänderungen).

## Rhythmus & Intervalle
- **Tempo** jetzt auch **1/2** und **1/1** (Pattern, Arp, Steps).
- **Swing** (Generator: Pattern Live, ARP: Retrigger-Feld): jeder zweite Step kommt später – auch im MIDI-Export.
- **Längen-Zufall** (Lead/Bass): Noten unterschiedlich lang.
- **INTERVALLE ▾** (Generator → EXPERTE): Intervall-Engine an und Gewichte für Gleich, Sekunde, Terz, Quarte, Quinte, Oktave. Die Melodie behält ihr Hoch/Runter, benutzt aber nur die gewünschten Abstände (z. B. nur Quarten + Quinten). Wirkt beim Würfeln und beim Drehen der Regler.

## Seite DIALOG
Auf der Seite DIALOG hört das Plugin zu (der Generator ist dort aus). Du musst nicht Klavier spielen können – zufällige Töne reichen.
- **Antwort (Call & Response)**: spiel ein paar Töne, lass los – nach einer kurzen Pause antwortet das Plugin ab dem nächsten Beat. Es nimmt deine Geste (Richtung, Rhythmus, Start/Ziel, Sprünge) und baut eine saubere Phrase in der Skala.
  - **Antwort-Art**: Variation, Gegenrichtung, Spiegel, Oktav-Antwort, Intervall-Antwort, Rhythmus-Antwort, Neue verwandte Melodie, Zufall, **Krebs** (rückwärts), **Komplement** (die Töne, die du nicht gespielt hast), **Fraktal-DNA** (dein Motiv in sich verschachtelt), **Harmonisch** (Terzen/Quinten über dir), **Frage & Antwort** (gleicher Anfang, Schluss auf dem Grundton).
  - **Aufräumen**: wie stark dein Spiel auf Raster und Skala gezogen wird. **Phrasen-Länge**: wie gespielt oder 1/2/4 Takte.
  - **Entwicklung**: wenig = jede Antwort bleibt nah an der letzten, viel = jedes Mal neu. **Einfrieren**: die letzte Antwort festhalten. **NEU ANTWORTEN**: neue Antwort auf deine letzte Phrase.
- **Wege**: eine Note spielen und halten – 4 Wege entstehen (Akkord, Quart/Quint, Schritte, Sprung). Den Weg wählst du per Klick auf die Bahn oder Regler „Weg“; **Weg-Länge**, **Entfernung** (wie weit weg vom Startton), **NEUE WEGE**.
- **Gegenstimme live**: während du spielst, läuft eine zweite Stimme im eingestellten Tempo in Gegenbewegung (Terzen, Sexten, Quinten).
- **Intelligenz ↔ Chaos**: 0 = streng in Skala und Harmonie, Mitte = sinnvolle Überraschungen, 100 % = experimentell.
- **Tempo / Raster**, **Oktave**, **Eigene Noten hören** (Thru). MIDI speichern / ziehen exportiert die Antwort bzw. den gewählten Weg.

- **MIDI-Export / Ziehen** (Modus Antwort): **ORIGINAL** = nur deine gespielten Noten, **RESPONSE** = nur die Antwort, **COMPLETE DIALOG** = beides mit den echten Abständen (Zeit, Länge, Velocity, Tonhöhe bleiben). Gilt für „MIDI speichern…“ und für den Clip, den du nach Cubase ziehst.
- **2 Spuren**: bei COMPLETE eine MIDI-Datei mit Spur 1 „User Input“ und Spur 2 „Generated Response“ (Tempo aus der DAW). Aus = alles auf einer Spur. Die Länge wird auf ganze Takte aufgefüllt, doppelte Noten werden zusammengelegt.

## Seite STIMMEN (Multi-Layer)
Taste halten = bis zu 5 Melodien laufen gleichzeitig, alle auf deinem Kanal. Jede Stimme baut ein Motiv (Struktur) und entwickelt es bei jeder Wiederholung ein wenig weiter.
- **Art**: Schnelle Melodie, Spiegel von 1, Parallel zu 1 (Terz/Quarte/Quinte/Sexte/Oktave), Echo von 1, Begleitung, Puls (Grundton).
- **Tempo** pro Stimme (1/1 … 1/32, Triolen) und **Länge** (Steps pro Loop) – verschiedene Längen = Polyrhythmus/Polymeter (z. B. 16 gegen 12).
- **Dichte**, **Wahrscheinlichkeit**, **Chaos**, **Oktave**, **Velocity** pro Stimme; Häkchen „Stimme n“ = an/aus.
- **Mute / Solo** pro Stimme (wie im Mixer: sobald eine Stimme Solo hat, klingen nur die Solo-Stimmen).
- **Kanal** pro Stimme: 0 = auf dem Hauptkanal des Plugins, 1–16 = eigener MIDI-Kanal (in Cubase/Ableton eine eigene Spur mit diesem Kanal abhören → jede Stimme auf ein eigenes Instrument).
- **NEU WÜRFELN**: alle Motive neu. **Eigene Noten hören**: deine Taste klingt mit.
- MIDI speichern / ziehen exportiert die aktiven Stimmen (Länge = „Wiederh.“ in Takten). **Export: 1 Spur/Stimme** an = eine Spur pro Stimme mit ihrem Kanal, aus = alles auf einer Spur.


### STIMMEN 2.0 – Chaos, Aktivität, Harmonie, Evolution
Oben: **DICE** (neue Variante; Shift-Klick würfelt auch Tempo, Länge, Dichte, Oktave) · **MUTATE** (einige Stimmen kontrolliert verändern) ·
**EVOLVE** (ein Entwicklungsschritt) · **RESET** (zurück zum Original) · **LFO-ZIELE ▾** (LFO direkt auf ein Stimmen-Ziel legen).
**LOCK** an einer Stimme schützt ihr Motiv vor DICE, MUTATE, EVOLVE und Evolution (sie folgt nur dem Grundton).

**CREATIVE**: Stimmen-Aktivität, Wechsel-Raster, Chaos, Dichte, Max. Stimmen, Harmonie, Evolution, Pausen, Spannung, Variation – und das Stimmen-Netz
(Knoten leuchten beim Spielen, Linien = gleichzeitig aktive Stimmen, Punkte am Knoten = Motive im Gedächtnis).
**ADVANCED**: STIMMEN (alle Einzelregler) · DICHTE & HARMONIE · EVOLUTION · RHYTHMUS & AUSDRUCK.

- **Aktivität**: Alle zusammen, Abwechselnd, Zufällige Stimme, Nacheinander, Ruf & Antwort, Sparsam, Schichten (aufbauen), Fraktal (1,2,1,3,1,2,1,4 …).
  **Max. Stimmen** 1–5: z. B. 5 Stimmen erzeugt, aber nur 2 spielen gleichzeitig. Gewechselt wird immer auf dem Raster („Wechsel alle“).
- **Dichte & Raum**: Dichte, Pausen, Noten-Chance, Überlappung (wenig = Stimmen weichen sich aus), Stille-Abschnitte, Dichte-Welle.
- **Harmonie**: wie stark die Stimmen aufeinander hören (Skala, keine Reibungen, Stimmführung, Oktav-Abstand, gehaltener Akkord auf schweren Zeiten);
  **Spannung** erlaubt Reibung auf leichten Zeiten.
- **Evolution**: Tempo (wie oft), Mutation (Wahrscheinlichkeit), Komplexität, Wiederholung (frühere Motive kommen wieder), Variation, Gedächtnis, Rekursion;
  **Verfahren**: Wahrscheinlichkeit (Gauß), Markov-Kette, Fibonacci, Fraktale Rekursion, Zellautomat, Modulo, Chaos (logistische Abbildung). Alles bleibt in der Skala.
- **Rhythmus & Ausdruck**: Auswahl verschieben, Rhythmus-Variation (Ratchets), Notenlänge, Velocity, Oktave.
- Jeder dieser Regler kann per LFO moduliert werden (Griff ziehen oder LFO-ZIELE ▾). Der MIDI-Export folgt denselben Regeln.

## Seite LFO
4 LFOs wie in Serum, unten die Matrix „Quelle → Ziel → Stärke“ mit Live-Anzeige.
- **Form**: Sinus, Dreieck, Säge auf/ab, Rechteck, S&H (Zufall), S&H Smooth, Sample & Glide, **Eigene** (direkt in die Anzeige zeichnen), **Exponentiell**, **Logarithmisch**, **Fibonacci** (Stufen im goldenen Verhältnis), **Stufen-Zufall**.
- **Tempo**: zum Song (8 Takte … 1/32, Triolen, punktiert) oder **Hz** (Häkchen).
- **Smooth** (glättet), **Rise** (einblenden in Beats), **Delay** (wartet in Beats), **Phase**, **Retrigger** (frei zum Song oder pro Taste).
- **Matrix** (8 Zeilen): Quelle LFO 1–4 → Ziel **MIDI CC** (Nummer wählen), **Pitchbend**, **Velocity**, **Notenlänge**, **Dichte (Generatoren)** (dünnt die Generatoren aus oder füllt sie) oder **Oktave (Generatoren)** (± 1 Oktave), Stärke −100 … +100 %.
- **Serum steuern**: Ziel „MIDI CC“, z. B. CC 21. In Serum Rechtsklick auf den Regler (z. B. Cutoff) → **MIDI Learn**, dann in FractalKeys bei der Zeile kurz die Stärke bewegen oder eine Taste spielen – Serum lernt den CC. Fertig.

## GENERATOR-ZENTRALE (Seite GENERATOREN)
13 Generatoren, jeder mit eigener Karte: **Klassischer Stern, Torus, Helix / Endlos, Coltrane-Dreieck, Messiaen-Modus, Stern-Reise, Mirror / Spiegel, Terz-DNA, Golden Spiral, Fractal Branches, Dual Helix, Concentric Circles, Triad Generator**.
1. **MASTER** an, bei den gewünschten Generatoren **ON** (mehrere gleichzeitig möglich – jeder mit eigenem Tempo).
2. **Taste halten** = Grundton (oder „mit Song spielen“ ohne Taste). Der Arp wird dafür nicht gebraucht.
- Auf jeder Karte: **▶ Start** (Reise beginnt von vorn), **■ Stop** (pausiert), **↺ Reset** (zurück zum Motiv), **Tempo**, **Chaos**, **Intelligenz**, **Evolution**, **Dichte**, **Oktave** und eine Mini-Anzeige mit dem aktuellen Abschnitt der Reise.
- **DETAIL**: große Ansicht + alle Einstellungen (Output Melody/Arpeggio/Rhythm/Harmony, Faktor, Kombination Independent/Follow/Response/Evolution/Layer, Reise-Tempo, Chance, Velocity, Kreativität, Intervall-Bereich, MIDI-Kanal, Gate, Swing, Humanize, Startversatz, Phase, Hz, Mute/Solo).

**Die Reise** – jeder Durchlauf (4 Takte) ist ein Abschnitt: **A** Motiv → **A'** Variation → **B** neuer Bereich → **B'** → **A''** Rückkehr (rhythmisch versetzt) → **C** Entwicklung (Kernmotiv sequenziert) → **C'** Gegenbewegung → **A** Ursprung – dann von vorn, mit neuen Variationen. Den „neuen Bereich“ findet jeder Generator auf seine Art: Torus wechselt zum Nachbar-Akkord (Quinte), Coltrane springt eine große Terz zum nächsten Zentrum, Messiaen eine kleine Terz (Symmetrie), der Stern zum nächsten Strahl, Helix dreht weiter, Mirror/Dual Helix spiegeln, Concentric Circles rotieren, Fractal Branches verzweigen.
- **Chaos** (0–100 %): wie stark sich die Musik verändert – 0 % jede Wiederholung gleich, 25 % kleine Änderungen, 50 % deutlich neue Verläufe und Rhythmen, 75–100 % große Sprünge, Oktavsprünge, neue Rhythmen. Die Identität des Generators bleibt.
- **Intelligenz** (0–100 %): wie musikalisch zusammenhängend – hoch = Akkordtöne auf den Schlägen, Motiv bleibt erkennbar, große Sprünge werden aufgefangen, Phrasen lösen zum Grundton auf; niedrig = freier, experimenteller.
- **Evolution**: wie weit die Reise geht (unter 12 % bleibt sie beim Motiv, bis 45 % kurze Reise A–A'–A–B, darüber die ganze Reise). **Reise-Tempo**: neuer Abschnitt jeden / jeden 2. / jeden 4. Durchlauf.
- Coltrane, Messiaen und Stern-Reise spielen auch Töne außerhalb deiner Skala (ihre Identität); bei Intelligenz ≥ 85 % rasten sie in die Skala ein.
- **A/B**: **NEUE VARIATION** erzeugt B, **A/B** wechselt, **< >** blättert durch die Variationen, **ÜBERNEHMEN** macht B zu A, **VERWERFEN** geht zurück zu A, **ORIGINAL** = Ausgangsmotiv.
- **GLOBAL ▾**: verschiebt Intelligenz, Kreativität, Chaos, Evolution, Dichte und Spannung für alle zusammen (Mitte = neutral).
- **MIDI-Clip ziehen / speichern**: exportiert die Reise – so viele Durchläufe wie „Wiederh.“ (4x = 16 Takte), auf Wunsch eine Spur pro Generator.

## KOSMOS-GEOMETRIE (alt, Seite KOSMOS ist ausgeblendet) – Formen und Mathematik als Melodie

Im KOSMOS unter **Muster → „Geometrie (Formen & Mathematik)“**. Eine Taste halten genügt – die Taste selbst ist nicht zu hören, nur die Melodie (Schalter **Eigene Taste hören**, falls gewünscht).

**Formen:** Spirale · Rose · Lissajous · Spirograph · Torus-Knoten · Fraktal (Drachenkurve) · Fibonacci (Sonnenblume) · Zellautomat · Lorenz-Chaos · Mandala · Unmögliche Treppe (endlos steigend) · Primzahlen · Verzweigung.

**So wird aus der Form Musik:** Winkel = Tonstufe (eine Umdrehung = eine Oktave deiner Skala), Abstand zur Mitte = Oktave und Lautstärke, die Mitte = Pause, scharfe Kurven = Akzent, Stillstand = gehaltener Ton. Alle Töne bleiben in deiner Tonart.

**Form-Regler:** Rotation · Ausdehnen (links zusammenziehen, rechts ausdehnen) · Verzerren · Symmetrie (1×–8×, die Form wird mehrfach um die Mitte gelegt) · Komplexität (Blätter, Verhältnisse, Tiefe, Regel – je nach Form) · Evolution (die Form dreht, atmet und wandert mit jedem Durchlauf weiter).

**Spiel-Regler:** Tempo · Chaos · Dichte · Länge · Gate · Oktaven · Swing · NEUES MOTIV.

Die Stern-Reise klingt wieder genau wie im Original (7 Kapitel).

## Neu: Bedienung, Akkorde KREATIV

**Oben in der Leiste:** GENERATOR · KOSMOS · DIALOG · STIMMEN und daneben MATRIX · AKKORDE · EINSTELLUNGEN (öffnen ihr Fenster unten, nochmal klicken = zu). Unten bleiben ARP und LFO.

**Ein/Aus:** ARP, AKKORDE (Power-Knopf am Reiter oben), DIALOG und STIMMEN haben eigene Power-Knöpfe. Seiten, die du nicht ansiehst, sind automatisch pausiert – **außer den Akkorden**: sind sie an, laufen sie bewusst auf KOSMOS, DIALOG und STIMMEN mit (Zusammenspiel). „Akkorde hören“ aus = sie geben nur den Akkord vor.

**Gegenstimme (DIALOG):** du hörst nur die Gegenstimme. Deine eigenen Noten nur mit „Eigene Noten hören“ (Standard aus).

**AKKORDE · KREATIV** (wirkt nur beim Abspielen, die Folge selbst bleibt; alles auf 0 = Klang wie bisher):
- **Spannung:** 0 wie gebaut · Mitte verträumt (9, 7, 11) · rechts dissonant (b9, #11, Cluster)
- **Evolution:** ab der 2. Runde verändert sich jede Wiederholung leicht (Umkehrungen, Verdopplung, ausdünnen)
- **Chaos:** kontrollierte Zufälligkeit (Mittelstimme weicht aus, Schläge fallen weg, Lautstärke lebt)
- **Voicing:** Offen (Drop 2), Weit, Umkehrung höher/tiefer, Wandernd
- **Melodie aus Akkorden:** 8tel oder 16tel – auf schweren Zeiten Akkordtöne, dazwischen Durchgangstöne
- **Rhythmus** (links): neu Arpeggio auf/ab (16tel), Arpeggio 8tel, Stabs 3-3-2
- **FRAKTAL ▾:** Folge aus Fibonacci, Goldenem Schnitt, Selbstähnlichkeit, Sierpinski, Stern-Polygon, Terz-Spirale
- **TRANSFORMIEREN ▾:** rückwärts, spiegeln, Dur↔Moll, Stufe höher/tiefer, Ersatzakkorde, verdoppeln + variieren (gesperrte bleiben, < > geht zurück)
- **Varianten A–D:** leerer Knopf = aktuelle Folge speichern, sonst laden und vergleichen; Rechtsklick = speichern/löschen. Wird im Projekt gespeichert.
- **Stimmführung:** war schon eingebaut – jeder Akkordwechsel bewegt die Stimmen so wenig wie möglich.

## Entwicklungsliste 2 – Bassline, Würfel, Lead-Editor

**Bassline – Standardlänge:** Bei 1/16 klingen alle normalen Noten (0,85–1,0 Steps lang) exakt wie in Hi-Tech 1 (0,925). Kürzere/längere Noten, Rolls und Glides behalten ihre Länge. Die Presets selbst bleiben unverändert – angeglichen wird beim Abspielen, im MIDI-Export und in der Anzeige. Der Notenlängen-Regler (100 %) wirkt darauf wie gewohnt.

**Bassline – Oktave (Cubase-Zählung, C3 = mittleres C):** Du spielst C1 → der Bass kommt auf C1. Anzeige, Vorhören und MIDI-Clip stehen auf Oktave 1. Ein importiertes C1 bleibt C1. „Oktave“ oben = 0 (keine automatische Verschiebung).

**Bass-Würfel (nur Symbol):** baut neue Basslines aus Beats der vorhandenen Presets (alle Skalen-Presets und die generierten). Intern wird der Rhythmus erkannt (Rolling, Offbeat, Triolen, Komplex) – standardmäßig bleibt der Würfel in der erkannten Art. Schalter **Frei** daneben = Arten mischen und ganze Takte kombinieren. Notenlängen bleiben, gesperrte Steps bleiben, Glitches nur über GLITCH. Die Preset-Liste bleibt nach Skalen sortiert.

**Lead – Teilen / Zusammenfügen (EXPERTE):** Noten auswählen → genau diese werden geteilt (lange Noten in der Mitte, eine 16tel in zwei 32tel) bzw. verbunden (eine Note ausgewählt = mit der nächsten verbinden). Ohne Auswahl wie bisher (Blöcke).

**Lead – Noten anklicken:** Jede Note ist mindestens eine Rasterzelle breit anklickbar; kurz rechts neben einer kurzen Note = Länge ziehen.

**Lead – VARIATION ▾:** Stärke 20/50/80 %, was sich ändert (Töne + Rhythmus / nur Töne / nur Rhythmus), Form (frei, aufwärts, abwärts, Bogen, Welle), Komplexität (einfach, harmonisch, komplex), Grenzen (wie Original, eng, weit). VARIATION ERZEUGEN erzeugt jedes Mal eine neue Variante aus dem Original, ORIGINAL holt es zurück. Mit Auswahl ändern sich nur diese Noten. Tonart und Skala bleiben immer.

**Bedienung:** Undo/Redo nur als Pfeile ↶ ↷, Würfel nur als Symbol, die Anzeige „x von y“ ist ausgeblendet.

## Entwicklungsschritt 1 – Seiten und exklusive Module

**Seiten oben:** GENERATOR · KOSMOS · DIALOG · STIMMEN · MATRIX · AKKORDE · EINSTELLUNGEN. Unten bleiben ARP und LFO als aufklappbare Werkzeuge (auch über jeder Seite).

**Musik-Module (immer genau eins aktiv):** GENERATOR, KOSMOS, DIALOG, STIMMEN, AKKORDE. Die gewählte Seite ist das aktive Modul – ein Wechsel beendet alle klingenden Noten des vorigen Moduls, nichts läuft im Hintergrund weiter. Gilt auch ohne geöffnetes Plugin-Fenster (das Modul wird im Projekt gespeichert).

**Werkzeug-Seiten:** MATRIX und EINSTELLUNGEN erzeugen keine Noten – das zuletzt gewählte Musik-Modul läuft weiter, damit du beim Einstellen hörst.

**AKKORDE (eigene Seite):** Taste halten = die Akkordfolge spielt. Kein eigener Ausschalter mehr. Rhythmus: Fläche, Psy-Stabs, Trance-Gate, Pumpen, Gebrochen, Arpeggio auf/ab/8tel, Stabs 3-3-2 und neu **ARP** (der Arpeggiator spielt die Akkorde mit seinen Einstellungen). Der AKKORDE-Modus im GENERATOR (Taste = Akkord) bleibt unverändert; seine Akkord-Art steht links auf der AKKORDE-Seite.

**Eingangsnote:** In STIMMEN und AKKORDE ist deine gedrückte Taste standardmäßig nicht zu hören (nur Steuerung). „Eigene Noten hören“ schaltet sie dazu.

**STIMMEN – Tempo aller Stimmen:** rechts unter dem Export. ¼, ½, punktiert, 1×, triolisch, 2×, 4× – alle Stimmen werden proportional schneller/langsamer, ihre eigenen Tempi und Verhältnisse bleiben, immer im DAW-Takt.
