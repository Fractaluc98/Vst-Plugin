// Rendert die FractalKeys-Oberfläche als PNG (für die Design-Kontrolle im CI).
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"

static void setFloat (FractalKeysProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    for (int cat = 0; cat < 3; ++cat)
    {
        FractalKeysProcessor proc;
        proc.setParamIndex ("mode", 2);
        proc.setParamIndex ("cat", cat);
        setFloat (proc, "genGlide", cat == 0 ? 0.0f : 0.5f);
        setFloat (proc, "genLegato", 0.4f);
        if (cat == 1) proc.setParamIndex ("genLength", 3);
        proc.dice();
        if (cat == 1) proc.glitch (false);
        if (cat != 1) proc.apvts.state.setProperty ("expert", true, nullptr);   // Experten-Zeile prüfen
        if (cat == 2) proc.transformPattern (psy::transform::Invert, {});
        proc.playingStep = 5;

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);   // wie im Host (Treffer-Test für Modulations-Ringe)
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_" + juce::String (cat) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
        ed.reset();
    }
    // Seite ARP & AKKORDE: Muster (Stern, Torus), Akkorde, Sequenzer
    struct Shot { const char* file; int sub; int muster; int ray; bool pole; int jc; int ji; int jcount; int jray; int jpole; };
    const Shot shots[] = { { "ui_3.png", 0, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_4.png", 1, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_5.png", 0, 6, 5, true, 1, 40, 68, 5, 1 }, { "ui_6.png", 0, 6, 5, true, 5, 9, 30, 4, 1 },
                           { "ui_7.png", 0, 6, 5, true, 4, 16, 24, 7, -1 }, { "ui_8.png", 9, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_9.png", 10, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_10.png", 11, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_11.png", 12, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_12.png", 13, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_13.png", 14, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_14.png", 15, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_15.png", 16, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_16.png", 17, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_17.png", 18, 6, 5, true, 7, 6, 12, -1, 1 }, { "ui_18.png", 19, 7, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_19.png", 20, 8, 5, true, -1, 0, 1, -1, 1 }, { "ui_20.png", 21, 8, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_21.png", 22, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_22.png", 23, 1, 5, true, -1, 0, 1, -1, 1 } };
    for (const auto& sh : shots)
    {
        FractalKeysProcessor proc;
        proc.setParamIndex ("mode", 1);
        setFloat (proc, "arpOn", 1.0f);
        setFloat (proc, "arpSteps", 12.0f);
        setFloat (proc, "arpS3A", 5.0f);
        setFloat (proc, "arpS5A", 4.0f);
        setFloat (proc, "arpS8C", 0.5f);
        proc.setParamIndex ("arpMuster", sh.muster);
        proc.setParamIndex ("musterRay", sh.ray);
        setFloat (proc, "musterPole", sh.pole ? 1.0f : 0.0f);
        {
            std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };   // f#m G D C#
            pr[1].ext = 3; pr[2].len = 3; pr[3].locked = true; pr[0].bass = 6;
            proc.setProgression (pr);
        }
        setFloat (proc, "progOn", 1.0f);
        proc.playingChord = 1;
        proc.playingArpStep = 2;
        proc.lastOutputNote = 66 + 5;
        // Seiten: 1 KOSMOS, 3 DIALOG, 4 STIMMEN; Leiste: 9 = ARP, 13 = LFO, 1 = AKKORDE, 15 = MATRIX, 16 = EINSTELLUNGEN; 14 = KOSMOS mit Ringen
        proc.apvts.state.setProperty ("page", (sh.sub == 12 || sh.sub == 17) ? 4 : (sh.sub == 10 || sh.sub == 11) ? 3 : (sh.sub == 22 || sh.sub == 23) ? 0 : 1, nullptr);
        if (sh.sub == 22 || sh.sub == 23)
        {
            setFloat (proc, "arpOn", 0.0f); setFloat (proc, "progOn", 0.0f);
            proc.setParamIndex ("mode", 2);
            proc.setParamIndex ("cat", sh.sub == 22 ? 0 : 1);
            proc.apvts.state.setProperty ("expert", sh.sub == 22, nullptr);
            if (sh.sub == 23) proc.loadBassPreset (0); else proc.dice();
        }
        if (sh.sub == 19) { proc.kzViewMuster = 2; proc.kzChapterUi = 3; }
        proc.apvts.state.setProperty ("vUi", sh.sub == 17 ? 3 : 0, nullptr);
        proc.apvts.state.setProperty ("dock", sh.sub == 9 ? 1 : sh.sub == 13 ? 2 : sh.sub == 1 ? 3 : sh.sub == 15 ? 4 : sh.sub == 16 ? 5 : 0, nullptr);
        if (sh.sub == 0 || sh.sub == 14 || sh.sub == 18 || sh.sub == 19 || sh.sub >= 20) setFloat (proc, "arpOn", 0.0f);
        if (sh.sub == 20) { proc.setParamIndex ("geoForm", 1); setFloat (proc, "geoCplx", 0.5f); proc.kzStepUi = 5; setFloat (proc, "progOn", 0.0f); }
        if (sh.sub == 21) { proc.setParamIndex ("geoForm", 3); proc.setParamIndex ("geoSym", 2); setFloat (proc, "geoRot", 0.2f); setFloat (proc, "geoDist", 0.3f); proc.kzStepUi = 9; setFloat (proc, "progOn", 0.0f); }
        if (sh.sub == 18)
        {
            setFloat (proc, "journeyVar", 0.7f); setFloat (proc, "journeyArc", 0.8f); setFloat (proc, "journeyMotif", 0.5f);
            setFloat (proc, "journeyEndless", 1.0f);
            for (int c = 7; c < 13; ++c) setFloat (proc, ("jCh" + std::to_string (c)).c_str(), 1.0f);
            proc.jSeed = 4812u;
            proc.jOrderCount = 6;
            const int ord[] = { 3, 7, 0, 11, 5, 9 };
            for (int k = 0; k < 6; ++k) proc.jOrder[(size_t) k] = ord[k];
        }
        if (sh.sub == 1) proc.playingChord = 1;
        if (sh.sub == 14) { proc.setParamIndex ("arpMuster", 2); proc.setParamIndex ("mzDir", 4); proc.setParamIndex ("mzRhy", 1); }
        if (sh.sub == 13 || sh.sub == 14 || sh.sub == 15)
        {
            proc.assignLfoToParam (0, "mzChaos");
            proc.assignLfoToParam (1, "mzChaos");
            proc.assignLfoToParam (2, "mzRate");
            proc.assignLfoToParam (3, "noteLen");
            proc.assignLfoToParam (0, "lfo2Hz");
            proc.setSlotBypass (2, true);
            proc.setSlotAmount (1, -0.5f);
            proc.modSmoothed[0] = 0.25f; proc.modSmoothed[1] = -0.2f; proc.modSmoothed[3] = 0.3f;
        }
        if (sh.sub == 13)
        {
            proc.setParamIndex ("lfo1Shape", 8); setFloat (proc, "lfo3HzMode", 1.0f);
            proc.setLfoName (1, "Filter-Wobble");
            for (int i = 0; i < 4; ++i) { proc.lfoValUi[(size_t) i] = 0.6f - 0.4f * (float) i; proc.lfoPhaseUi[(size_t) i] = 0.2f * (float) (i + 1); }
            proc.slotValUi[0] = 0.4f; proc.slotValUi[1] = -0.3f;
        }
        proc.apvts.state.setProperty ("arpSub", sh.sub >= 9 ? 0 : sh.sub, nullptr);
        if (sh.sub == 12 || sh.sub == 17)
        {
            setFloat (proc, "voicesOn", 1.0f);
            proc.setParamIndex ("vgMode", 4); proc.setParamIndex ("vgMax", 3);
            setFloat (proc, "v2Lock", 1.0f);
            setFloat (proc, "vgHarm", 0.7f); setFloat (proc, "vgChaos", 0.35f);
            proc.voicesDemo();
        }
        else if (sh.sub >= 14) {}
        else if (sh.sub >= 10) { setFloat (proc, "dlgOn", 1.0f); proc.setParamIndex ("dlgMode", sh.sub == 10 ? 0 : 1); proc.dialogDemo(); }
        if (sh.sub == 9) proc.loadArpBank (6);
        proc.jChapter = sh.jc; proc.jIndex = sh.ji; proc.jCount = sh.jcount; proc.jRay = sh.jray; proc.jPole = sh.jpole;
        proc.jMask = (1 << 6) | (1 << 11) | (1 << 4);
        proc.lastInputNote = 66;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (sh.file);
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    return 0;
}
