#include "PresetManager.h"

#include "Parameters.h"
#include "SysexParser.h"
#include "FactorySysexData.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace cz101
{
namespace
{

/** Load the 16 real CZ-101 factory presets from embedded sysex data. */
void addFactorySysexPresets (std::vector<FactoryProgram>& list)
{
    for (int i = 0; i < numFactorySysexPresets; ++i)
    {
        const auto& preset = factorySysexPresets[i];
        Patch patch;

        if (SysexParser::parseToPatch (preset.data, FactorySysexPreset::size, patch))
        {
            list.push_back ({ preset.name, "HW FACTORY", patch });
        }
    }
}

std::vector<FactoryProgram> buildPrograms()
{
    std::vector<FactoryProgram> list;

    // The 16 real CZ-101 factory presets, parsed from the embedded ROM
    // sysex dump. No hand-made programs: every program is hardware data
    // (the previous 19 hand-made approximations were removed — they were
    // tuned for the old simplified engine and never validated).
    addFactorySysexPresets (list);

    return list;
}
} // namespace

const std::vector<FactoryProgram>& PresetManager::factoryPrograms()
{
    static const std::vector<FactoryProgram> programs = buildPrograms();
    return programs;
}

juce::StringArray PresetManager::getProgramNames()
{
    juce::StringArray names;

    for (const auto& p : factoryPrograms())
        names.add (p.name);

    return names;
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state)
    : apvts (state)
{
}

Patch PresetManager::getPatch (int index)
{
    const auto& programs = factoryPrograms();

    if (programs.empty())
        return {};

    return programs[(size_t) juce::jlimit (0, (int) programs.size() - 1, index)].patch;
}

void PresetManager::loadProgram (int index)
{
    const auto& programs = factoryPrograms();

    if (programs.empty())
        return;

    currentIndex = juce::jlimit (0, (int) programs.size() - 1, index);
    Parameters::applyPatch (apvts, programs[(size_t) currentIndex].patch);
}

void PresetManager::selectNext (int delta)
{
    const auto count = (int) factoryPrograms().size();

    if (count == 0)
        return;

    loadProgram ((currentIndex + delta + count) % count);
}

juce::String PresetManager::describePatch (const Patch& p)
{
    static const char* waveNames[] = { "SAW", "SQR", "PLS", "DBL", "S/P", "RES1", "RES2", "RES3" };

    const auto l1 = juce::jlimit (0, 7, p.line1.wave);
    const auto l2 = juce::jlimit (0, 7, p.line2.wave);

    juce::String text (waveNames[l1]);

    if (p.resonance)
        text += "-RES";

    text += "-" + juce::String (waveNames[l2]);

    if (p.useUpd933)
        text += " [uPD933]";

    return text;
}

} // namespace cz101
