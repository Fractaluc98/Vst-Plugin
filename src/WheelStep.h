#pragma once
// Einheitliches Mausrad für alle Auswahlfelder (Phase 5): eine Raste = ein Eintrag, nur unter dem Mauszeiger,
// Trackpads werden gesammelt. Außerhalb der Felder bleibt das normale Scrollen (das Feld verbraucht nur seine eigenen Räder).
#include <juce_gui_basics/juce_gui_basics.h>
#include "core/WheelLogic.h"

namespace fk
{
class StepComboBox : public juce::ComboBox
{
public:
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (! isEnabled() || isPopupActive() || e.eventComponent != this || wheel.deltaY == 0.0f)
        {
            juce::ComboBox::mouseWheelMove (e, wheel);
            return;
        }
        const int step = stepper.feed (wheel.deltaY, wheel.isSmooth, wheel.isReversed, wheel.isInertial);
        const int n = getNumItems(), cur = getSelectedItemIndex();
        if (step == 0 || n <= 0) return;
        const int next = juce::jlimit (0, n - 1, cur + step);
        if (next != cur) setSelectedItemIndex (next, juce::sendNotificationAsync);
    }

private:
    psy::WheelStepper stepper;
};
}
