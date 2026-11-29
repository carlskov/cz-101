#pragma once

#include "dsp/Patch.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace cz101
{
/** A factory program: a CZ-101 style patch with a name and category. */
struct FactoryProgram
{
    const char* name;
    const char* category;
    Patch patch;
};

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static const std::vector<FactoryProgram>& factoryPrograms();
    static juce::StringArray getProgramNames();

    int getCurrentIndex() const noexcept { return currentIndex; }

    void loadProgram (int index);
    void selectNext (int delta);

    static Patch getPatch (int index);

    /** Compact waveform description, e.g. "SAW-RES-SQR". */
    static juce::String describePatch (const Patch& patch);

private:
    juce::AudioProcessorValueTreeState& apvts;
    int currentIndex = 0;
};

} // namespace cz101
