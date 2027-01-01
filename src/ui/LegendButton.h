#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

namespace cz101
{
class PresetManager;

/** A flat printed key, like the legends on the CZ-101 panel. */
class LegendButton : public juce::Button
{
public:
    explicit LegendButton (const juce::String& text, bool framed = true);
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

private:
    bool framed;
};

/** Program selector: a clickable list of HW and user programs, the current
    program's LCD readout and two keys to step through the programs. */
class ProgramSelector : public juce::Component
{
public:
    ProgramSelector (PresetManager& manager,
                     std::function<int()> getIndex,
                     std::function<void (int)> setIndex);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    /** Rebuilds the menu after the user preset library changes. */
    void rebuild();

private:
    void rebuildMenu();

    PresetManager& presetManager;
    std::function<int()> getIndexFn;
    std::function<void (int)> setIndexFn;
    juce::ComboBox presetMenu;
    LegendButton prev { "<" };
    LegendButton next { ">" };
};

} // namespace cz101
