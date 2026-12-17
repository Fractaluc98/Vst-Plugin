#pragma once
// 16.12.: Mitschreiben, was die DAW dem Plugin schickt (Fehlersuche Loop-Aussetzer).
// Audio-Thread schreibt lock-frei in einen Ringpuffer, ein eigener Schreib-Thread hängt die Zeilen alle 0,5 s an
// Dokumente/FractalKeys/MIDI-Log.txt an. Neue Datei bei jedem Laden des Plugins, höchstens 3 MB.
#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>
#include <array>
#include <vector>
#include <atomic>

class MidiLog : private juce::Thread
{
public:
    enum Type { NoteOn = 1, NoteOff, AllOff, Cc, Jump, Play, Stop, Swallowed, Protected, Silent, Resumed, Restart, Start, OutBar, OutHang, SeamCut };
    struct Entry { int64_t sample; double ppq; int type; int a; int b; int held; };

    // 17.12.: eigener kleiner Schreib-Thread (unabhängig davon, in welchem Thread die DAW das Plugin anlegt).
    // Die Datei entsteht erst beim ersten Eintrag – Plugin-Scan und Tests schreiben nichts.
    MidiLog() : juce::Thread ("FractalKeys MIDI-Log"), buf ((size_t) kSize) { startThread (juce::Thread::Priority::low); }
    ~MidiLog() override { stopThread (2000); flush(); }

    static juce::File logFile()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile ("MIDI-Log.txt");
    }
    std::atomic<int> linesWritten { 0 };
    std::atomic<bool> writeFailed { false };

    // Audio-Thread
    void add (int64_t sample, double ppq, int type, int a = 0, int b = 0, int held = 0) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        if (w - read.load (std::memory_order_acquire) >= (int64_t) kSize) { dropped.fetch_add (1, std::memory_order_relaxed); return; }
        buf[(size_t) (w % (int64_t) kSize)] = { sample, ppq, type, a, b, held };
        write.store (w + 1, std::memory_order_release);
    }

private:
    void run() override { while (! threadShouldExit()) { wait (500); flush(); } }
    void flush()
    {
        if (full) { read.store (write.load (std::memory_order_acquire), std::memory_order_release); return; }
        juce::String out;
        auto r = read.load (std::memory_order_relaxed);
        const auto w = write.load (std::memory_order_acquire);
        for (; r < w; ++r)
        {
            const auto& e = buf[(size_t) (r % (int64_t) kSize)];
            const double bar = std::floor (e.ppq / 4.0) + 1.0, beat = e.ppq - (bar - 1.0) * 4.0 + 1.0;
            out << juce::String (e.sample).paddedLeft (' ', 12) << "  " << juce::String ((int) bar) << "." << juce::String (beat, 3)
                << " (" << juce::String (e.ppq, 4) << ")  " << name (e.type) << "  " << e.a << " " << e.b << "  gehalten=" << e.held << "\n";
        }
        read.store (r, std::memory_order_release);
        if (const auto d = dropped.exchange (0)) out << "(" << d << " Einträge verloren)\n";
        if (out.isEmpty()) return;
        if (file == juce::File())
        {
            file = logFile();
            file.getParentDirectory().createDirectory();
            file.replaceWithText ("FractalKeys MIDI-Log " + juce::Time::getCurrentTime().toString (true, true) + "\n"
                                  "Spalten: Sample  Takt.Beat (PPQ)  Ereignis  Werte  gehaltene Tasten\n");
        }
        if (file.getSize() > 3 * 1024 * 1024) { file.appendText ("--- Log voll (3 MB), Ende ---\n"); full = true; return; }
        if (file.appendText (out)) { linesWritten.fetch_add (out.retainCharacters ("\n").length()); writeFailed = false; }
        else writeFailed = true;
    }
    static const char* name (int t)
    {
        switch (t)
        {
            case NoteOn: return "NOTE-ON  "; case NoteOff: return "NOTE-OFF "; case AllOff: return "ALLE-AUS "; case Cc: return "CC       ";
            case Jump: return "LOOP-SPRUNG"; case Play: return "PLAY     "; case Stop: return "STOP     ";
            case Swallowed: return "OFF IGNORIERT (Loop)"; case Protected: return "ALLE-AUS: neue Taste geschuetzt";
            case Silent: return "!!! STUMM, obwohl Taste gehalten"; case Resumed: return "spielt wieder"; case Restart: return "Neustart Pattern"; case Start: return "PLUGIN AKTIV (prepareToPlay)";
            case OutBar: return "AUSGABE letzter Takt: Noten / klingend";
            case OutHang: return "!!! AUSGABE-NOTE HAENGT (Note / Kanal)";
            case SeamCut: return "Loop-Sprung: alte Noten beendet";
            default: return "?";
        }
    }
    juce::File file;
    static constexpr int kSize = 4096;
    std::vector<Entry> buf;   // im Heap – das Plugin-Objekt bleibt klein
    std::atomic<int64_t> write { 0 }, read { 0 }, dropped { 0 };
    bool full = false;
};
