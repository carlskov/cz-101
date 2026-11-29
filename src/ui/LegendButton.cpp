#include "LegendButton.h"

#include "LookAndFeel.h"
#include "PresetManager.h"

namespace cz101
{
LegendButton::LegendButton (const juce::String& text, bool framedButton)
    : juce::Button (text), framed (framedButton)
{
    setTooltip (text);
}

void LegendButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    if (framed)
    {
        g.setColour (isDown ? colours::accent
                            : colours::buttonFace.brighter (isHighlighted ? 0.15f : 0.0f));
        g.fillRoundedRectangle (bounds, 2.5f);
        g.setColour (colours::panelDark);
        g.drawRoundedRectangle (bounds, 2.5f, 1.0f);
    }
    else if (isHighlighted || isDown)
    {
        g.setColour (colours::accent.withAlpha (isDown ? 0.5f : 0.25f));
        g.fillRoundedRectangle (bounds, 2.5f);
    }

    g.setColour (isDown ? juce::Colour::fromRGB (255, 255, 255) : colours::printing);
    g.setFont (printedFont (framed ? juce::jmin (12.0f, bounds.getHeight() * 0.5f) : 14.0f, true));
    g.drawText (getButtonText(), bounds, juce::Justification::centred, false);
}

//==============================================================================
ProgramSelector::ProgramSelector (std::function<int()> getIndex, std::function<void (int)> setIndex)
    : getIndexFn (std::move (getIndex)), setIndexFn (std::move (setIndex))
{
    prev.setTooltip ("Previous program");
    next.setTooltip ("Next program");
    addAndMakeVisible (prev);
    addAndMakeVisible (next);

    prev.onClick = [this]
    {
        const int count = (int) PresetManager::factoryPrograms().size();
        const int current = getIndexFn();
        setIndexFn ((current - 1 + count) % count);
        refresh();
    };

    next.onClick = [this]
    {
        const int count = (int) PresetManager::factoryPrograms().size();
        const int current = getIndexFn();
        setIndexFn ((current + 1) % count);
        refresh();
    };
}

void ProgramSelector::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // LCD window with the program number and name.
    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto content = getLocalBounds().reduced (34, 2);
    const auto& programs = PresetManager::factoryPrograms();

    if (programs.empty())
        return;

    const int index = juce::jlimit (0, (int) programs.size() - 1, getIndexFn());
    const auto& program = programs[(size_t) index];

    g.setColour (colours::lcdText);
    g.setFont (printedFont (13.0f, true));
    g.drawText (juce::String (index + 1).paddedLeft ('0', 2) + "  "
                    + juce::String (program.name).toUpperCase(),
                content.removeFromTop (18), juce::Justification::centredLeft, false);

    g.setFont (printedFont (10.0f, false));
    g.setColour (colours::lcdText.withMultipliedAlpha (0.7f));
    g.drawText (juce::String (program.category) + "   "
                    + PresetManager::describePatch (program.patch)
                    + "   " + juce::String (index + 1) + "/" + juce::String (programs.size()),
                content, juce::Justification::centredLeft, false);
}

void ProgramSelector::resized()
{
    auto area = getLocalBounds().reduced (2);
    prev.setBounds (area.removeFromLeft (28));
    next.setBounds (area.removeFromRight (28));
}

void ProgramSelector::refresh()
{
    repaint();
}

} // namespace cz101
