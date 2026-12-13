#pragma once
// INSTRUMENT IM PLUGIN (wie Scaler „Sounds“): ein VST3-Instrument laden, FractalKeys spielt es direkt –
// die erzeugten MIDI-Noten gehen hinein, der Klang kommt aus FractalKeys heraus (ohne MIDI-Routing in der DAW).
//  - Scan der VST3-Ordner im Hintergrund, Liste in einer Datei gemerkt (abgestürzte Plugins landen auf einer Sperrliste)
//  - Laden/Wechseln auf dem Nachrichten-Thread, der Audio-Thread tauscht nur unter einem kurzen Try-Lock
//  - Zustand (welches Instrument + seine Einstellungen) wird mit dem Projekt gespeichert
#include <juce_audio_processors/juce_audio_processors.h>

class InstrumentHost : private juce::Thread
{
public:
    InstrumentHost() : juce::Thread ("FractalKeys Instrument-Scan")
    {
#if JUCE_PLUGINHOST_VST3
        formats.addFormat (std::make_unique<juce::VST3PluginFormat>());
#endif
        if (auto xml = juce::XmlDocument::parse (listFile())) known.recreateFromXml (*xml);
        loadFavourites();
        recentIds.addLines (recentFile().loadFileAsString()); recentIds.removeEmptyStrings();
    }
    ~InstrumentHost() override { stopThread (4000); closeWindow(); }

    bool supported() const { return formats.getNumFormats() > 0; }

    // ---------------------------------------------------------------- Audio-Thread
    void prepare (double sampleRate, int blockSize)
    {
        sr = sampleRate; bs = std::max (32, blockSize);
        const juce::SpinLock::ScopedLockType sl (lock);
        int ch = 2;
        if (inst != nullptr)
        {
            inst->setRateAndBufferSizeDetails (sr, bs); inst->prepareToPlay (sr, bs);
            ch = std::max (2, std::max (inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()));
        }
        scratch.setSize (ch, std::max (bs, 4096), false, false, true);
        midiCopy.ensureSize (8192);
    }
    // Klang des geladenen Instruments zu buffer addieren; midi = was FractalKeys gerade ausgibt
    void render (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
    {
        const juce::SpinLock::ScopedTryLockType tl (lock);
        if (! tl.isLocked() || inst == nullptr) return;
        const int n = buffer.getNumSamples();
        const int ch = std::max (2, std::max (inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()));
        if (scratch.getNumChannels() < ch || scratch.getNumSamples() < n) return;   // (wird in prepare angelegt)
        juce::AudioBuffer<float> work (scratch.getArrayOfWritePointers(), ch, n);
        work.clear();
        midiCopy.clear();
        midiCopy.addEvents (midi, 0, n, 0);
        // JAM-Makros: gewählte Parameter des Instruments (nur bei Änderung setzen)
        {
            const auto& ps = inst->getParameters();
            for (int m = 0; m < kMacros; ++m)
            {
                const int idx = macroTarget[(size_t) m].load (std::memory_order_relaxed);
                const float v = macroValue[(size_t) m].load (std::memory_order_relaxed);
                if (idx < 0 || idx >= ps.size() || v < 0.0f) continue;
                if (std::abs (v - macroSent[(size_t) m]) < 1e-4f && idx == macroSentIdx[(size_t) m]) continue;
                ps[idx]->setValue (juce::jlimit (0.0f, 1.0f, v));
                macroSent[(size_t) m] = v; macroSentIdx[(size_t) m] = idx;
            }
        }
        inst->processBlock (work, midiCopy);
        for (int c = 0; c < buffer.getNumChannels(); ++c)
            buffer.addFrom (c, 0, work, std::min (c, std::max (0, inst->getTotalNumOutputChannels() - 1)), 0, n, gain);
    }
    bool hasInstrument() const { return loaded.load(); }

    // ---------------------------------------------------------------- JAM-Makros (wie R-Konnekt: ein Regler steuert einen Synth-Parameter)
    static constexpr int kMacros = 4;
    void setMacroValue (int m, float v) { if (m >= 0 && m < kMacros) macroValue[(size_t) m].store (v, std::memory_order_relaxed); }
    void setMacroTarget (int m, int paramIndex) { if (m >= 0 && m < kMacros) { macroTarget[(size_t) m].store (paramIndex); macroSentIdx[(size_t) m] = -2; } }
    int macroTargetOf (int m) const { return m >= 0 && m < kMacros ? macroTarget[(size_t) m].load() : -1; }
    // Liste der automatisierbaren Parameter des geladenen Instruments (Nachrichten-Thread)
    juce::StringArray parameterNames() const
    {
        juce::StringArray out;
        const juce::SpinLock::ScopedLockType sl (lock);
        if (inst == nullptr) return out;
        for (auto* p : inst->getParameters()) out.add (p->getName (60));
        return out;
    }
    juce::String parameterName (int idx) const
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (inst == nullptr || idx < 0 || idx >= inst->getParameters().size()) return {};
        return inst->getParameters()[idx]->getName (40);
    }

    // ---------------------------------------------------------------- Nachrichten-Thread
    juce::String currentName() const { return currentDesc.name; }
    const juce::KnownPluginList& list() const { return known; }
    bool scanning() const { return isThreadRunning(); }
    juce::String scanStatus() const { const juce::ScopedLock sl (statusLock); return status; }

    std::vector<juce::PluginDescription> instruments() const
    {
        std::vector<juce::PluginDescription> out;
        for (auto& d : known.getTypes())
            if (d.isInstrument && ! d.name.containsIgnoreCase ("FractalKeys")) out.push_back (d);
        std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        return out;
    }

    void startScan (std::function<void()> done)
    {
        if (isThreadRunning() || ! supported()) return;
        onScanDone = std::move (done);
        startThread();
    }

    // Lädt ein Instrument (asynchron erzeugt, auf dem Nachrichten-Thread eingesetzt); state = gespeicherter Zustand (optional)
    void load (const juce::PluginDescription& d, const juce::MemoryBlock& state, std::function<void (const juce::String&)> done)
    {
        if (! supported()) { if (done) done (juce::String::fromUTF8 ("Instrumente laden ist in dieser Version nicht verfügbar.")); return; }
        closeWindow();
        juce::WeakReference<InstrumentHost> weak (this);
        formats.createPluginInstanceAsync (d, sr, bs, [weak, d, state, done] (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& err)
        {
            auto* self = weak.get();
            if (self == nullptr) return;
            if (p == nullptr) { if (done) done (juce::String::fromUTF8 ("Konnte „") + d.name + juce::String::fromUTF8 ("“ nicht laden: ") + err); return; }
            p->enableAllBuses();
            p->setRateAndBufferSizeDetails (self->sr, self->bs);
            p->prepareToPlay (self->sr, self->bs);
            if (state.getSize() > 0) p->setStateInformation (state.getData(), (int) state.getSize());
            const int ch = std::max (2, std::max (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()));
            std::unique_ptr<juce::AudioPluginInstance> old;
            {
                juce::AudioBuffer<float> sc (ch, std::max (self->bs, 4096));
                const juce::SpinLock::ScopedLockType sl (self->lock);
                std::swap (self->scratch, sc);
                old = std::move (self->inst);
                self->inst = std::move (p);
                self->currentDesc = d;
                self->loaded = true;
            }
            if (old != nullptr) old->releaseResources();
            old.reset();
            self->rememberRecent (d);
            if (done) done (juce::String::fromUTF8 ("Instrument geladen: ") + d.name);
        });
    }

    void unload()
    {
        closeWindow();
        std::unique_ptr<juce::AudioPluginInstance> old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (inst);
            currentDesc = {};
            loaded = false;
        }
        if (old != nullptr) old->releaseResources();
    }

    void showWindow()
    {
        if (inst == nullptr) return;
        if (window != nullptr) { window->toFront (true); return; }
        if (auto* ed = inst->createEditorIfNeeded())
        {
            window = std::make_unique<Window> (currentDesc.name, ed, [this] { juce::MessageManager::callAsync ([this] { closeWindow(); }); });
        }
    }
    void closeWindow() { window.reset(); }

    // Speichern/Laden mit dem Projekt
    void saveTo (juce::ValueTree& state) const
    {
        state.removeProperty ("hostDesc", nullptr); state.removeProperty ("hostState", nullptr);
        if (inst == nullptr) return;
        if (auto xml = currentDesc.createXml()) state.setProperty ("hostDesc", xml->toString (juce::XmlElement::TextFormat().singleLine()), nullptr);
        juce::MemoryBlock mb;
        inst->getStateInformation (mb);
        state.setProperty ("hostState", mb.toBase64Encoding(), nullptr);
    }
    // beim Laden eines Projekts: auf dem Nachrichten-Thread wiederherstellen
    void restoreFrom (const juce::String& descXml, const juce::String& stateB64)
    {
        if (descXml.isEmpty()) { juce::MessageManager::callAsync ([w = juce::WeakReference<InstrumentHost> (this)] { if (w != nullptr) w->unload(); }); return; }
        juce::PluginDescription d;
        if (auto xml = juce::XmlDocument::parse (descXml)) if (! d.loadFromXml (*xml)) return;
        juce::MemoryBlock mb;
        mb.fromBase64Encoding (stateB64);
        juce::WeakReference<InstrumentHost> w (this);
        juce::MessageManager::callAsync ([w, d, mb]
        {
            if (w == nullptr) return;
            if (w->loaded && w->currentDesc.createIdentifierString() == d.createIdentifierString())
            {
                const juce::SpinLock::ScopedLockType sl (w->lock);
                if (w->inst != nullptr && mb.getSize() > 0) w->inst->setStateInformation (mb.getData(), (int) mb.getSize());
                return;
            }
            w->load (d, mb, nullptr);
        });
    }

    // Favoriten (Herz) – gemerkt in einer Datei, gilt für alle Projekte
    bool isFavourite (const juce::PluginDescription& d) const { return favs.contains (d.createIdentifierString()); }
    void toggleFavourite (const juce::PluginDescription& d)
    {
        const auto id = d.createIdentifierString();
        if (favs.contains (id)) favs.removeString (id); else favs.add (id);
        favFile().replaceWithText (favs.joinIntoString ("\n"));
    }
    std::function<void (const juce::String&)> onInfo;

    // 13.12.: zuletzt benutzte Instrumente (neueste zuerst, max. 8) – gilt für alle Projekte
    std::vector<juce::PluginDescription> recent() const
    {
        std::vector<juce::PluginDescription> out;
        for (auto& id : recentIds)
            for (auto& d : known.getTypes())
                if (d.createIdentifierString() == id) { out.push_back (d); break; }
        return out;
    }
    // 13.12.: eine einzelne Plugin-Datei (.vst3) prüfen und in die Liste aufnehmen – ohne den ganzen Ordner zu scannen.
    // Nachrichten-Thread. Gibt die gefundenen Instrumente zurück (leer = keins / nicht lesbar).
    std::vector<juce::PluginDescription> addFromFile (const juce::File& f)
    {
        std::vector<juce::PluginDescription> out;
        for (int i = 0; i < formats.getNumFormats(); ++i)
        {
            auto* fmt = formats.getFormat (i);
            if (! fmt->fileMightContainThisPluginType (f.getFullPathName())) continue;
            juce::OwnedArray<juce::PluginDescription> found;
            fmt->findAllTypesForFile (found, f.getFullPathName());
            for (auto* d : found)
            {
                known.addType (*d);
                if (d->isInstrument) out.push_back (*d);
            }
        }
        if (auto xml = known.createXml()) xml->writeTo (listFile());
        return out;
    }

private:
    void rememberRecent (const juce::PluginDescription& d)
    {
        const auto id = d.createIdentifierString();
        recentIds.removeString (id);
        recentIds.insert (0, id);
        while (recentIds.size() > 8) recentIds.remove (recentIds.size() - 1);
        recentFile().replaceWithText (recentIds.joinIntoString ("\n"));
    }
    juce::StringArray recentIds;

    struct Window : public juce::DocumentWindow
    {
        Window (const juce::String& name, juce::AudioProcessorEditor* ed, std::function<void()> closed)
            : juce::DocumentWindow (name, juce::Colours::black, juce::DocumentWindow::closeButton), onClosed (std::move (closed))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (ed, true);
            setResizable (ed->isResizable(), false);
            centreWithSize (getWidth(), getHeight());
            setAlwaysOnTop (true);
            setVisible (true);
        }
        void closeButtonPressed() override { if (onClosed) onClosed(); }
        std::function<void()> onClosed;
    };

    static juce::File dir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("FractalKeys");
        d.createDirectory();
        return d;
    }
    static juce::File listFile() { return dir().getChildFile ("Instrumente.xml"); }
    static juce::File favFile() { return dir().getChildFile ("Instrument-Favoriten.txt"); }
    static juce::File recentFile() { return dir().getChildFile ("Instrument-Zuletzt.txt"); }
    static juce::File deadFile() { return dir().getChildFile ("Instrument-Scan-Absturz.txt"); }
    void loadFavourites() { favs.clear(); favs.addLines (favFile().loadFileAsString()); favs.removeEmptyStrings(); }

    void run() override
    {
        for (int f = 0; f < formats.getNumFormats(); ++f)
        {
            auto* fmt = formats.getFormat (f);
            juce::PluginDirectoryScanner scanner (known, *fmt, fmt->getDefaultLocationsToSearch(), true, deadFile(), true);
            juce::String name;
            while (! threadShouldExit())
            {
                { const juce::ScopedLock sl (statusLock); status = juce::String::fromUTF8 ("Suche Instrumente … ") + scanner.getNextPluginFileThatWillBeScanned(); }
                if (! scanner.scanNextFile (true, name)) break;
            }
        }
        if (auto xml = known.createXml()) xml->writeTo (listFile());
        { const juce::ScopedLock sl (statusLock); status = juce::String (instruments().size()) + juce::String::fromUTF8 (" Instrumente gefunden."); }
        juce::MessageManager::callAsync ([w = juce::WeakReference<InstrumentHost> (this)] { if (w != nullptr && w->onScanDone) w->onScanDone(); });
    }

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList known;
    juce::StringArray favs;
    std::unique_ptr<juce::AudioPluginInstance> inst;
    std::array<std::atomic<int>, kMacros> macroTarget { { -1, -1, -1, -1 } };
    std::array<std::atomic<float>, kMacros> macroValue { { -1.0f, -1.0f, -1.0f, -1.0f } };
    std::array<float, kMacros> macroSent { { -1.0f, -1.0f, -1.0f, -1.0f } };
    std::array<int, kMacros> macroSentIdx { { -2, -2, -2, -2 } };
    juce::PluginDescription currentDesc;
    std::atomic<bool> loaded { false };
    mutable juce::SpinLock lock;
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer midiCopy;
    double sr = 44100.0; int bs = 512;
    float gain = 1.0f;
    std::unique_ptr<Window> window;
    std::function<void()> onScanDone;
    juce::CriticalSection statusLock;
    juce::String status;
    JUCE_DECLARE_WEAK_REFERENCEABLE (InstrumentHost)
};
