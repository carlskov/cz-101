#include "Controls.h"

namespace cz101
{
int readInt (const juce::AudioProcessorValueTreeState& state, int id)
{
    if (auto* value = state.getRawParameterValue (Parameters::paramId (id)))
        return (int) std::lround (value->load());

    return Parameters::defaultValue (id);
}

//==============================================================================
SectionPanel::SectionPanel (const juce::String& heading)
    : title (heading)
{
    setInterceptsMouseClicks (false, true);
}

void SectionPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

    g.setColour (colours::printing);
    g.setFont (printedFont (12.0f, true));
    g.drawText (title, getLocalBounds().reduced (8, 0).withHeight (headingHeight),
                juce::Justification::centredLeft, false);

    g.setColour (colours::accent);
    g.fillRect (juce::Rectangle<float> (8.0f, (float) headingHeight - 2.0f,
                                        (float) juce::jmin (70, (int) (title.length() * 7.5f)), 2.0f));
}

juce::Rectangle<int> SectionPanel::getContentArea() const
{
    return getLocalBounds().withTrimmedTop (headingHeight).reduced (8, 4);
}

//==============================================================================
ParameterStrip::ParameterStrip (juce::AudioProcessorValueTreeState& state, int paramId)
    : apvts (state), id (paramId)
{
    caption = Parameters::paramName (id);

    hiddenSlider.setRange (Parameters::minValue (id), Parameters::maxValue (id), 1.0);
    hiddenSlider.setVisible (false);
    addChildComponent (hiddenSlider);
    attachment = std::make_unique<juce::SliderParameterAttachment> (
        *apvts.getParameter (Parameters::paramId (id)), hiddenSlider);
    hiddenSlider.addListener (this);

    decrease.setTooltip ("Step down");
    increase.setTooltip ("Step up");
    addAndMakeVisible (decrease);
    addAndMakeVisible (increase);

    decrease.onClick = [this] { step (-1); };
    increase.onClick = [this] { step (1); };

    // Tab order: the selector keys are also reachable from the keyboard.
    decrease.setWantsKeyboardFocus (false);
    increase.setWantsKeyboardFocus (false);

    lastValue = readInt (apvts, id);
    startTimerHz (15);
}

ParameterStrip::~ParameterStrip()
{
    stopTimer();
    hiddenSlider.removeListener (this);
    attachment.reset();
}

void ParameterStrip::resized()
{
    auto area = getLocalBounds();
    const int keyWidth = 24;
    auto keys = area.removeFromRight (keyWidth * 2 + 2);
    const int keyH = juce::jlimit (18, 30, area.getHeight() - 22);

    increase.setBounds (keys.removeFromRight (keyWidth).withSizeKeepingCentre (keyWidth - 2, keyH));
    decrease.setBounds (keys.withSizeKeepingCentre (keyWidth - 2, keyH));
}

void ParameterStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();

    g.setColour (colours::printing.withMultipliedAlpha (0.75f));
    g.setFont (printedFont (11.0f, true));
    g.drawText (caption.toUpperCase(), area.removeFromTop (15), juce::Justification::bottomLeft, false);

    g.setColour (colours::panelDark);
    g.fillRoundedRectangle (area.reduced (0, 1).toFloat(), 3.0f);

    g.setColour (colours::accent);
    g.setFont (printedFont (juce::jmin (24.0f, (float) area.getHeight() * 0.6f), true));
    g.drawText (Parameters::valueText (id, readInt (apvts, id)), area.reduced (10, 0),
                juce::Justification::centredLeft, false);
}

void ParameterStrip::sliderValueChanged (juce::Slider*)
{
    repaint();
}

void ParameterStrip::step (int delta)
{
    const int value = readInt (apvts, id);
    const int next = juce::jlimit (Parameters::minValue (id), Parameters::maxValue (id), value + delta);

    if (next == value)
        return;

    if (auto* param = apvts.getParameter (Parameters::paramId (id)))
        param->setValueNotifyingHost (param->convertTo0to1 ((float) next));

    repaint();
}

void ParameterStrip::timerCallback()
{
    const int value = readInt (apvts, id);

    if (value != lastValue)
    {
        lastValue = value;
        repaint();
    }
}

//==============================================================================
KnobStrip::KnobStrip (juce::AudioProcessorValueTreeState& state, int paramId, const juce::String& text)
    : caption (text)
{
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, true, 30, 16);
    slider.setColour (juce::Slider::textBoxTextColourId, colours::printing);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setRange (Parameters::minValue (paramId), Parameters::maxValue (paramId), 1.0);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::SliderParameterAttachment> (
        *state.getParameter (Parameters::paramId (paramId)), slider);
}

void KnobStrip::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (14));
}

void KnobStrip::paint (juce::Graphics& g)
{
    g.setColour (colours::printing.withMultipliedAlpha (0.75f));
    g.setFont (printedFont (10.0f, true));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::bottomLeft, false);
}

} // namespace cz101
