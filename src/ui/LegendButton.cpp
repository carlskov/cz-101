#include "LegendButton.h"

#include "LookAndFeel.h"
#include "PresetManager.h"

namespace cz101
{
namespace
{
juce::String getBankName (const juce::String& bank)
{
    return bank.isNotEmpty() ? bank : juce::String ("UNGROUPED");
}

juce::String getProgramDescription (const ProgramInfo& program)
{
    return program.description;
}
}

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
ProgramSelector::ProgramSelector (PresetManager& manager,
                                  std::function<int()> getIndex,
                                  std::function<void (int)> setIndex)
    : presetManager (manager),
      getIndexFn (std::move (getIndex)),
      setIndexFn (std::move (setIndex))
{
    presetMenu.setTextWhenNothingSelected ("SELECT PRESET");
    presetMenu.setJustificationType (juce::Justification::centredLeft);
    presetMenu.setTooltip ("Click to choose an HW or user preset");
    presetMenu.setColour (juce::ComboBox::backgroundColourId, colours::lcd);
    presetMenu.setColour (juce::ComboBox::textColourId, colours::lcdText);
    presetMenu.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    presetMenu.setColour (juce::ComboBox::arrowColourId, colours::lcdTrace);
    addAndMakeVisible (presetMenu);

    prev.setTooltip ("Previous program");
    next.setTooltip ("Next program");
    addAndMakeVisible (prev);
    addAndMakeVisible (next);

    presetMenu.onChange = [this]
    {
        const int count = presetManager.getProgramCount();
        const int index = presetMenu.getSelectedId() - 1;

        if (index >= 0 && index < count
            && (index != getIndexFn() || ! presetManager.hasValidSelection()))
        {
            setIndexFn (index);
            refresh();
        }
    };

    prev.onClick = [this]
    {
        const int count = presetManager.getProgramCount();
        if (count == 0)
            return;

        const int current = presetManager.hasValidSelection() ? getIndexFn() : 0;
        setIndexFn ((current - 1 + count) % count);
        refresh();
    };

    next.onClick = [this]
    {
        const int count = presetManager.getProgramCount();
        if (count == 0)
            return;

        const int current = presetManager.hasValidSelection() ? getIndexFn() : -1;
        setIndexFn ((current + 1) % count);
        refresh();
    };

    rebuild();
}

void ProgramSelector::rebuild()
{
    rebuildMenu();
    refresh();
}

void ProgramSelector::rebuildMenu()
{
    presetMenu.clear (juce::dontSendNotification);

    const int count = presetManager.getProgramCount();
    juce::StringArray banks;

    for (int i = 0; i < count; ++i)
    {
        const auto bank = getBankName (presetManager.getProgramInfo (i).bank);
        if (! banks.contains (bank))
            banks.add (bank);
    }

    for (int bankIndex = 0; bankIndex < banks.size(); ++bankIndex)
    {
        if (bankIndex > 0)
            presetMenu.addSeparator();

        presetMenu.addSectionHeading (banks[bankIndex].toUpperCase());

        for (int i = 0; i < count; ++i)
        {
            const auto program = presetManager.getProgramInfo (i);
            if (getBankName (program.bank) != banks[bankIndex])
                continue;

            const auto number = juce::String (i + 1).paddedLeft ('0', 2);
            presetMenu.addItem (number + "  " + program.name.toUpperCase(), i + 1);
        }
    }
}

void ProgramSelector::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // LCD window behind the dropdown and the patch-description readout.
    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto content = getLocalBounds().reduced (32, 2);
    content.removeFromTop (20);             // the dropdown occupies the top row
    const int count = presetManager.getProgramCount();

    if (count == 0)
        return;

    if (! presetManager.hasValidSelection())
    {
        g.setFont (printedFont (8.5f, true));
        g.setColour (colours::lcdText);
        g.drawText ("UNMATCHED LIVE STATE", content.removeFromTop (10),
                    juce::Justification::centredLeft, false);
        g.setFont (printedFont (8.5f, false));
        g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
        g.drawText ("Select a preset or save as new", content,
                    juce::Justification::centredLeft, false);
        return;
    }

    const int index = juce::jlimit (0, count - 1, getIndexFn());
    const auto program = presetManager.getProgramInfo (index);

    auto bankAndTags = getBankName (program.bank);
    if (program.tags.size() > 0)
        bankAndTags += "  [" + program.tags.joinIntoString ("/") + "]";

    g.setFont (printedFont (8.5f, true));
    g.setColour (colours::lcdText);
    g.drawText (bankAndTags.toUpperCase(), content.removeFromTop (10),
                juce::Justification::centredLeft, false);

    g.setFont (printedFont (8.5f, false));
    g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
    g.drawText (getProgramDescription (program)
                    + "   " + juce::String (index + 1) + "/" + juce::String (count),
                content, juce::Justification::centredLeft, false);
}

void ProgramSelector::resized()
{
    auto area = getLocalBounds().reduced (2);
    prev.setBounds (area.removeFromLeft (28).withSizeKeepingCentre (28, 32));
    next.setBounds (area.removeFromRight (28).withSizeKeepingCentre (28, 32));
    presetMenu.setBounds (area.removeFromTop (20).reduced (2, 0));
}

void ProgramSelector::refresh()
{
    if (! presetManager.hasValidSelection())
    {
        if (presetMenu.getSelectedId() != 0)
            presetMenu.setSelectedId (0, juce::dontSendNotification);
        repaint();
        return;
    }

    const int count = presetManager.getProgramCount();

    if (count > 0)
    {
        const int index = juce::jlimit (0, count - 1, getIndexFn());

        if (presetMenu.getSelectedId() != index + 1)
            presetMenu.setSelectedId (index + 1, juce::dontSendNotification);
    }

    repaint();
}

} // namespace cz101
