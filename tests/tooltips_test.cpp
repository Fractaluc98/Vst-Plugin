// Phase 8 (Teil 2): Tooltip-Texte höchstens zwei Sätze, nicht zu lang, und jede ID ist ein echter Parameter.
#include "Tooltips.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

int main()
{
    std::ifstream f ("src/PluginProcessor.cpp");
    std::stringstream ss; ss << f.rdbuf();
    const std::string src = ss.str();
    assert (! src.empty());

    int bad = 0, n = 0;
    for (const auto& [id, text] : fk::tooltipTexts())
    {
        ++n;
        const std::string t (text);
        int sentences = 0;
        for (size_t i = 0; i < t.size(); ++i)
            if ((t[i] == '.' || t[i] == '!' || t[i] == '?') && (i + 1 == t.size() || t[i + 1] == ' ')
                && ! (i >= 2 && t.compare (i - 2, 3, "z. ") == 0) && ! (i >= 1 && t.compare (i - 1, 2, "z.") == 0)
                && ! (i >= 2 && t.compare (i - 2, 2, " B") == 0))
                ++sentences;
        if (sentences < 1 || sentences > 2 || t.size() > 220) { std::printf ("Text: %s (%d Sätze, %zu Zeichen)\n", id.c_str(), sentences, t.size()); ++bad; }

        if (id.find ('*') != std::string::npos) continue;   // Platzhalter (LFO 1–4, Akkord-Ebene)
        if (src.find ("\"" + id + "\"") == std::string::npos) { std::printf ("unbekannte ID: %s\n", id.c_str()); ++bad; }
    }
    assert (fk::tooltipFor ("lfo3Smooth") != nullptr);
    assert (fk::tooltipFor ("clStType") != nullptr);
    assert (fk::tooltipFor ("root") == nullptr && fk::tooltipSuppressed ("root"));
    assert (fk::tooltipFor ("channel") == nullptr);
    std::printf ("%d Tooltips, %d Fehler\n", n, bad);
    assert (bad == 0);
    std::printf ("tooltips ok\n");
}
