#pragma once

#include "PluginProcessor.h"
#include "Envelope8Renderer.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>

namespace cz101
{
/** Hardware-style Rate/Level editor for one of the six CZ-101 envelopes.

    Target/line tabs, eight visible step cells, a persistent hardware-timed
    graph, and a selected-step inspector all edit the same ValueTree data that
    is loaded from ROM/sysex and consumed by EnvelopeGenerator8. Rate and Level
    use rotary controls in both layouts; compact places them beside Direction.
*/
class Envelope8Editor final : public juce::Component,
                              private juce::Timer
{
public:
    explicit Envelope8Editor (CZ101Processor& processor);
    ~Envelope8Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void refresh();
    void selectTarget (int index);
    void selectLine (int index);
    void selectStep (int index);
    void setExpanded (bool expanded);

    int getTargetIndex() const noexcept { return targetIndex; }
    int getLineIndex() const noexcept { return lineIndex; }
    int getStepIndex() const noexcept { return stepIndex; }
    bool isCompactLayout() const noexcept { return ! expandedLayout; }

private:
    const Patch::Envelope8Data& currentEnvelope (const Patch&) const noexcept;
    const char* currentNodeName() const noexcept;
    Envelope8Renderer::Options renderOptions (const Patch&) const noexcept;
    juce::ValueTree getOrCreateNode();
    juce::Rectangle<int> graphPlotArea() const;
    int stepAtPosition (juce::Point<float> position) const noexcept;
    void showStepMenu (int step);
    void writeStepValue (bool rate);
    void writeEndStep (int step);
    void writeSustainStep (int step);
    void writeDirection();
    void zeroStepValues (int step);
    void updateSliderStyles();
    void layoutStepCells();
    void timerCallback() override;

    CZ101Processor& proc;
    int targetIndex = 0;
    int lineIndex = 0;
    int stepIndex = 0;
    bool expandedLayout = false;
    bool updatingControls = false;
    bool dragging = false;
    juce::Point<float> dragStartPos;
    int dragStartRate = 0;
    int dragStartLevel = 0;
    std::uint32_t lastHash = 0;
    bool hasLastHash = false;

    juce::ToggleButton targetDca { "DCA" };
    juce::ToggleButton targetDcw { "DCW" };
    juce::ToggleButton targetDco { "DCO" };
    juce::ToggleButton line1Button { "L1" };
    juce::ToggleButton line2Button { "L2" };
    juce::ComboBox endSelector;
    juce::ComboBox sustainSelector;
    juce::Slider rateSlider;
    juce::Slider levelSlider;
    juce::ToggleButton directionButton { "UP" };

    juce::Rectangle<int> targetCell;
    juce::Rectangle<int> lineCell;
    juce::Rectangle<int> statusCell;
    juce::Rectangle<int> endCell;
    juce::Rectangle<int> sustainCell;
    juce::Rectangle<int> graphCell;
    juce::Rectangle<int> stepStripCell;
    juce::Rectangle<int> inspectorCell;
    juce::Rectangle<int> rateCell;
    juce::Rectangle<int> levelCell;
    juce::Rectangle<int> directionCell;
    std::array<juce::Rectangle<int>, 8> stepCells;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Envelope8Editor)
};

} // namespace cz101
