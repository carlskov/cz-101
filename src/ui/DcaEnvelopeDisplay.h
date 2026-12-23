#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
/** Shows the DCA (amplitude) envelope contour within the ENVELOPES panel.

    Renders the attack/decay/sustain/release shape using the same timing
    model as the EnvelopeGenerator. Updates in real-time as the user tweaks
    DCA envelope parameters.
*/
class DcaEnvelopeDisplay : public juce::Component,
                           private juce::Timer
{
public:
    explicit DcaEnvelopeDisplay (CZ101Processor& processor);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void renderEnvelope();

    CZ101Processor& proc;
    std::vector<float> envelopePoints;

    int lastAttack = -1;
    int lastDecay = -1;
    int lastSustain = -1;
    int lastRelease = -1;
    int lastEnv8Hash = -1;
    bool lastEnv8Active = false;

    static constexpr int numPoints = 128;
};

} // namespace cz101
