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
        proc.setParamIndex ("mode", 3);
        proc.setParamIndex ("cat", cat);
        setFloat (proc, "genLegato", cat == 0 ? 0.2f : 0.45f);
        if (cat == 1) proc.setParamIndex ("genLength", 3);
        proc.dice();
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
    return 0;
}
