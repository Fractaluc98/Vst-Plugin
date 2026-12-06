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
        proc.playingStep = 5;

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_" + juce::String (cat) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
        ed.reset();
    }
    {
        // Arp-Sequenzer (AKKORDE + ARP)
        FractalKeysProcessor proc;
        proc.setParamIndex ("mode", 1);
        setFloat (proc, "arpOn", 1.0f);
        setFloat (proc, "arpSteps", 12.0f);
        setFloat (proc, "arpOct", 2.0f);
        setFloat (proc, "arpS3A", 5.0f);   // Pause
        setFloat (proc, "arpS5A", 4.0f);   // Akkord
        setFloat (proc, "arpS7R", 6.0f);   // 1/32
        setFloat (proc, "arpS8C", 0.5f);
        setFloat (proc, "arpS9O", 1.0f);
        setFloat (proc, "arpS10A", 3.0f);  // Zufall
        setFloat (proc, "arpS11A", 6.0f);  // Halten
        proc.playingArpStep = 2;
        proc.apvts.state.setProperty ("page", 1, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_3.png");
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    return 0;
}
