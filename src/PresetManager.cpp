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

Patch makePatch (int wave1, int wave2,
                 int dcaA, int dcaD, int dcaS, int dcaR,
                 int dcwVal, int dcwA, int dcwD, int dcwS, int dcwR,
                 bool resonance = false, int mod = 0, int noise = 0,
                 int vib = 0, int vibDelay = 30, int detune = 50)
{
    Patch p;
    p.line1 = { wave1, 0, 0 };
    p.line2 = { wave2, 0, 0 };
    p.resonance = resonance;
    p.dcaAttack = dcaA;  p.dcaDecay = dcaD;  p.dcaSustain = dcaS;  p.dcaRelease = dcaR;
    p.dcwValue = dcwVal; p.dcwAttack = dcwA; p.dcwDecay = dcwD;    p.dcwSustain = dcwS; p.dcwRelease = dcwR;
    p.modLevel = mod;
    p.noiseLevel = noise;
    p.vibrato = vib;
    p.vibratoDelay = vibDelay;
    // Legacy knob scale -> semitones, snapped to the hardware fine grid
    // (k/64 semitones; the serialized values 16/32/48 are not representable).
    const double fineSemis = (detune - 50) / 50.0;
    int serialised = (int) std::lround (std::abs (fineSemis) * 64.0);
    if (serialised == 16) serialised = 15;
    else if (serialised == 32) serialised = 31;
    else if (serialised == 48) serialised = 47;
    serialised = std::min (serialised, 63);
    p.detuneFineSemis = (float) (fineSemis < 0.0 ? -serialised / 64.0 : serialised / 64.0);
    return p;
}

std::vector<FactoryProgram> buildPrograms()
{
    using W = int;   // 0 saw, 1 square, 2 pulse
    std::vector<FactoryProgram> list;

    // ---- Real CZ-101 factory presets (from sysex data) -------------------
    addFactorySysexPresets (list);

    // ---- Brass ---------------------------------------------------------
    list.push_back ({ "Brass 1", "BRASS", makePatch (W (0), 1, 91, 59, 70, 64, 99, 94, 54, 55, 59) });
    list.push_back ({ "Big Brass", "BRASS", []
    {
        auto p = makePatch (W (0), 1, 87, 49, 75, 54, 99, 91, 44, 60, 54);
        p.dcwEnd = 25; p.dcwKeyFollow = 3; p.vibrato = 18; p.vibratoRate = 18; p.vibratoDelay = 60;
        return p;
    }() });
    list.push_back ({ "Pulse Brass", "BRASS", makePatch (W (2), 1, 93, 64, 60, 69, 99, 99, 59, 40, 64) });

    // ---- String / pad ---------------------------------------------------
    list.push_back ({ "Strings", "STRING",
        [] { auto p = makePatch (W (0), 1, 44, 29, 85, 39, 60, 69, 50, 40, 55);
             p.vibrato = 25; p.vibratoRate = 25; p.vibratoDelay = 40; p.detuneFineSemis = 0.125f; return p; }() });
    list.push_back ({ "Warm Pad", "STRING",
        [] { auto p = makePatch (W (0), 1, 29, 19, 90, 29, 45, 54, 60, 30, 65, false, 0, 0, 10, 50, 62);
             p.vibratoRate = 10; p.dcwEnd = 35; return p; }() });
    list.push_back ({ "Reso Strings", "STRING",
        [] { auto p = makePatch (W (0), 0, 49, 29, 80, 39, 70, 74, 50, 45, 55, true);
             p.vibrato = 15; p.vibratoRate = 15; return p; }() });

    // ---- Bass -----------------------------------------------------------
    list.push_back ({ "Reso Bass", "BASS", makePatch (W (0), 0, 99, 69, 45, 84, 99, 99, 74, 15, 87, true) });
    list.push_back ({ "Saw Bass", "BASS",
        [] { auto p = makePatch (W (0), 0, 99, 64, 55, 81, 99, 99, 69, 20, 84);
             p.dcwKeyFollow = 6; return p; }() });
    list.push_back ({ "Pulse Bass", "BASS", makePatch (W (2), 1, 99, 71, 40, 87, 99, 99, 79, 10, 89) });

    // ---- Keys -----------------------------------------------------------
    list.push_back ({ "Electric Piano", "KEYS",
        [] { auto p = makePatch (W (0), 1, 99, 54, 12, 64, 80, 99, 54, 0, 69);
             p.dcaVelocity = 3; p.dcaKeyFollow = 3; return p; }() });
    list.push_back ({ "Clav", "KEYS", makePatch (W (0), 1, 99, 74, 0, 87, 99, 99, 59, 0, 89) });
    list.push_back ({ "Bell Keys", "KEYS",
        [] { auto p = makePatch (W (0), 1, 99, 39, 0, 59, 99, 99, 29, 0, 59);
             p.modLevel = 35; p.detuneCoarse = -1; return p; }() });

    // ---- Leads ----------------------------------------------------------
    list.push_back ({ "Saw Lead", "LEAD",
        [] { auto p = makePatch (W (0), 1, 96, 59, 80, 74, 99, 99, 69, 70, 69);
             p.vibrato = 40; p.vibratoRate = 40; p.vibratoDelay = 25; return p; }() });
    list.push_back ({ "Reso Lead", "LEAD", makePatch (W (0), 0, 99, 59, 70, 79, 99, 99, 64, 40, 74, true) });
    list.push_back ({ "Whistle", "LEAD",
        [] { auto p = makePatch (W (0), 1, 89, 59, 85, 74, 55, 79, 59, 50, 69);
             p.vibrato = 30; p.vibratoRate = 30; p.vibratoDelay = 45; return p; }() });

    // ---- Pads / movement -----------------------------------------------
    list.push_back ({ "Sweep Pad", "PAD",
        [] { auto p = makePatch (W (0), 1, 59, 29, 85, 39, 20, 39, 19, 70, 34);
             p.dcwEnd = 90; p.detuneFineSemis = 0.203125f; return p; }() });

    // ---- Effects --------------------------------------------------------
    list.push_back ({ "Alarm", "FX",
        [] { auto p = makePatch (W (0), 1, 99, 79, 90, 89, 99, 99, 84, 70, 94);
             p.modLevel = 60; p.pitchEnv = 72; p.pitchEnvRate = 74; p.pitchEnvDir = 1; return p; }() });
    list.push_back ({ "Wind", "FX",
        [] { auto p = makePatch (W (0), 1, 39, 29, 90, 39, 40, 59, 49, 40, 59, false, 0, 70);
             p.noiseLevel = 70; return p; }() });
    list.push_back ({ "Ring Mod", "FX",
        [] { auto p = makePatch (W (2), 1, 99, 59, 80, 74, 99, 99, 64, 50, 69);
             p.modLevel = 99; p.detuneFineSemis = -0.59375f; return p; }() });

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
