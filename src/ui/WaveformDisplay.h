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

    When 8-stage DCW is active, the left (envelope) pane is interactive:
    click to select, drag to edit rate/level, scroll to fine-tune,
    right-click to toggle sustain, shift+click to set end step.
*/
class WaveformDisplay : public juce::Component,
                        private juce::Timer
{
public:
    explicit WaveformDisplay (CZ101Processor& processor);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void renderWaveform();
    void renderEnvelope();
    juce::Rectangle<int> getEnvelopeArea() const;

    CZ101Processor& proc;
    std::vector<float> points;       // waveform cycle data
    std::vector<float> envelopePoints; // envelope contour data

    // 8-stage editor state (for DCW envelope, left pane)
    int selectedStep = -1;
    bool isDragging = false;
    juce::Point<float> dragStartPos;
    int dragStartRate = 0;
    int dragStartLevel = 0;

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
