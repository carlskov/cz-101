#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
/** Shows the DCW envelope shape (left) and the resulting waveform (right).

    Left half:  DCW envelope contour over time — attack/decay/sustain/release
                shape showing how the phase distortion amount evolves from
                dcwValue toward dcwEnd. Matches the DSP's timing constants
                and easing curves exactly. Release curves toward dcwEnd.
    Right half: One cycle of the mixed waveform (line1 + line2) at the
                sustain-level DCW amount, so tweaking dcwValue, dcwEnd, or
                dcwSustain visibly changes the displayed waveform.

    Updates in real-time as the user tweaks any DCW-related parameter:
    dcwValue, dcwAttack, dcwDecay, dcwSustain, dcwRelease, dcwEnd,
    dcwKeyFollow, waveform, window, or oscillator mode.
*/
class WaveformDisplay : public juce::Component,
                        private juce::Timer
{
public:
    explicit WaveformDisplay (CZ101Processor& processor);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void renderWaveform();
    void renderEnvelope();

    CZ101Processor& proc;
    std::vector<float> points;       // waveform cycle data
    std::vector<float> envelopePoints; // envelope contour data

    // Cache key: re-render only when relevant parameters change
    int lastWave = -1;
    int lastWave2 = -1;
    int lastDcw = -1;
    int lastDcwAttack = -1;
    int lastDcwDecay = -1;
    int lastDcwSustain = -1;
    int lastDcwRelease = -1;
    int lastDcwEnd = -1;
    int lastDcwKeyFollow = -1;
    int lastWindow = -1;
    int lastWindow2 = -1;
    int lastMode = -1;
    int lastLevel = -1;
    int lastLevel2 = -1;
    int lastDcwEnv8Hash = -1;
    bool lastDcwEnv8Active = false;

    static constexpr int numPoints = 256;
    static constexpr int numEnvPoints = 128;
};

} // namespace cz101
