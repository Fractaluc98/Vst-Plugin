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

Tipp: Mit **Vorhören** oben rechts hat FractalKeys einen eingebauten einfachen Sound, damit du auch ohne zweite Spur etwas hörst.

## Oben: Tonart und Modus

- **Grundton + Skala:** z. B. F# Phrygisch. 50 Skalen, die Psy-Favoriten stehen oben.
- **Tasten:**
  - *Einrasten* – jede Taste ist erlaubt, falsche Töne werden auf den nächsten passenden Ton korrigiert.
  - *Nur weiße Tasten* – jede weiße Taste ist ein Ton der Skala. **C3 = Grundton**, D3 = 2. Stufe usw. Schwarze Tasten sind stumm. Ideal, wenn man nicht Klavier spielt.
  - *Aus* – keine Korrektur.
- **Modus:**
  - **NOTEN** – einzelne Noten, immer richtig.
  - **AKKORDE** – ein Finger spielt einen ganzen Akkord aus der Skala.
  - **ARP** – gehaltene Tasten (oder deren Akkorde) werden im Songtempo arpeggiert.
  - **PATTERN** – Taste halten → die Lead-Sequenz aus dem Generator läuft ab diesem Ton. Andere Taste → Sequenz läuft von dort weiter, immer in der Skala.

## Generator – „erst Rhythmus, dann Töne“

Der Generator arbeitet nach der Methode aus dem Rhythmus-Tutorial:

1. **Komplexität** wählen:
   1. *Jeder Kick* – eine große Note pro Beat (die Basis)
   2. *Groß + Mittel* – große und mittlere Noten gemischt
   3. *Aufgeteilt* – lange Noten werden in kurze geteilt
   4. *Unregelmäßig* – Synkopen und Pausen, ohne dass es „umfällt“
   5. *Wie Sprache* – Silben-Rhythmen: kurz-kurz-lang …
2. **Phrase:** wie lang ein rhythmischer „Satz“ ist (Standard 2 Beats wie im Video).
3. **Abschluss:** zwei kurze Noten am Phrasenende geben Balance.
4. **Struktur:** *Wiederholen (A A)*, *Frage-Antwort (A B)* oder *Variation (A A')*.
5. **Töne:** erst *Ein Ton (straight)*, dann *Oktaven*, dann *Grundton-Quinte-Oktave*, ganz frei *Melodie (Skala)*.

**Regler:** Staccato (kurz/lang), Umfang und tiefste Oktave, **Flach / Wild** (wie oft gesprungen wird), **Anker Kick** (Downbeats bleiben auf dem Grundton), Velocity-Zufall, Akzente, Längen-Zufall, Legato/Slide.

**Buttons:**
- **WÜRFELN** – neues Pattern (gesperrte Steps bleiben).
- **Nur Rhythmus** / **Nur Töne** – nur einen Teil neu würfeln.
- **< >** – durch die letzten Würfe blättern.
- **Sperren lösen**, **Leeren**.

**Pianoroll:** Klick = Note setzen/löschen · Ziehen = Ton ändern · Rechtsklick = Step sperren · Shift+Klick = Slide.

## Rolling Bass + Melodie

Unter **Rhythmus** → *Rolling Bass + Melodie* (Methode aus dem Bassline-Tutorial):

- **Zwei Schichten:** unten der durchgehende Rolling Bass auf dem Grundton, oben einzelne Melodietöne.
- **Bass-Rhythmus:** *K-B-B-B* (3 Bassnoten zwischen den Kicks, klassisch), *K-.-B-B* oder *Offbeat*.
- **Die erste Bassnote nach jeder Kick bleibt immer auf dem Grundton**, die 2. und 3. dürfen hochspringen.
- **Spannung:** In Takt 2 und 4 kommen Spannungstöne (Ton über bzw. Leitton unter dem Grundton) – danach geht es zurück nach Hause. Tipp: In *Phrygisch* ist der Ton über dem Grundton die kleine Sekunde (z. B. G → G#), sehr psy.
- **Entwicklung:** Bei *64 Steps* (4 Takte) bleibt es am Anfang statisch, gegen Ende kommt mehr Bewegung.
- **Bass-Fill:** Übergang am Takt- oder Phrasenende. Varianten: *Absteigend* (in G: D → C → A#), *Aufsteigend*, *Oktav-Wechsel*, *Pendel* (Spannung mit der Sekunde), *Leitton* (Ton unter dem Grundton), *Quint-Fall*, *Dreiklang abwärts* – oder **Zufall**: jedes Würfeln eine andere Variante und Länge. Alle Fills laufen über die Skalen-Stufen und passen damit automatisch zu jeder Skala.
- **Fill-Länge** (1–3 Beats) und **Fill wo** (am Ende, alle 2 Takte, jeder Takt).
- **Flach / Wild** steuert, wie oft Melodietöne kommen, **Umfang Okt.** wie hoch sie gehen.

Tipp: Für eine 4-Takt-Bassline **Länge = 64 Steps** und Pattern-Tempo 1/16.

## Ins Projekt bringen

- Das Feld **„MIDI-Clip hierher ziehen“** mit der Maus direkt auf eine Spur in Cubase ziehen.
- Oder **MIDI speichern…** und die Datei importieren.
- **Export-Okt.** legt die Oktave fest, **Wiederh.** wie oft das Pattern im Clip wiederholt wird.

## Auto-Play

Im PATTERN-Modus mit **Auto-Play mit Song** spielt das Pattern auch ohne Taste, sobald Cubase läuft – praktisch zum Würfeln, während der Loop läuft.
