// Dialog-Export: Originalzeiten, Längen, Velocities bleiben; keine Doppel-Events; keine überlappenden gleichen Töne.
#include "core/MidiExport.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace psy;
using namespace psy::midiexport;
int main()
{
    std::vector<dialog::NoteIn> phrase { { 0.0, 0.5, 60, 0.9f }, { 0.5, 0.25, 63, 0.7f }, { 1.0, 1.0, 67, 0.8f }, { 1.0, 1.0, 67, 0.5f } };   // letzte = doppelt
    std::vector<dialog::NoteOut> resp { { 0.0, 0.5, 67, 0.8f }, { 0.5, 0.5, 65, 0.6f }, { 1.0, 2.0, 60, 0.9f } };
    const double shift = 1.5, respStart = 4.0;   // Phrase begann auf Zählzeit 2+, Antwort auf Takt 2

    auto c = dialogExport (phrase, resp, shift, respStart, DialogKind::Complete);
    assert (c.user.size() == 3 && c.response.size() == 3);            // Doppel entfernt
    assert (std::abs (c.user[0].startSteps - 1.5) < 1e-9 && std::abs (c.user[0].lengthSteps - 0.5) < 1e-9);
    assert (std::abs (c.user[0].velocity - 0.9f) < 1e-6 && c.user[0].note == 60);
    assert (std::abs (c.response[0].startSteps - 4.0) < 1e-9 && c.response[2].note == 60);
    assert (std::abs (c.response[2].lengthSteps - 1.9) < 1e-9);         // wie live gespielt (95 %)
    assert (std::abs (c.lengthBeats - 8.0) < 1e-9);                     // auf ganze Takte

    auto o = dialogExport (phrase, resp, shift, respStart, DialogKind::Original);
    assert (o.response.empty() && o.user.size() == 3 && std::abs (o.lengthBeats - 4.0) < 1e-9);
    auto r = dialogExport (phrase, resp, shift, respStart, DialogKind::Response);
    assert (r.user.empty() && std::abs (r.response[0].startSteps) < 1e-9);   // eigene Spur beginnt im Takt der Antwort

    // überlappende gleiche Töne werden gekürzt (sonst hängt die Note in der DAW)
    auto cl = cleanNotes ({ { 0.0, 2.0, 60, 0.8f }, { 1.0, 1.0, 60, 0.8f }, { 0.0, 0.0, 62, 0.8f } });
    assert (cl.size() == 3);
    for (auto& n : cl) assert (n.lengthSteps > 0.0);
    for (size_t i = 0; i < cl.size(); ++i)
        for (size_t j = i + 1; j < cl.size(); ++j)
            if (cl[i].note == cl[j].note) assert (cl[i].startSteps + cl[i].lengthSteps <= cl[j].startSteps + 1e-9);
    std::cout << "dialog export ok\n";
}
