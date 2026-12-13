#pragma once
// 13.12.2026: Jeder an einen Parameter angebundene Regler merkt sich seine Parameter-ID (Eigenschaft „fkParamId“).
// So findet das LFO-Ziehen jeden Regler – auch auf der Akkordseite, im JAM-/EVOLVE-Fenster, bei ARP und KOSMOS.
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

inline void fkTag (juce::Component& c, const juce::String& paramId) { c.getProperties().set ("fkParamId", paramId); }

template <typename Attachment, typename Comp>
std::unique_ptr<Attachment> fkAttach (juce::AudioProcessorValueTreeState& st, const juce::String& paramId, Comp& c)
{
    fkTag (c, paramId);
    return std::make_unique<Attachment> (st, paramId, c);
}
