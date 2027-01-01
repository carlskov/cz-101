#pragma once

#include "PluginProcessor.h"
#include "Envelope8Renderer.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
/** Shows the DCA (amplitude) envelope contour within the ENVELOPES panel.

    Renders the attack/decay/sustain/release shape using the same timing
    model as the EnvelopeGenerator. Updates in real-time as the user tweaks
    DCA envelope parameters.

    When 8-stage mode is active, the display is interactive:
    - Click a step segment to select it
    - Drag up/down to edit the step's LEVEL
    - Drag left/right to edit the step's RATE
    - Scroll wheel to fine-tune RATE
    - Right-click to toggle sustain point
    - Shift+click to set end step
    Changes are written directly to the ValueTree and take effect immediately.
*/
class DcaEnvelopeDisplay : public juce::Component,
                           private juce::Timer
{
public:
    explicit DcaEnvelopeDisplay (CZ101Processor& processor);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void renderEnvelope();
    Envelope8Renderer::Options renderOptions() const noexcept;

    CZ101Processor& proc;
    std::vector<float> envelopePoints;

    int lastAttack = -1;
    int lastDecay = -1;
    int lastSustain = -1;
    int lastRelease = -1;
    int lastEnv8Hash = -1;
    bool lastEnv8Active = false;

    // 8-stage editor state
    int selectedStep = -1;
    bool isDragging = false;
    juce::Point<float> dragStartPos;
    int dragStartRate = 0;
    int dragStartLevel = 0;

    static constexpr int numPoints = 128;
};

} // namespace cz101
