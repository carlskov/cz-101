#include "PresetManager.h"

#include "Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace cz101
{
namespace
{
Patch makePatch (int wave1, int wave2,
                 int dcaA, int dcaD, int dcaS, int dcaR,
                 int dcwVal, int dcwA, int dcwD, int dcwS, int dcwR,
                 bool resonance = false, int mod = 0, int noise = 0,
                 int vib = 0, int vibDelay = 30, int detune = 50)
{
    Patch p;
    p.line1 = { wave1, 99, 0 };
    p.line2 = { wave2, 99, 0 };
    p.resonance = resonance;
    p.dcaAttack = dcaA;  p.dcaDecay = dcaD;  p.dcaSustain = dcaS;  p.dcaRelease = dcaR;
    p.dcwValue = dcwVal; p.dcwAttack = dcwA; p.dcwDecay = dcwD;    p.dcwSustain = dcwS; p.dcwRelease = dcwR;
    p.modLevel = mod;
    p.noiseLevel = noise;
    p.vibrato = vib;
    p.vibratoDelay = vibDelay;
    p.detune = detune;
    return p;
}

std::vector<FactoryProgram> buildPrograms()
{
    using W = int;   // 0 saw, 1 square, 2 pulse
    std::vector<FactoryProgram> list;

    // ---- Brass ---------------------------------------------------------
    list.push_back ({ "Brass 1", "BRASS", makePatch (W (0), 1, 8, 40, 70, 35, 99, 5, 45, 55, 40) });
    list.push_back ({ "Big Brass", "BRASS", []
    {
        auto p = makePatch (W (0), 1, 12, 50, 75, 45, 99, 8, 55, 60, 45);
        p.dcwEnd = 25; p.dcwKeyFollow = -1; p.vibrato = 18; p.vibratoDelay = 60;
        return p;
    }() });
    list.push_back ({ "Pulse Brass", "BRASS", makePatch (W (2), 1, 6, 35, 60, 30, 99, 0, 40, 40, 35) });

    // ---- String / pad ---------------------------------------------------
    list.push_back ({ "Strings", "STRING",
        [] { auto p = makePatch (W (0), 1, 55, 70, 85, 60, 60, 30, 50, 40, 55);
             p.vibrato = 25; p.vibratoDelay = 40; p.detune = 56; return p; }() });
    list.push_back ({ "Warm Pad", "STRING",
        [] { auto p = makePatch (W (0), 1, 70, 80, 90, 70, 45, 40, 60, 30, 65, false, 0, 0, 10, 50, 62);
             p.dcwEnd = 35; return p; }() });
    list.push_back ({ "Reso Strings", "STRING",
        [] { auto p = makePatch (W (0), 0, 50, 70, 80, 60, 70, 25, 50, 45, 55, true);
             p.vibrato = 15; return p; }() });

    // ---- Bass -----------------------------------------------------------
    list.push_back ({ "Reso Bass", "BASS", makePatch (W (0), 0, 0, 30, 45, 15, 99, 0, 25, 15, 12, true) });
    list.push_back ({ "Saw Bass", "BASS",
        [] { auto p = makePatch (W (0), 0, 0, 35, 55, 18, 99, 0, 30, 20, 15);
             p.dcwKeyFollow = 2; return p; }() });
    list.push_back ({ "Pulse Bass", "BASS", makePatch (W (2), 1, 0, 28, 40, 12, 99, 0, 20, 10, 10) });

    // ---- Keys -----------------------------------------------------------
    list.push_back ({ "Electric Piano", "KEYS",
        [] { auto p = makePatch (W (0), 1, 0, 45, 12, 35, 80, 0, 45, 0, 30);
             p.dcaVelocity = 3; p.dcaKeyFollow = -1; return p; }() });
    list.push_back ({ "Clav", "KEYS", makePatch (W (0), 1, 0, 25, 0, 12, 99, 0, 40, 0, 10) });
    list.push_back ({ "Bell Keys", "KEYS",
        [] { auto p = makePatch (W (0), 1, 0, 60, 0, 40, 99, 0, 70, 0, 40);
             p.modLevel = 35; p.detune = 0; return p; }() });

    // ---- Leads ----------------------------------------------------------
    list.push_back ({ "Saw Lead", "LEAD",
        [] { auto p = makePatch (W (0), 1, 3, 40, 80, 25, 99, 0, 30, 70, 30);
             p.vibrato = 40; p.vibratoDelay = 25; return p; }() });
    list.push_back ({ "Reso Lead", "LEAD", makePatch (W (0), 0, 0, 40, 70, 20, 99, 0, 35, 40, 25, true) });
    list.push_back ({ "Whistle", "LEAD",
        [] { auto p = makePatch (W (0), 1, 10, 40, 85, 25, 55, 20, 40, 50, 30);
             p.vibrato = 30; p.vibratoDelay = 45; return p; }() });

    // ---- Pads / movement -----------------------------------------------
    list.push_back ({ "Sweep Pad", "PAD",
        [] { auto p = makePatch (W (0), 1, 40, 70, 85, 60, 20, 60, 80, 70, 65);
             p.dcwEnd = 90; p.detune = 60; return p; }() });

    // ---- Effects --------------------------------------------------------
    list.push_back ({ "Alarm", "FX",
        [] { auto p = makePatch (W (0), 1, 0, 20, 90, 10, 99, 0, 15, 70, 5);
             p.modLevel = 60; p.pitchEnv = 25; p.pitchEnvDir = 1; return p; }() });
    list.push_back ({ "Wind", "FX",
        [] { auto p = makePatch (W (0), 1, 60, 70, 90, 60, 40, 50, 60, 40, 70, false, 0, 70);
             p.noiseLevel = 70; return p; }() });
    list.push_back ({ "Ring Mod", "FX",
        [] { auto p = makePatch (W (2), 1, 0, 40, 80, 25, 99, 0, 35, 50, 30);
             p.modLevel = 99; p.detune = 20; return p; }() });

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
    static const char* line1Names[] = { "SAW", "SQR", "PUL" };
    static const char* line2Names[] = { "SAW", "SQR" };

    const auto l1 = juce::jlimit (0, 2, p.line1.wave);
    const auto l2 = juce::jlimit (0, 1, p.line2.wave);

    juce::String text (line1Names[l1]);

    if (p.resonance)
        text += "-RES";

    text += "-" + juce::String (line2Names[l2]);
    return text;
}

} // namespace cz101
