#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cz101
{
/** The small LCD-style oscilloscope of the CZ-101 display panel: shows the
    live output waveform, the voice count and the current DCW value. */
class ScopeComponent : public juce::Component,
                       private juce::Timer
{
public:
    explicit ScopeComponent (CZ101Processor& processor);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    CZ101Processor& proc;
    float peak = 0.0f;
    int activeVoices = 0;
};

} // namespace cz101
