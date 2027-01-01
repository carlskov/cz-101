#pragma once

#include "dsp/Patch.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace cz101
{
/** A factory program with plugin-library organization metadata.
    Bank and tags are not part of the CZ-101 sysex patch format. */
struct FactoryProgram
{
    const char* name;
    const char* bank;
    juce::StringArray tags;
    Patch patch;
};

/** A user preset loaded from the per-user plugin data directory. */
struct UserPreset
{
    juce::String name;
    juce::String bank;
    juce::StringArray tags;
    juce::String description;
    juce::ValueTree state;
    juce::File file;
};

/** The common view used by the selector for factory and user programs. */
struct ProgramInfo
{
    juce::String name;
    juce::String bank;
    juce::StringArray tags;
    juce::String description;
    bool readOnly = true;
    bool isHW = true;
};

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state,
                            juce::File userPresetDirectory = {});

    static const std::vector<FactoryProgram>& factoryPrograms();
    static juce::StringArray getProgramNames();
    static juce::File defaultUserPresetDirectory();
    static juce::StringArray parseTagsText (const juce::String& text);

    int getCurrentIndex() const noexcept { return currentIndex; }
    bool hasValidSelection() const noexcept { return selectionValid; }
    int getProgramCount() const noexcept;
    int getUserPresetCount() const noexcept { return (int) userPresets.size(); }
    ProgramInfo getProgramInfo (int index) const;
    juce::String getProgramName (int index) const;
    const juce::File& getUserPresetDirectory() const noexcept { return userPresetDirectory; }

    void loadProgram (int index);
    void selectNext (int delta);
    void reloadUserPresets();
    void syncCurrentProgramFromState();
    /** Marks a patch replaced outside the manager (such as sysex import) as
        unmatched and clears its old identity so SAVE cannot inherit it. */
    void markSelectionUnmatched();

    /** Saves the complete current APVTS state as a user preset.
        Name + bank is the identity. Exact user matches are replaced;
        HW name/bank matches are rejected. */
    bool saveUserPreset (const juce::String& name, const juce::String& bank,
                         const juce::StringArray& tags, juce::String& errorMessage);

    /** Factory-only compatibility helper; user presets are loaded through
        loadProgram() because their authoritative data is the saved state tree. */
    static Patch getPatch (int index);

    /** Compact waveform description, e.g. "SAW-RES-SQR". */
    static juce::String describePatch (const Patch& patch);

private:
    int findUserPreset (const juce::String& name, const juce::String& bank) const;
    int findProgram (const juce::String& name, const juce::String& bank) const;
    void storeCurrentProgramIdentity();

    juce::AudioProcessorValueTreeState& apvts;
    juce::File userPresetDirectory;
    std::vector<UserPreset> userPresets;
    int currentIndex = 0;
    bool selectionValid = false;
};

} // namespace cz101
