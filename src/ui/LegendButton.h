#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

namespace cz101
{
/** A flat printed key, like the legends on the CZ-101 panel. */
class LegendButton : public juce::Button
{
public:
    explicit LegendButton (const juce::String& text, bool framed = true);
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

private:
    bool framed;
};

/** Program selector: the current program's name, the CZ program number and
    two keys to step through the programs. */
class ProgramSelector : public juce::Component
{
public:
    ProgramSelector (std::function<int()> getIndex, std::function<void (int)> setIndex);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    std::function<int()> getIndexFn;
    std::function<void (int)> setIndexFn;
    LegendButton prev { "<" };
    LegendButton next { ">" };
};

} // namespace cz101
