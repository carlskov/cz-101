#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
/** Shows one cycle of the current DCW-shaped waveform, rendered from the
    active oscillator model (mathematical or uPD933). Updates in real-time
    as the user tweaks waveform, DCW, window, or mode parameters. */
class WaveformDisplay : public juce::Component,
                        private juce::Timer
{
public:
    explicit WaveformDisplay (CZ101Processor& processor);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void renderWaveform();

    CZ101Processor& proc;
    std::vector<float> points;

    // Cache key: re-render only when relevant parameters change
    int lastWave = -1;
    int lastDcw = -1;
    int lastWindow = -1;
    int lastMode = -1;
    int lastLevel = -1;

    static constexpr int numPoints = 256;
};

} // namespace cz101
