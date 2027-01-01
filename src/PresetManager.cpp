#include "PresetManager.h"

#include "Parameters.h"
#include "SysexParser.h"
#include "FactorySysexData.h"

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>
#include <utility>

namespace cz101
{
namespace
{
constexpr const char* userPresetRootTag = "CZ101Preset";
constexpr const char* userPresetExtension = ".cz101preset";
constexpr const char* currentPresetNameProperty = "currentPresetName";
constexpr const char* currentPresetBankProperty = "currentPresetBank";

juce::StringArray parseTags (juce::String text)
{
    text = text.replace (";", ",");
    juce::StringArray result;

    for (const auto& token : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto tag = token.trim();
        if (tag.isNotEmpty() && ! result.contains (tag))
            result.add (tag);
    }

    return result;
}

juce::String makePresetFileName (const juce::String& name, const juce::String& bank)
{
    auto base = juce::File::createLegalFileName ((bank + " - " + name).trim()).trim();
    if (base.isEmpty() || base == "." || base == "..")
        base = "preset";

    return base.substring (0, 120) + userPresetExtension;
}

bool isHWIdentity (const juce::String& name, const juce::String& bank)
{
    for (const auto& program : PresetManager::factoryPrograms())
        if (name == juce::String (program.name) && bank == juce::String (program.bank))
            return true;

    return false;
}

std::optional<UserPreset> readUserPreset (const juce::File& file,
                                          const juce::Identifier& stateType)
{
    const auto xml = juce::XmlDocument::parse (file.loadFileAsString());
    if (xml == nullptr || ! xml->hasTagName (userPresetRootTag)
        || xml->getIntAttribute ("version", 0) != 1)
        return std::nullopt;

    const auto name = xml->getStringAttribute ("name").trim();
    const auto bank = xml->getStringAttribute ("bank").trim();
    if (name.isEmpty() || bank.isEmpty() || isHWIdentity (name, bank))
        return std::nullopt;

    const auto stateTag = stateType.toString();
    const auto* stateXml = xml->getChildByName (stateTag);
    if (stateXml == nullptr)
        return std::nullopt;

    auto state = juce::ValueTree::fromXml (*stateXml);
    if (! state.isValid() || state.getType() != stateType)
        return std::nullopt;

    state.removeProperty ("isLoadingPreset", nullptr);
    state.removeProperty (currentPresetNameProperty, nullptr);
    state.removeProperty (currentPresetBankProperty, nullptr);

    UserPreset preset;
    preset.name = name;
    preset.bank = bank;
    preset.tags = parseTags (xml->getStringAttribute ("tags"));
    preset.description = xml->getStringAttribute ("description", "USER PRESET");
    preset.state = std::move (state);
    preset.file = file;
    return preset;
}

/** Load the 16 real CZ-101 factory presets from embedded sysex data. */
void addFactorySysexPresets (std::vector<FactoryProgram>& list)
{
    for (int i = 0; i < numFactorySysexPresets; ++i)
    {
        const auto& preset = factorySysexPresets[i];
        Patch patch;

        if (SysexParser::parseToPatch (preset.data, FactorySysexPreset::size, patch))
        {
            list.push_back ({ preset.name, "HW Factory", { "HW", "ROM", "Factory" }, patch });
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

juce::StringArray PresetManager::parseTagsText (const juce::String& text)
{
    return parseTags (text);
}

juce::File PresetManager::defaultUserPresetDirectory()
{
    const auto overrideDirectory = juce::SystemStats::getEnvironmentVariable ("CZ101_PRESET_DIR", "");
    if (overrideDirectory.isNotEmpty())
        return juce::File (overrideDirectory);

#if JUCE_MAC
    // JUCE's macOS userApplicationDataDirectory is ~/Library, so spell out
    // the Application Support location selected for the preset library.
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
        .getChildFile ("Library")
        .getChildFile ("Application Support")
        .getChildFile ("CZ101")
        .getChildFile ("Presets");
#else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("CZ101")
        .getChildFile ("Presets");
#endif
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state,
                              juce::File directory)
    : apvts (state),
      userPresetDirectory (directory.getFullPathName().isNotEmpty() ? directory : defaultUserPresetDirectory())
{
    reloadUserPresets();
}

int PresetManager::getProgramCount() const noexcept
{
    return (int) factoryPrograms().size() + (int) userPresets.size();
}

ProgramInfo PresetManager::getProgramInfo (int index) const
{
    ProgramInfo info;
    if (index < 0)
        return info;

    const int factoryCount = (int) factoryPrograms().size();
    if (index < factoryCount)
    {
        const auto& program = factoryPrograms()[(size_t) index];
        info.name = program.name;
        info.bank = program.bank;
        info.tags = program.tags;
        info.description = describePatch (program.patch);
        info.readOnly = true;
        info.isHW = true;
        return info;
    }

    const int userIndex = index - factoryCount;
    if (userIndex >= (int) userPresets.size())
        return info;

    const auto& preset = userPresets[(size_t) userIndex];
    info.name = preset.name;
    info.bank = preset.bank;
    info.tags = preset.tags;
    info.description = preset.description.isNotEmpty() ? preset.description : juce::String ("USER PRESET");
    info.readOnly = false;
    info.isHW = false;
    return info;
}

juce::String PresetManager::getProgramName (int index) const
{
    const int count = getProgramCount();
    if (count == 0)
        return {};

    return getProgramInfo (juce::jlimit (0, count - 1, index)).name;
}

int PresetManager::findUserPreset (const juce::String& name, const juce::String& bank) const
{
    for (size_t i = 0; i < userPresets.size(); ++i)
        if (userPresets[i].name == name && userPresets[i].bank == bank)
            return (int) i;

    return -1;
}

int PresetManager::findProgram (const juce::String& name, const juce::String& bank) const
{
    const auto& factories = factoryPrograms();
    for (size_t i = 0; i < factories.size(); ++i)
        if (name == juce::String (factories[i].name) && bank == juce::String (factories[i].bank))
            return (int) i;

    const int userIndex = findUserPreset (name, bank);
    return userIndex < 0 ? -1 : (int) factories.size() + userIndex;
}

void PresetManager::storeCurrentProgramIdentity()
{
    // Keep an unresolved marker so a file that reappears can be matched on a
    // later reload. Never replace it with a positional fallback identity.
    if (! selectionValid)
        return;

    const auto info = getProgramInfo (currentIndex);
    if (info.name.isEmpty() || info.bank.isEmpty())
    {
        apvts.state.removeProperty (currentPresetNameProperty, nullptr);
        apvts.state.removeProperty (currentPresetBankProperty, nullptr);
        return;
    }

    apvts.state.setProperty (currentPresetNameProperty, info.name, nullptr);
    apvts.state.setProperty (currentPresetBankProperty, info.bank, nullptr);
}

void PresetManager::syncCurrentProgramFromState()
{
    const auto name = apvts.state.getProperty (currentPresetNameProperty, "").toString();
    const auto bank = apvts.state.getProperty (currentPresetBankProperty, "").toString();
    const int index = name.isEmpty() || bank.isEmpty() ? -1 : findProgram (name, bank);

    if (index >= 0)
    {
        currentIndex = index;
        selectionValid = true;
    }
    else
    {
        currentIndex = 0;
        selectionValid = false;
    }
}

void PresetManager::markSelectionUnmatched()
{
    currentIndex = 0;
    selectionValid = false;
    apvts.state.removeProperty (currentPresetNameProperty, nullptr);
    apvts.state.removeProperty (currentPresetBankProperty, nullptr);
}

void PresetManager::reloadUserPresets()
{
    const int oldIndex = currentIndex;
    const bool hadValidSelection = selectionValid && oldIndex >= 0 && oldIndex < getProgramCount();
    ProgramInfo oldInfo;
    if (hadValidSelection)
        oldInfo = getProgramInfo (oldIndex);

    userPresets.clear();

    if (userPresetDirectory.isDirectory())
    {
        juce::Array<juce::File> files;
        userPresetDirectory.findChildFiles (files, juce::File::findFiles, false,
                                            "*" + juce::String (userPresetExtension));
        files.sort();

        for (const auto& file : files)
        {
            auto preset = readUserPreset (file, apvts.state.getType());
            if (! preset || findUserPreset (preset->name, preset->bank) >= 0)
                continue;

            userPresets.push_back (std::move (*preset));
        }
    }

    // Prefer the previous valid identity. If selection was already unmatched,
    // the session marker may allow recovery when a file reappears.
    const auto name = hadValidSelection ? oldInfo.name
                                        : apvts.state.getProperty (currentPresetNameProperty, "").toString();
    const auto bank = hadValidSelection ? oldInfo.bank
                                        : apvts.state.getProperty (currentPresetBankProperty, "").toString();
    const int matchingIndex = name.isEmpty() || bank.isEmpty() ? -1 : findProgram (name, bank);

    if (matchingIndex >= 0)
    {
        currentIndex = matchingIndex;
        selectionValid = true;
    }
    else
    {
        // Never clamp into another user preset: the live sound may still be
        // the missing preset, and SAVE must not inherit a different identity.
        currentIndex = 0;
        selectionValid = false;
    }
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
    const int count = getProgramCount();
    if (count == 0)
    {
        currentIndex = 0;
        selectionValid = false;
        return;
    }

    const int newIndex = juce::jlimit (0, count - 1, index);
    const int factoryCount = (int) factoryPrograms().size();

    if (newIndex < factoryCount)
    {
        currentIndex = newIndex;
        selectionValid = true;
        Parameters::applyPatch (apvts, factoryPrograms()[(size_t) currentIndex].patch);
        storeCurrentProgramIdentity();
        return;
    }

    auto& preset = userPresets[(size_t) (newIndex - factoryCount)];
    if (! preset.state.isValid())
        return;

    // User files are written by this version, so they already have the
    // current state shape. ValueTree's copy constructor shares its underlying
    // object, so make a deep copy: the library entry must remain a file-backed
    // snapshot while the live APVTS state is edited. Keep the same listener
    // guard as session restore while replacing all parameters and env8 at once.
    auto newState = preset.state.createCopy();
    newState.setProperty ("isLoadingPreset", true, nullptr);
    apvts.replaceState (newState);
    apvts.state.removeProperty ("isLoadingPreset", nullptr);

    currentIndex = newIndex;
    selectionValid = true;
    preset.description = describePatch (Parameters::readPatch (apvts));
    storeCurrentProgramIdentity();
}

void PresetManager::selectNext (int delta)
{
    const int count = getProgramCount();

    if (count == 0)
        return;

    loadProgram ((currentIndex + delta + count) % count);
}

bool PresetManager::saveUserPreset (const juce::String& name, const juce::String& bank,
                                    const juce::StringArray& tags, juce::String& errorMessage)
{
    errorMessage.clear();
    const auto presetName = name.trim();
    auto presetBank = bank.trim();
    if (presetBank.isEmpty())
        presetBank = "User";

    if (presetName.isEmpty())
    {
        errorMessage = "Enter a preset name.";
        return false;
    }

    if (isHWIdentity (presetName, presetBank))
    {
        errorMessage = "HW presets are read-only. Choose a different name or bank.";
        return false;
    }

    const auto directoryResult = userPresetDirectory.createDirectory();
    if (! directoryResult.wasOk())
    {
        errorMessage = "Could not create the preset folder: " + directoryResult.getErrorMessage();
        return false;
    }

    // Pick up files added by another editor instance before deciding whether
    // this is an overwrite or a new identity.
    reloadUserPresets();
    const int existingUser = findUserPreset (presetName, presetBank);
    juce::File target;
    if (existingUser >= 0)
    {
        target = userPresets[(size_t) existingUser].file;
    }
    else
    {
        target = userPresetDirectory.getChildFile (makePresetFileName (presetName, presetBank));
        // Never replace an unrelated file merely because its sanitized name
        // collides with this preset's name.
        if (target.exists())
            target = target.getNonexistentSibling();
    }

    auto state = apvts.copyState();
    state.removeProperty ("isLoadingPreset", nullptr);
    state.removeProperty (currentPresetNameProperty, nullptr);
    state.removeProperty (currentPresetBankProperty, nullptr);
    const auto patch = Parameters::readPatch (apvts);

    const auto presetTags = parseTags (tags.joinIntoString (","));
    juce::XmlElement xml (userPresetRootTag);
    xml.setAttribute ("version", 1);
    xml.setAttribute ("name", presetName);
    xml.setAttribute ("bank", presetBank);
    xml.setAttribute ("tags", presetTags.joinIntoString (","));
    xml.setAttribute ("description", describePatch (patch));

    auto stateXml = state.createXml();
    if (stateXml == nullptr)
    {
        errorMessage = "Could not serialize the current preset state.";
        return false;
    }
    xml.addChildElement (stateXml.release());

    // JUCE writes a temporary file and moves it over the target, so a failed
    // write does not truncate an existing user preset.
    if (! target.replaceWithText (xml.toString(), false, false, "\n"))
    {
        errorMessage = "Could not write preset file: " + target.getFullPathName();
        return false;
    }

    reloadUserPresets();
    currentIndex = findProgram (presetName, presetBank);
    if (currentIndex < 0)
    {
        errorMessage = "The preset was written but could not be reloaded.";
        return false;
    }

    selectionValid = true;
    storeCurrentProgramIdentity();
    return true;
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
