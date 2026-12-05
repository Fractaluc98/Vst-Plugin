# FractalKeys – by Fractaluc

MIDI-Lead-Werkzeug (VST3 für Windows und Mac, AU für Mac) für Hitech- und Psytrance-Produktion:
Skalen-Korrektur, Akkorde, Arpeggiator, Pattern-Modus und ein Rhythmus-Generator („erst Rhythmus, dann Töne“).

Die Bedienung steht in [ANLEITUNG.md](ANLEITUNG.md).

## Bauen

Automatisch: Jeder Push baut über GitHub Actions die Windows- und Mac-Version
(Reiter **Actions** → letzter Lauf → unten bei **Artifacts** herunterladen).

Lokal (Windows, Visual Studio 2022 oder neuer mit „Desktopentwicklung mit C++“):

```
cmake -B build -A x64
cmake --build build --config Release --target FractalKeys_VST3
```

Gebaut mit [JUCE](https://juce.com) 8 (wird beim Konfigurieren automatisch geladen).
