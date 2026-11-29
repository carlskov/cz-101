#pragma once

#include "LookAndFeel.h"
#include "Parameters.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

namespace cz101
{
/** Reads a parameter's displayed value from the APVTS (message thread). */
int readInt (const juce::AudioProcessorValueTreeState& state, int id);

/** Dark panel with a printed section heading and an accent underline. */
class SectionPanel : public juce::Component
{
public:
    explicit SectionPanel (const juce::String& heading);

    void paint (juce::Graphics&) override;
    juce::Rectangle<int> getContentArea() const;

    static constexpr int headingHeight = 20;

private:
    juce::String title;
};

/** One row of the parameter grid.

    The CZ-101 has no knobs for its tone parameters: each one is stepped
    through a fixed list of values with the two selector keys. The row shows
    the parameter name and the value (large printed text), then the "-" and
    "+" keys. */
class ParameterStrip : public juce::Component,
                       private juce::Slider::Listener,
                       private juce::Timer
{
public:
    ParameterStrip (juce::AudioProcessorValueTreeState& state, int paramId);
    ~ParameterStrip() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** The parameter this strip steps (exposed so tests can verify wiring). */
    int getParameterId() const noexcept { return id; }

    static constexpr int preferredHeight = 56;

private:
    void sliderValueChanged (juce::Slider*) override;
    void step (int delta);
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& apvts;
    const int id;
    juce::Slider hiddenSlider;   // carries the parameter attachment
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::TextButton decrease { "-" };
    juce::TextButton increase { "+" };
    juce::String caption;
    int lastValue = -99999;
};

/** Slim horizontal slider with a caption, for the patch-wide controls. */
class KnobStrip : public juce::Component
{
public:
    KnobStrip (juce::AudioProcessorValueTreeState& state, int paramId, const juce::String& caption);

    void resized() override;
    void paint (juce::Graphics&) override;

    static constexpr int preferredWidth = 150;

private:
    juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String caption;
};

} // namespace cz101
