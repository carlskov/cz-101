#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace cz101
{
/** CZ-101 palette: charcoal body, Casio blue buttons, green LCD, white printing.

    Dark grey body, blue function buttons and spot colors, bright yellow-green
    LCD lettering, green traces, and white legends. Data sliders/value bars use blue.
*/
namespace colours
{
    inline const juce::Colour body      { 0xff1e1e20 };  // near-black charcoal body
    inline const juce::Colour panel     { 0xff2e2e32 };  // dark grey faceplate
    inline const juce::Colour panelDark { 0xff1a1a1c };  // deep shadow / borders
    inline const juce::Colour printing  { 0xffe8e8e8 };  // cool white legends
    inline const juce::Colour accent    { 0xff2468a8 };  // Casio blue spot color
    inline const juce::Colour accentDim { 0xff173b63 };  // dark blue (shadows/outlines)
    inline const juce::Colour lcd       { 0xff0e1a10 };  // LCD off: dark green-grey
    inline const juce::Colour lcdText   { 0xffc0f760 };  // bright Casio yellow-green lettering
    inline const juce::Colour lcdTrace  { 0xff70d890 };  // original green for traces/fills
    inline constexpr float lcdSecondaryInkAlpha = 0.95f;
    inline constexpr float lcdSmallInkAlpha = 0.90f;
    inline const juce::Colour buttonFace{ 0xff1f4e79 };  // blue function buttons
    inline const juce::Colour buttonDark{ 0xff2a2a2e };  // dark grey keys (numeric, transport)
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
