#include "LookAndFeel.h"

namespace cz101
{
CzLookAndFeel::CzLookAndFeel()
{
    setColour (juce::Label::textColourId, colours::printing);
    setColour (juce::TextButton::buttonColourId, colours::buttonFace);
    setColour (juce::TextButton::textColourOffId, colours::printing);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, colours::panelDark);
    setColour (juce::ComboBox::textColourId, colours::printing);
    setColour (juce::ComboBox::outlineColourId, colours::accentDim);
    setColour (juce::ComboBox::arrowColourId, colours::accent);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::printing);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Slider::thumbColourId, colours::accent);
    setColour (juce::Slider::trackColourId, colours::accent);
    setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour::fromRGB (228, 228, 230));
    setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour::fromRGB (22, 22, 24));
    setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, colours::panelDark);
    setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colours::accent.withAlpha (0.25f));
    setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colours::accent.withAlpha (0.7f));
    setColour (juce::MidiKeyboardComponent::textLabelColourId, colours::panelDark);
}

juce::Font CzLookAndFeel::getLabelFont (juce::Label& label)
{
    return printedFont (juce::jmin (15.0f, (float) label.getHeight() * 0.72f), label.getFont().isBold());
}

juce::Font CzLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return printedFont (juce::jmin (13.0f, (float) buttonHeight * 0.48f), true);
}

juce::Font CzLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return printedFont (juce::jmin (14.0f, (float) box.getHeight() * 0.6f));
}

juce::Font CzLookAndFeel::getPopupMenuFont()
{
    return printedFont (14.0f);
}

void CzLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                          const juce::Colour& backgroundColour,
                                          bool isHighlighted, bool isDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);

    // CZ-101 style: blue buttons. Active/toggled = bright blue, idle = darker blue.
    juce::Colour base;
    if (button.getToggleState())
        base = colours::accent.brighter (0.15f);       // active: bright blue
    else if (isDown)
        base = backgroundColour.darker (0.2f);          // pressed: darker
    else if (isHighlighted)
        base = backgroundColour.brighter (0.12f);       // hover: slightly brighter
    else
        base = backgroundColour;                         // idle: standard blue

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // A thin top highlight, like a moulded plastic key.
    g.setColour (juce::Colour (0xffu, 0xffu, 0xffu).withAlpha (isDown ? 0.05f : 0.15f));
    g.drawLine (bounds.getX() + 2.0f, bounds.getY() + 1.5f, bounds.getRight() - 2.0f, bounds.getY() + 1.5f, 1.0f);
}

void CzLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                      bool isHighlighted, bool isDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);

    // Blue button: bright blue when active, standard blue when idle
    const auto face = button.getToggleState()
                        ? colours::accent.brighter (0.15f)
                        : colours::buttonFace.brighter (isHighlighted && ! isDown ? 0.12f : 0.0f);

    g.setColour (face);
    g.fillRoundedRectangle (bounds, 2.5f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds, 2.5f, 1.0f);

    // White text on blue buttons (like the CZ-101)
    g.setColour (juce::Colour (0xfff4f4f4));
    g.setFont (printedFont (juce::jmin (12.0f, bounds.getHeight() * 0.55f), true));
    g.drawText (button.getButtonText(), bounds, juce::Justification::centred, false);
}

void CzLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                  int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox& box)
{
    const juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds.reduced (0.5f), 3.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    juce::Path arrow;
    const auto cx = (float) buttonX + (float) buttonW * 0.5f;
    const auto cy = (float) buttonY + (float) buttonH * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (isButtonDown ? 0.6f : 1.0f));
    g.fillPath (arrow);
}

void CzLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                      float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                      juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path background;
    background.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (colours::panelDark);
    g.strokePath (background, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle, true);
    g.setColour (slider.findColour (juce::Slider::trackColourId));
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.2f, -radius + 2.0f, 2.4f, radius * 0.55f, 1.0f);
    g.setColour (colours::printing);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

} // namespace cz101
