#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace cz101
{
/** CZ-101 palette: charcoal body, warm grey printing, orange-red accents. */
namespace colours
{
    inline const juce::Colour body      { 0xff2b2b2e };
    inline const juce::Colour panel     { 0xff3a3a3f };
    inline const juce::Colour panelDark { 0xff232325 };
    inline const juce::Colour printing  { 0xffd9d4c7 };
    inline const juce::Colour accent    { 0xffe04a30 };
    inline const juce::Colour accentDim { 0xff8a3526 };
    inline const juce::Colour lcd       { 0xff16211d };
    inline const juce::Colour lcdText   { 0xff8ef0b0 };
    inline const juce::Colour buttonFace{ 0xff4c4c52 };
}

/** Flat hardware-style look: dark panels, printed legends, square keys. */
class CzLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CzLookAndFeel();

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isHighlighted, bool isDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isHighlighted, bool isDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

/** Slider look for the parameter strips: each strip paints its own bar, value
    fill and printed text, so the slider itself paints nothing and only turns
    the mouse drag into a value. */
class CzStripLookAndFeel : public CzLookAndFeel
{
public:
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float,
                           float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        juce::ignoreUnused (0);   // intentionally invisible
    }
};

/** Helper for the printed-label font. */
inline juce::Font printedFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

} // namespace cz101
