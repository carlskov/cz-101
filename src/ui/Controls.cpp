#include "Controls.h"

namespace cz101
{
namespace
{
// Shared by every strip slider: the strips paint their own bar and value, so
// the slider look is the transparent CzStripLookAndFeel.
CzStripLookAndFeel& stripLookAndFeel()
{
    static CzStripLookAndFeel lnf;
    return lnf;
}
}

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

    valueSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueSlider.setRange (Parameters::minValue (id), Parameters::maxValue (id), 1.0);
    valueSlider.setTooltip ("Drag to set the " + caption.toLowerCase());
    valueSlider.setWantsKeyboardFocus (false);
    valueSlider.setLookAndFeel (&stripLookAndFeel());
    addAndMakeVisible (valueSlider);
    attachment = std::make_unique<juce::SliderParameterAttachment> (
        *apvts.getParameter (Parameters::paramId (id)), valueSlider);
    valueSlider.addListener (this);

    lastValue = readInt (apvts, id);
    startTimerHz (15);
}

ParameterStrip::~ParameterStrip()
{
    stopTimer();
    valueSlider.removeListener (this);
    valueSlider.setLookAndFeel (nullptr);
    attachment.reset();
}

void ParameterStrip::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (15);                     // the caption strip
    valueSlider.setBounds (area.reduced (0, 1)); // the value bar IS the control
}

void ParameterStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();

    g.setColour (colours::printing.withMultipliedAlpha (0.75f));
    g.setFont (printedFont (11.0f, true));
    g.drawText (caption.toUpperCase(), area.removeFromTop (15), juce::Justification::bottomLeft, false);

    const auto bar = area.reduced (0, 1);

    g.setColour (colours::panelDark);
    g.fillRoundedRectangle (bar.toFloat(), 3.0f);

    // Position fill, from the left edge up to the value, with a brighter edge
    // where it ends. The slider on top paints nothing; this is the readout.
    const float proportion = (float) valueSlider.valueToProportionOfLength (valueSlider.getValue());
    const auto fill = bar.toFloat().withWidth (proportion * (float) bar.getWidth());

    if (fill.getWidth() > 1.0f)
    {
        g.setColour (colours::accent.withMultipliedAlpha (0.28f));
        g.fillRoundedRectangle (fill, 3.0f);

        g.setColour (colours::accent.withAlpha (0.8f));
        g.fillRect (fill.getRight() - 1.5f, (float) bar.getY(), 1.5f, (float) bar.getHeight());
    }

    g.setColour (colours::accent);
    g.setFont (printedFont (juce::jmin (24.0f, (float) bar.getHeight() * 0.6f), true));
    g.drawText (Parameters::valueText (id, readInt (apvts, id)), bar.reduced (10, 0),
                juce::Justification::centredLeft, false);
}

void ParameterStrip::sliderValueChanged (juce::Slider*)
{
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
