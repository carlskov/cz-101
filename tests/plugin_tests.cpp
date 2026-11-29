#include "Test.h"

#include "Parameters.h"
#include "PluginProcessor.h"
#include "PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

namespace
{
using cz101::Patch;

juce::AudioProcessorValueTreeState& apvts (cz101::CZ101Processor& p) { return p.parameters(); }

bool patchesEqual (const Patch& a, const Patch& b)
{
    return a.line1.wave == b.line1.wave && a.line1.level == b.line1.level
        && a.line2.wave == b.line2.wave && a.line2.level == b.line2.level
        && a.resonance == b.resonance
        && a.dcaAttack == b.dcaAttack && a.dcaDecay == b.dcaDecay
        && a.dcaSustain == b.dcaSustain && a.dcaRelease == b.dcaRelease
        && a.dcwValue == b.dcwValue && a.dcwAttack == b.dcwAttack
        && a.dcwDecay == b.dcwDecay && a.dcwSustain == b.dcwSustain
        && a.dcwRelease == b.dcwRelease && a.dcwEnd == b.dcwEnd
        && a.vibrato == b.vibrato && a.vibratoDelay == b.vibratoDelay
        && a.vibratoWave == b.vibratoWave
        && a.pitchEnv == b.pitchEnv && a.pitchEnvDir == b.pitchEnvDir
        && a.modLevel == b.modLevel && a.noiseLevel == b.noiseLevel
        && a.detune == b.detune;
}

/** A patch with every value away from its default, for round-trip checks. */
Patch examplePatch()
{
    Patch p;
    p.line1 = { 2, 91, 0 };
    p.line2 = { 0, 34, 0 };
    p.resonance = true;
    p.dcaAttack = 12;  p.dcaDecay = 44;   p.dcaSustain = 71;  p.dcaRelease = 17;
    p.dcwValue = 66;   p.dcwAttack = 9;   p.dcwDecay = 51;    p.dcwSustain = 13;
    p.dcwRelease = 88; p.dcwKeyFollow = 3; p.dcwEnd = 41;
    p.vibrato = 23;    p.vibratoDelay = 61; p.vibratoWave = 1;
    p.pitchEnv = 44;   p.pitchEnvDir = 1;
    p.modLevel = 37;   p.noiseLevel = 12;  p.detune = 63;
    return p;
}

double rms (const float* data, int numSamples)
{
    double sum = 0.0;

    for (int i = 0; i < numSamples; ++i)
        sum += (double) data[i] * data[i];

    return std::sqrt (sum / (double) numSamples);
}
} // namespace

// ---- Parameter layout --------------------------------------------------------

TEST_CASE (parameter_layout_has_every_parameter_with_its_range)
{
    cz101::CZ101Processor proc;

    CHECK (proc.getParameters().size() == (size_t) cz101::pid::numParams);

    for (int id = 0; id < cz101::pid::numParams; ++id)
    {
        auto* param = apvts (proc).getParameter (cz101::Parameters::paramId (id));

        if (param == nullptr) { CHECK (param != nullptr); continue; }

        CHECK (param->getName (128) == cz101::Parameters::paramName (id));

        CHECK (param->convertTo0to1 ((float) cz101::Parameters::minValue (id)) == 0.0f);
        CHECK (param->convertTo0to1 ((float) cz101::Parameters::maxValue (id)) == 1.0f);
        CHECK_NEAR (param->getDefaultValue(),
                    param->convertTo0to1 ((float) cz101::Parameters::defaultValue (id)), 1.0e-6f);
    }
}

TEST_CASE (choice_parameters_expose_the_instrument_labels)
{
    cz101::CZ101Processor proc;
    auto& state = apvts (proc);

    const auto* line1 = dynamic_cast<const juce::AudioParameterChoice*> (
        state.getParameter (cz101::Parameters::paramId (cz101::pid::line1Wave)));
    CHECK (line1 != nullptr);

    if (line1 != nullptr)
    {
        CHECK (line1->choices.size() == 3);
        CHECK (line1->choices[0] == "SAW");
        CHECK (line1->choices[2] == "PUL");
    }

    CHECK (cz101::Parameters::valueText (cz101::pid::line2Wave, 0) == "SAW");
    CHECK (cz101::Parameters::valueText (cz101::pid::line2Wave, 1) == "SQR");
    CHECK (cz101::Parameters::valueText (cz101::pid::resonance, 1) == "ON");
    CHECK (cz101::Parameters::valueText (cz101::pid::vibratoWave, 0) == "TRI");
    CHECK (cz101::Parameters::valueText (cz101::pid::pitchEnvDir, 1) == "UP");
    CHECK (cz101::Parameters::valueText (cz101::pid::dcwKeyFollow, 2) == "+2");
    CHECK (cz101::Parameters::valueText (cz101::pid::dcwKeyFollow, -1) == "-1");
    CHECK (cz101::Parameters::valueText (cz101::pid::modLevel, 0) == "OFF");
}

// ---- Patch / program round-trips ---------------------------------------------

TEST_CASE (patch_survives_a_round_trip_through_the_state)
{
    cz101::CZ101Processor proc;
    const Patch patch = examplePatch();

    cz101::Parameters::applyPatch (apvts (proc), patch);

    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (proc)), patch));
}

TEST_CASE (every_factory_program_loads_what_it_advertises)
{
    cz101::CZ101Processor proc;
    const auto& programs = cz101::PresetManager::factoryPrograms();

    CHECK (programs.size() == 19);
    CHECK (proc.getNumPrograms() == (int) programs.size());

    for (size_t i = 0; i < programs.size(); ++i)
    {
        proc.setCurrentProgram ((int) i);

        CHECK (proc.getCurrentProgram() == (int) i);
        CHECK (proc.getProgramName ((int) i) == programs[i].name);
        CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (proc)), programs[i].patch));
        CHECK (cz101::PresetManager::describePatch (programs[i].patch).isNotEmpty());
    }

    // Out-of-range indexes clamp instead of exploding.
    proc.setCurrentProgram (9999);
    CHECK (proc.getCurrentProgram() == (int) programs.size() - 1);
    proc.setCurrentProgram (-7);
    CHECK (proc.getCurrentProgram() == 0);
}

TEST_CASE (state_save_and_restore_round_trips)
{
    cz101::CZ101Processor source;
    cz101::Parameters::applyPatch (apvts (source), examplePatch());

    juce::MemoryBlock block;
    source.getStateInformation (block);
    CHECK (block.getSize() > 0);

    cz101::CZ101Processor restored;
    restored.setStateInformation (block.getData(), (int) block.getSize());

    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (restored)), examplePatch()));
}

// ---- Audio + editor ----------------------------------------------------------

TEST_CASE (processor_is_silent_then_plays_then_survives_panic)
{
    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double idle = 0.0;

    for (int i = 0; i < 8; ++i)
    {
        buffer.clear();
        proc.processBlock (buffer, midi);
        idle += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (idle < 0.001);

    proc.keyboard().noteOn (1, 60, 0.9f);
    double sounding = 0.0;

    for (int i = 0; i < 60; ++i)
    {
        buffer.clear();
        proc.processBlock (buffer, midi);
        sounding += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (sounding > 0.05);

    proc.keyboard().allNotesOff (0);

    for (int i = 0; i < 10; ++i)
    {
        buffer.clear();
        proc.processBlock (buffer, midi);   // release tail: must not crash
    }
}

TEST_CASE (editor_survives_the_whole_size_range)
{
    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    CHECK (editor != nullptr);

    if (editor == nullptr)
        return;

    CHECK (editor->getWidth() == 1180);
    CHECK (editor->getHeight() == 720);

    // Each setSize runs the full layout; the extremes caught the last layout
    // bug, so exercise them.
    for (auto size : { juce::Point<int> (960, 600), juce::Point<int> (1700, 1000) })
    {
        editor->setSize (size.x, size.y);
        CHECK (editor->getWidth() == size.x);
        CHECK (editor->getHeight() == size.y);
    }
}
