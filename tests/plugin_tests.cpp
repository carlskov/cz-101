#include "Test.h"

#include "Parameters.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetManager.h"
#include "SysexParser.h"
#include "SysexWriter.h"
#include "FactorySysexData.h"
#include "dsp/EnvelopeGenerator8.h"
#include "dsp/Voice.h"
#include "ui/Controls.h"
#include "ui/Envelope8Editor.h"
#include "ui/Envelope8Renderer.h"
#include "ui/LegendButton.h"
#include "ui/WaveformDisplay.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

namespace
{
using cz101::Patch;

juce::AudioProcessorValueTreeState& apvts (cz101::CZ101Processor& p) { return p.parameters(); }

bool patchesEqual (const Patch& a, const Patch& b)
{
    const auto env8Equal = [] (const Patch::Envelope8Data& x, const Patch::Envelope8Data& y)
    {
        if (x.enabled != y.enabled || x.endStep != y.endStep || x.sustainStep != y.sustainStep)
            return false;
        for (int i = 0; i < 8; ++i)
            if (x.steps[i].rate != y.steps[i].rate || x.steps[i].level != y.steps[i].level)
                return false;
        return true;
    };

    return a.line1.wave == b.line1.wave
        && a.line1.wave2Present == b.line1.wave2Present
        && (! a.line1.wave2Present || a.line1.wave2 == b.line1.wave2)
        && a.line1.window == b.line1.window
        && a.line2.wave == b.line2.wave
        && a.line2.wave2Present == b.line2.wave2Present
        && (! a.line2.wave2Present || a.line2.wave2 == b.line2.wave2)
        && a.line2.window == b.line2.window
        && a.resonance == b.resonance
        && a.useUpd933 == b.useUpd933
        && a.dcaAttack == b.dcaAttack && a.dcaDecay == b.dcaDecay
        && a.dcaSustain == b.dcaSustain && a.dcaRelease == b.dcaRelease
        && a.dcaKeyFollow == b.dcaKeyFollow && a.dcaVelocity == b.dcaVelocity
        && a.dcwValue == b.dcwValue && a.dcwAttack == b.dcwAttack
        && a.dcwDecay == b.dcwDecay && a.dcwSustain == b.dcwSustain
        && a.dcwRelease == b.dcwRelease && a.dcwEnd == b.dcwEnd
        && a.dcwKeyFollow == b.dcwKeyFollow
        && a.vibrato == b.vibrato && a.vibratoRate == b.vibratoRate && a.vibratoDelay == b.vibratoDelay
        && a.vibratoWave == b.vibratoWave
        && a.pitchEnv == b.pitchEnv && a.pitchEnvDir == b.pitchEnvDir
        && a.pitchEnvRate == b.pitchEnvRate
        && a.modLevel == b.modLevel && a.noiseLevel == b.noiseLevel
        && a.detuneCoarse == b.detuneCoarse
        && a.detuneFineSemis == b.detuneFineSemis
        && a.octaveRange == b.octaveRange
        && a.lineSelect == b.lineSelect
        && a.use8StageEnvelopes == b.use8StageEnvelopes
        && env8Equal (a.dcaEnv8, b.dcaEnv8)
        && env8Equal (a.dcwEnv8, b.dcwEnv8)
        && env8Equal (a.dcoEnv8, b.dcoEnv8)
        && env8Equal (a.dcaEnv8Line2, b.dcaEnv8Line2)
        && env8Equal (a.dcwEnv8Line2, b.dcwEnv8Line2)
        && env8Equal (a.dcoEnv8Line2, b.dcoEnv8Line2);
}

/** A patch with every value away from its default, for round-trip checks. */
Patch examplePatch()
{
    Patch p;
    p.line1 = { 2, 0, 3 };
    p.line1.wave2 = 6;  p.line1.wave2Present = true;
    p.line2 = { 0, 0, 5 };
    p.line2.wave2 = 1;  p.line2.wave2Present = true;
    p.resonance = true;
    p.useUpd933 = true;
    p.dcaAttack = 12;  p.dcaDecay = 44;   p.dcaSustain = 71;  p.dcaRelease = 17;
    p.dcwValue = 66;   p.dcwAttack = 9;   p.dcwDecay = 51;    p.dcwSustain = 13;
    p.dcwRelease = 88; p.dcwKeyFollow = 3; p.dcwEnd = 41;
    p.vibrato = 23;    p.vibratoDelay = 61; p.vibratoWave = 1;
    p.pitchEnv = 44;   p.pitchEnvDir = 1;  p.pitchEnvRate = 33;
    p.modLevel = 37;   p.noiseLevel = 12;  p.detuneCoarse = -3; p.detuneFineSemis = -0.15625f;
    p.octaveRange = 1;  p.lineSelect = 2;

    // 8-stage envelope data
    p.use8StageEnvelopes = true;
    p.dcaEnv8.enabled = true;
    p.dcaEnv8.endStep = 5;
    p.dcaEnv8.sustainStep = 2;
    for (int i = 0; i < 8; ++i)
    {
        p.dcaEnv8.steps[i].rate  = 10 + i * 11;
        p.dcaEnv8.steps[i].level = 90 - i * 10;
    }
    p.dcwEnv8.enabled = true;
    p.dcwEnv8.endStep = 4;
    p.dcwEnv8.sustainStep = 1;
    for (int i = 0; i < 8; ++i)
    {
        p.dcwEnv8.steps[i].rate  = 80 - i * 9;
        p.dcwEnv8.steps[i].level = 20 + i * 8;
    }
    p.dcoEnv8.enabled = true;
    p.dcoEnv8.endStep = 3;
    p.dcoEnv8.sustainStep = -1;
    for (int i = 0; i < 8; ++i)
    {
        p.dcoEnv8.steps[i].rate  = 50 + i * 5;
        p.dcoEnv8.steps[i].level = 60 + i * 3;
    }

    // Line 2 8-stage envelope data (different from line 1)
    p.dcaEnv8Line2.enabled = true;
    p.dcaEnv8Line2.endStep = 6;
    p.dcaEnv8Line2.sustainStep = 3;
    for (int i = 0; i < 8; ++i)
    {
        p.dcaEnv8Line2.steps[i].rate  = 20 + i * 9;
        p.dcaEnv8Line2.steps[i].level = 80 - i * 8;
    }
    p.dcwEnv8Line2.enabled = true;
    p.dcwEnv8Line2.endStep = 5;
    p.dcwEnv8Line2.sustainStep = 2;
    for (int i = 0; i < 8; ++i)
    {
        p.dcwEnv8Line2.steps[i].rate  = 70 - i * 7;
        p.dcwEnv8Line2.steps[i].level = 30 + i * 9;
    }
    p.dcoEnv8Line2.enabled = true;
    p.dcoEnv8Line2.endStep = 2;
    p.dcoEnv8Line2.sustainStep = -1;
    for (int i = 0; i < 8; ++i)
    {
        p.dcoEnv8Line2.steps[i].rate  = 40 + i * 6;
        p.dcoEnv8Line2.steps[i].level = 55 + i * 4;
    }

    return p;
}

using Env8Generator = cz101::EnvelopeGenerator8;

Env8Generator::Kind env8Kind (const Patch::Envelope8Data& env) noexcept
{
    return env.kind == 1 ? Env8Generator::Kind::DCW
         : env.kind == 2 ? Env8Generator::Kind::DCO
         :                 Env8Generator::Kind::DCA;
}

void configureEnv8 (Env8Generator& generator, const Patch::Envelope8Data& env,
                    int midiNote, bool resonanceWave, double sampleRate)
{
    Env8Generator::Step steps[8];
    for (int i = 0; i < 8; ++i)
    {
        steps[i].rate = (float) env.steps[i].rate;
        steps[i].level = (float) env.steps[i].level;
        steps[i].directionDown = env.steps[i].directionDown;
    }

    generator.setKind (env8Kind (env));
    generator.setSampleRate (sampleRate);
    generator.setSteps (steps, env.endStep, env.sustainStep);
    generator.setKeyFollowScale (env.keyFollowScale);
    generator.setKeyFollowNote (midiNote);
    generator.setResonanceWave (resonanceWave);
    generator.start();
}

int expectedEnv8Samples (const Env8Generator::TimingSegment& segment,
                         double sampleRate) noexcept
{
    const double samples = segment.durationMs * sampleRate / 1000.0;
    if (! std::isfinite (samples) || samples < 0.0 || samples > 2147483647.0)
        return -1;
    return (int) std::lround (samples);
}

// DCA only: DCW/DCO held END arrivals have no step/active/holding transition.
void checkDcaSegmentAgainstDsp (Env8Generator& generator,
                                const Env8Generator::TimingSegment& segment,
                                double sampleRate)
{
    const int expected = expectedEnv8Samples (segment, sampleRate);
    const int limit = expected + 4;
    int actual = 0;
    while (actual < limit)
    {
        generator.process();
        ++actual;
        if (generator.getCurrentStep() != segment.stepIndex
            || ! generator.isActive() || generator.isHolding())
            break;
    }
    CHECK (actual == expected);
}

double rms (const float* data, int numSamples)
{
    double sum = 0.0;

    for (int i = 0; i < numSamples; ++i)
        sum += (double) data[i] * data[i];

    return std::sqrt (sum / (double) numSamples);
}

// Render an eight-note chord through attack and release at the current Output.
float renderFactoryPresetPeak (cz101::CZ101Processor& proc, int program)
{
    proc.setCurrentProgram (program);
    proc.prepareToPlay (48000.0, 512);

    constexpr int notes[] = { 36, 43, 48, 52, 55, 60, 64, 67 };
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    float peak = 0.0f;

    for (int block = 0; block < 188; ++block)
    {
        buffer.clear();
        midi.clear();

        if (block == 0)
            for (const int note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), 0);
        else if (block == 94)
            for (const int note : notes)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);

        proc.processBlock (buffer, midi);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                peak = std::max (peak, std::abs (buffer.getSample (channel, sample)));
    }

    return peak;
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
        CHECK (line1->choices.size() == 8);
        CHECK (line1->choices[0] == "SAW");
        CHECK (line1->choices[2] == "PLS");
        CHECK (line1->choices[3] == "DBL");
        CHECK (line1->choices[7] == "RES3");
    }

    CHECK (cz101::Parameters::valueText (cz101::pid::line2Wave, 0) == "SAW");
    CHECK (cz101::Parameters::valueText (cz101::pid::line2Wave, 1) == "SQR");
    CHECK (cz101::Parameters::valueText (cz101::pid::line2Wave, 7) == "RES3");
    CHECK (cz101::Parameters::valueText (cz101::pid::resonance, 1) == "ON");
    CHECK (cz101::Parameters::valueText (cz101::pid::oscMode, 0) == "MATH");
    CHECK (cz101::Parameters::valueText (cz101::pid::oscMode, 1) == "uPD933");
    CHECK (cz101::Parameters::valueText (cz101::pid::vibratoWave, 0) == "TRI");
    CHECK (cz101::Parameters::valueText (cz101::pid::vibratoWave, 1) == "SQR");
    CHECK (cz101::Parameters::valueText (cz101::pid::vibratoWave, 2) == "SAWU");
    CHECK (cz101::Parameters::valueText (cz101::pid::vibratoWave, 3) == "SAWD");
    CHECK (cz101::Parameters::valueText (cz101::pid::pitchEnvDir, 1) == "UP");
    CHECK (cz101::Parameters::valueText (cz101::pid::dcwKeyFollow, 9) == "9");
    CHECK (cz101::Parameters::valueText (cz101::pid::modLevel, 0) == "OFF");
}

// ---- Control fidelity spec (docs/PLAN_CONTROL_FIDELITY.md, step 2) ------------

namespace
{
/** The audited control spec: every plugin parameter's range and default, with
    its provenance from the CZ-101 Operation Manual audit (step 1 in
    docs/PLAN_CONTROL_FIDELITY.md). A range change must update this table (and
    the audit doc) deliberately, so the test forces a conscious decision.

    provenance codes: "hw" = matches the manual's printed range and meaning;
    "ext" = plugin extension without a CZ-101 counterpart; anything longer
    documents the intentional deviation (also listed under "Flagged"). */
struct ControlSpecEntry
{
    int id;
    int min;
    int max;
    int def;
    const char* provenance;
};

constexpr ControlSpecEntry controlSpec[] =
{
    { cz101::pid::line1Wave,    0,   7,  0, "uPD933: all 8 hw waveforms; mathematical mode clamps to 0-2" },
    { cz101::pid::line1Wave2,   0,   8,  0, "hw: WAVE FORM SECOND (0=off, 1-8=waves) drives cycle alternation; combination rules not enforced" },
    { cz101::pid::line1Window,  0,   7,  0, "uPD933: 8 hw window functions; not exposed in CZ-101 sysex" },
    { cz101::pid::line2Wave,    0,   7,  1, "uPD933: all 8 hw waveforms; mathematical mode clamps to 0-1" },
    { cz101::pid::line2Wave2,   0,   8,  0, "hw: WAVE FORM SECOND (0=off, 1-8=waves) drives cycle alternation; combination rules not enforced" },
    { cz101::pid::line2Window,  0,   7,  0, "uPD933: 8 hw window functions; not exposed in CZ-101 sysex" },
    { cz101::pid::resonance,    0,   1,  0, "ext: hw resonance lives in waveforms 6-8" },
    { cz101::pid::oscMode,      0,   1,  1, "ext: selects mathematical approximation vs uPD933 chip model (default: uPD933)" },
    { cz101::pid::dcaAttack,    0,  99, 99, "hw: DCA env RATE (99 = near vertical = fastest)" },
    { cz101::pid::dcaDecay,     0,  99, 69, "hw" },
    { cz101::pid::dcaSustain,   0,  99, 60, "hw: env LEVEL 0-99" },
    { cz101::pid::dcaRelease,   0,  99, 59, "hw" },
    { cz101::pid::dcwValue,     0,  99, 99, "hw: DCW level (99 = selected wave, 0 = pure sine)" },
    { cz101::pid::dcwAttack,    0,  99, 99, "hw: DCW env RATE" },
    { cz101::pid::dcwDecay,     0,  99, 39, "hw" },
    { cz101::pid::dcwSustain,   0,  99, 20, "hw: env LEVEL" },
    { cz101::pid::dcwRelease,   0,  99, 59, "hw" },
    { cz101::pid::dcwKeyFollow, 0,   9,  0, "hw: KEY FOLLOW WAVE RANGE 0-9, sine-ward up top" },
    { cz101::pid::dcwEnd,       0,  99,  0, "hw: DCW env end level" },
    { cz101::pid::dcaKeyFollow, 0,   9,  0, "hw: KEY FOLLOW AMP RANGE 0-9" },
    { cz101::pid::dcaVelocity,  0,   3,  1, "ext: CZ-101 has no velocity (CZ-1 touch response)" },
    { cz101::pid::vibrato,      0,  99,  0, "hw: VIBRATO DEPTH 0-99" },
    { cz101::pid::vibratoRate,  0,  99, 60, "hw: VIBRATO RATE 0-99 (separate from depth)" },
    { cz101::pid::vibratoDelay, 0,  99, 30, "hw: VIBRATO DELAY 0-99" },
    { cz101::pid::vibratoWave,  0,   3,  0, "hw: VIBRATO WAVE = 1-4 (tri, sqr, saw up, saw down)" },
    { cz101::pid::pitchEnv,     0,  99,  0, "hw: DCO env LEVEL; <64 fine = level/16 st, >=64 coarse = (level-60)*2 st (66 = +1 oct)" },
    { cz101::pid::pitchEnvDir,  0,   1,  0, "ext: sweep sign (hw derives direction from the step sequence)" },
    { cz101::pid::pitchEnvRate, 0,  99,  0, "hw: DCO env RATE 0-99 (0 = slow, 99 = fast)" },
    { cz101::pid::modLevel,     0,  99,  0, "ext: hw RING MODULATION is on/off per line" },
    { cz101::pid::noiseLevel,   0,  99,  0, "ext: hw NOISE is on/off per line" },
    { cz101::pid::detunePol,   0,   1,  0, "hw: DETUNE polarity +/- (patch byte 1 bit 0)" },
    { cz101::pid::detuneOct,   0,   3,  0, "hw: DETUNE OCT 0-3 (byte 3 = oct*12 + note)" },
    { cz101::pid::detuneNote,  0,  11,  0, "hw: DETUNE NOTE 0-11 (byte 3 = oct*12 + note)" },
    { cz101::pid::detuneFine,  0,  60,  0, "hw: DETUNE FINE 0-60 (byte 2 = serialise(fine) << 2)" },
    { cz101::pid::octaveRange,  0,   2,  1, "hw: OCTAVE RANGE = -1/0/+1 (stored 0/1/2, displayed -1/0/+1)" },
    { cz101::pid::lineSelect,   0,   3,  3, "hw: LINE SELECT = 1/2/1+1'/1+2'" },
    { cz101::pid::bendRange,    0,  12,  2, "hw: BEND RANGE = 0-12 semitones" },
    { cz101::pid::portamentoTime, 0, 99,  0, "hw: PORTAMENTO TIME = 0-99" },
    { cz101::pid::portamentoOn, 0,   1,  0, "hw: PORTAMENTO on/off (MIDI CC 65)" },
    { cz101::pid::chorus,       0,  99, 40, "ext: no chorus on the CZ-101" },
    { cz101::pid::outputLevel,  0, 100, 40, "ext: hw volume is a physical knob, not patch data" },
};
} // namespace

TEST_CASE (control_spec_matches_the_cz101_hardware_audit)
{
    cz101::CZ101Processor proc;
    auto& state = apvts (proc);

    // Every parameter is audited exactly once.
    CHECK (sizeof (controlSpec) / sizeof (controlSpec[0]) == (size_t) cz101::pid::numParams);

    for (const auto& spec : controlSpec)
    {
        CHECK (cz101::Parameters::minValue (spec.id) == spec.min);
        CHECK (cz101::Parameters::maxValue (spec.id) == spec.max);
        CHECK (cz101::Parameters::defaultValue (spec.id) == spec.def);

        auto* param = state.getParameter (cz101::Parameters::paramId (spec.id));

        if (param == nullptr) { CHECK (param != nullptr); continue; }

        // Integer parameters must step in whole units across exactly the
        // audited range (the instrument's "every step is meaningful" rule);
        // choice parameters expose exactly max-min+1 choices.
        if (auto* asInt = dynamic_cast<juce::AudioParameterInt*> (param))
        {
            const auto& range = asInt->getNormalisableRange();
            CHECK (range.start == (float) spec.min);
            CHECK (range.end == (float) spec.max);
            CHECK (range.interval == 1.0f);
        }
        else if (auto* asChoice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            CHECK (asChoice->choices.size() == spec.max - spec.min + 1);
        }
        else
        {
            CHECK (false); // parameter type outside the audited int/choice set
        }

        CHECK_NEAR (param->getDefaultValue(),
                    param->convertTo0to1 ((float) spec.def), 1.0e-6f);
    }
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

    CHECK (programs.size() == 16);  // the 16 HW factory sysex presets only
    CHECK (proc.getNumPrograms() == (int) programs.size());

    for (size_t i = 0; i < programs.size(); ++i)
    {
        proc.setCurrentProgram ((int) i);

        CHECK (proc.getCurrentProgram() == (int) i);
        CHECK (proc.getProgramName ((int) i) == programs[i].name);
        CHECK (juce::String (programs[i].bank) == "HW Factory");
        CHECK (programs[i].tags.joinIntoString ("/") == "HW/ROM/Factory");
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
        midi.clear();   // hosts deliver a fresh buffer per block
        proc.processBlock (buffer, midi);
        idle += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (idle < 0.001);

    proc.keyboard().noteOn (1, 60, 0.9f);
    double sounding = 0.0;

    for (int i = 0; i < 60; ++i)
    {
        buffer.clear();
        midi.clear();
        proc.processBlock (buffer, midi);
        sounding += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (sounding > 0.05);

    proc.keyboard().allNotesOff (0);

    for (int i = 0; i < 10; ++i)
    {
        buffer.clear();
        midi.clear();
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

TEST_CASE (ui_spot_colours_are_casio_blue)
{
    CHECK (cz101::colours::accent == juce::Colour { 0xff2468a8 });
    CHECK (cz101::colours::accentDim == juce::Colour { 0xff173b63 });
    CHECK (cz101::colours::buttonFace == juce::Colour { 0xff1f4e79 });

    const juce::Colour spots[] = { cz101::colours::accent,
                                   cz101::colours::accentDim,
                                   cz101::colours::buttonFace };
    for (const auto& colour : spots)
        CHECK (colour.getBlue() > colour.getRed()
               && colour.getBlue() > colour.getGreen());
}

TEST_CASE (lcd_ink_is_bright_and_traces_keep_their_original_color)
{
    CHECK (cz101::colours::lcdText == juce::Colour { 0xffc0f760 });
    CHECK (cz101::colours::lcdTrace == juce::Colour { 0xff70d890 });

    const auto linear = [] (double value)
    {
        const double s = value / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow ((s + 0.055) / 1.055, 2.4);
    };
    const auto luminanceRGB = [&] (double r, double g, double b)
    {
        return 0.2126 * linear (r) + 0.7152 * linear (g) + 0.0722 * linear (b);
    };
    const auto luminance = [&] (juce::Colour colour)
    {
        return luminanceRGB (colour.getRed(), colour.getGreen(), colour.getBlue());
    };
    const auto contrastLuminance = [] (double a, double b)
    {
        return (std::max (a, b) + 0.05) / (std::min (a, b) + 0.05);
    };
    const auto contrast = [&] (juce::Colour a, juce::Colour b)
    {
        return contrastLuminance (luminance (a), luminance (b));
    };
    const auto blendedLuminance = [&] (juce::Colour foreground, float alpha)
    {
        const auto background = cz101::colours::lcd;
        const auto mix = [alpha] (int f, int b) { return alpha * f + (1.0f - alpha) * b; };
        return luminanceRGB (mix (foreground.getRed(), background.getRed()),
                             mix (foreground.getGreen(), background.getGreen()),
                             mix (foreground.getBlue(), background.getBlue()));
    };

    CHECK (contrast (cz101::colours::lcdText, cz101::colours::lcd) > 14.0);
    CHECK (contrast (cz101::colours::lcdTrace, cz101::colours::lcd) > 10.0);
    CHECK (contrast (cz101::colours::lcdText, cz101::colours::lcd)
           > contrast (cz101::colours::lcdTrace, cz101::colours::lcd) * 1.35);
    CHECK (contrastLuminance (blendedLuminance (cz101::colours::lcdText,
                                                cz101::colours::lcdSecondaryInkAlpha),
                              luminance (cz101::colours::lcd)) > 11.0);
    CHECK (contrastLuminance (blendedLuminance (cz101::colours::lcdText,
                                                cz101::colours::lcdSmallInkAlpha),
                              luminance (cz101::colours::lcd)) > 10.0);
}

// ---- UI controls (headless interaction) ---------------------------------------

/** Depth-first search for every child of the given type. */
template <typename T>
void findAllInto (juce::Component& root, juce::Array<T*>& found)
{
    for (auto* child : root.getChildren())
    {
        if (auto* typed = dynamic_cast<T*> (child))
            found.add (typed);

        findAllInto (*child, found);
    }
}

template <typename T>
juce::Array<T*> findAll (juce::Component& root)
{
    juce::Array<T*> found;
    findAllInto (root, found);
    return found;
}

/** Finds a direct child button by its label. */
juce::Button* findButton (juce::Component& parent, const char* text)
{
    for (auto* child : parent.getChildren())
        if (auto* button = dynamic_cast<juce::Button*> (child))
            if (button->getButtonText() == text)
                return button;

    return nullptr;
}

juce::Button* findButtonDeep (juce::Component& root, const char* text)
{
    for (auto* child : root.getChildren())
    {
        if (auto* button = dynamic_cast<juce::Button*> (child))
            if (button->getButtonText() == text)
                return button;

        if (auto* found = findButtonDeep (*child, text))
            return found;
    }

    return nullptr;
}

/** Lets the message loop deliver everything already posted to it. */
void pumpMessageLoop (int milliseconds = 5)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (milliseconds);
}

struct TempPresetDirectory
{
    juce::File path;

    TempPresetDirectory()
        : path (juce::File::createTempFile ("CZ101PresetTest"))
    {
        path.deleteFile();
        path.createDirectory();
    }

    ~TempPresetDirectory()
    {
        path.deleteRecursively();
    }

    TempPresetDirectory (const TempPresetDirectory&) = delete;
    TempPresetDirectory& operator= (const TempPresetDirectory&) = delete;
};

/** A real processor with a real editor, on an initialised message manager. */
struct EditorFixture
{
    EditorFixture()
    {
        processor.prepareToPlay (48000.0, 512);
        editor.reset (processor.createEditor());
    }

    cz101::CZ101Processor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

TEST_CASE (waveform_preview_uses_independent_line_dcw)
{
    Patch patch;
    patch.useUpd933 = true;
    patch.use8StageEnvelopes = true;
    patch.lineSelect = 3;
    patch.line1.wave = 0;
    patch.line2.wave = 0;
    patch.dcwEnv8.enabled = true;
    patch.dcwEnv8.endStep = 4;
    patch.dcwEnv8.sustainStep = 1;
    patch.dcwEnv8.steps[1].level = 20;
    patch.dcwEnv8Line2.enabled = true;
    patch.dcwEnv8Line2.endStep = 5;
    patch.dcwEnv8Line2.sustainStep = 2;
    patch.dcwEnv8Line2.steps[2].level = 80;

    const auto l1 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    const auto l2 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    const auto mix = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);

    CHECK (l1.points.size() == 256);
    CHECK (l2.points.size() == 256);
    CHECK (mix.points.size() == 256);
    CHECK_NEAR (mix.line1Dcw, 25.0f * (99.0f / 127.0f), 1.0e-6f);
    CHECK_NEAR (mix.line2Dcw, 102.0f * 99.0f / 127.0f, 1.0e-6f);
    CHECK (rms (l1.points.data(), (int) l1.points.size()) > 0.001);
    CHECK (rms (l2.points.data(), (int) l2.points.size()) > 0.001);
    CHECK (l1.points != l2.points);

    if (l1.points.size() == l2.points.size() && mix.points.size() == l1.points.size())
        for (size_t i = 0; i < mix.points.size(); ++i)
            CHECK_NEAR (mix.points[i], l1.points[i] + l2.points[i], 1.0e-6f);

    // END overrides the raw step level. Sustain at END cannot hold either.
    patch.dcwEnv8.sustainStep = -1;
    patch.dcwEnv8.steps[4].level = 35;
    patch.dcwEnv8Line2.sustainStep = -1;
    patch.dcwEnv8Line2.steps[5].level = 65;
    const auto ends = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (ends.line1Dcw, 0.0f, 1.0e-6f);
    CHECK_NEAR (ends.line2Dcw, 0.0f, 1.0e-6f);

    patch.dcwEnv8.sustainStep = patch.dcwEnv8.endStep;
    patch.dcwEnv8Line2.sustainStep = patch.dcwEnv8Line2.endStep;
    const auto sustainAtEnd = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (sustainAtEnd.line1Dcw, 0.0f, 1.0e-6f);
    CHECK_NEAR (sustainAtEnd.line2Dcw, 0.0f, 1.0e-6f);

    // A disabled line-2 envelope falls back to line 1's effective value.
    patch.dcwEnv8Line2.enabled = false;
    const auto disabled = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    CHECK_NEAR (disabled.line2Dcw, 0.0f, 1.0e-6f);

    // Resonance uses the firmware's stored-level minimum of 7, not raw UI 7.
    patch.line1.wave = 6;
    patch.line2.wave = 6;
    patch.dcwEnv8Line2.enabled = true;
    const auto resonance = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (resonance.line1Dcw, 7.0f * 99.0f / 127.0f, 1.0e-6f);
    CHECK_NEAR (resonance.line2Dcw, 7.0f * 99.0f / 127.0f, 1.0e-6f);

    patch.use8StageEnvelopes = false;
    patch.dcwValue = 90;
    patch.dcwEnd = 0;
    patch.dcwSustain = 33;
    const auto legacy = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (legacy.line1Dcw, 60.0f, 1.0e-6f);
    CHECK_NEAR (legacy.line2Dcw, 60.0f, 1.0e-6f);
}

TEST_CASE (waveform_preview_follows_line_select_and_sharing)
{
    Patch patch;
    patch.useUpd933 = true;
    patch.use8StageEnvelopes = true;
    patch.lineSelect = 3;
    patch.line1.wave = 0;
    patch.line2.wave = 0;
    patch.dcwEnv8.enabled = true;
    patch.dcwEnv8.sustainStep = 1;
    patch.dcwEnv8.steps[1].level = 20;
    patch.dcwEnv8Line2.enabled = true;
    patch.dcwEnv8Line2.sustainStep = 2;
    patch.dcwEnv8Line2.steps[2].level = 80;

    const auto l1 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    const auto l2 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);

    patch.lineSelect = 0;
    const auto line1Only = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK (! line1Only.line1Muted);
    CHECK (line1Only.line2Muted);
    const auto soloMuted = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    CHECK (soloMuted.line2Muted);
    CHECK (rms (soloMuted.points.data(), (int) soloMuted.points.size()) > 0.001);

    if (line1Only.points.size() == l1.points.size()
        && soloMuted.points.size() == l2.points.size())
    {
        for (size_t i = 0; i < l1.points.size(); ++i)
        {
            CHECK_NEAR (line1Only.points[i], l1.points[i], 1.0e-6f);
            CHECK_NEAR (soloMuted.points[i], l2.points[i], 1.0e-6f);
        }
    }

    patch.lineSelect = 1;
    const auto line2Only = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK (line2Only.line1Muted);
    CHECK (! line2Only.line2Muted);
    if (line2Only.points.size() == l2.points.size())
        for (size_t i = 0; i < l2.points.size(); ++i)
            CHECK_NEAR (line2Only.points[i], l2.points[i], 1.0e-6f);

    // 1+1' shares line 1's DCW, wave and window with line 2.
    patch.lineSelect = 2;
    patch.line1.wave = 0;
    patch.line2.wave = 1;
    patch.line1.window = 2;
    patch.line2.window = 5;
    const auto shared1 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    const auto shared2 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    const auto sharedMix = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK (shared2.line2UsesLine1);
    CHECK_NEAR (shared2.line2Dcw, 25.0f * (99.0f / 127.0f), 1.0e-6f);
    CHECK (shared2.line2Wave == shared1.line1Wave);
    CHECK (shared2.points == shared1.points);

    if (sharedMix.points.size() == shared1.points.size()
        && shared2.points.size() == shared1.points.size())
        for (size_t i = 0; i < sharedMix.points.size(); ++i)
            CHECK_NEAR (sharedMix.points[i], shared1.points[i] + shared2.points[i], 1.0e-6f);
}

TEST_CASE (waveform_preview_dcw_matches_envelope_generator)
{
    const auto engineDcw = [] (const Patch::Envelope8Data& env, bool resonance)
    {
        cz101::EnvelopeGenerator8 generator;
        generator.setKind (cz101::EnvelopeGenerator8::Kind::DCW);
        generator.setSampleRate (40000.0);

        cz101::EnvelopeGenerator8::Step steps[8];
        for (int i = 0; i < 8; ++i)
        {
            steps[i].rate = 99.0f;
            steps[i].level = (float) env.steps[i].level;
            steps[i].directionDown = env.steps[i].directionDown;
        }

        generator.setSteps (steps, env.endStep, env.sustainStep);
        generator.setKeyFollowScale (0);
        generator.setKeyFollowNote (60);
        generator.setResonanceWave (resonance);
        generator.start();
        for (int i = 0; i < 2048; ++i)
            generator.process();

        return (float) generator.dcwHardwareValue() * (99.0f / 1016.0f);
    };

    Patch patch;
    patch.use8StageEnvelopes = true;
    patch.lineSelect = 3;
    patch.dcwEnv8.enabled = true;
    patch.dcwEnv8.endStep = 4;
    patch.dcwEnv8.sustainStep = 1;
    patch.dcwEnv8.steps[1].level = 20;
    patch.dcwEnv8Line2.enabled = true;
    patch.dcwEnv8Line2.endStep = 5;
    patch.dcwEnv8Line2.sustainStep = 2;
    patch.dcwEnv8Line2.steps[2].level = 80;

    auto preview = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (preview.line1Dcw, engineDcw (patch.dcwEnv8, false), 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, engineDcw (patch.dcwEnv8Line2, false), 1.0e-5f);

    patch.dcwEnv8.sustainStep = -1;
    patch.dcwEnv8Line2.sustainStep = -1;
    preview = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (preview.line1Dcw, engineDcw (patch.dcwEnv8, false), 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, engineDcw (patch.dcwEnv8Line2, false), 1.0e-5f);

    patch.dcwEnv8.sustainStep = patch.dcwEnv8.endStep;
    patch.dcwEnv8Line2.sustainStep = patch.dcwEnv8Line2.endStep;
    preview = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (preview.line1Dcw, engineDcw (patch.dcwEnv8, false), 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, engineDcw (patch.dcwEnv8Line2, false), 1.0e-5f);

    patch.line1.wave = 6;
    patch.line2.wave = 6;
    preview = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (preview.line1Dcw, engineDcw (patch.dcwEnv8, true), 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, engineDcw (patch.dcwEnv8Line2, true), 1.0e-5f);

    patch.dcwEnv8.sustainStep = 1;
    patch.dcwEnv8.steps[1].level = 0;
    patch.dcwEnv8Line2.sustainStep = 2;
    patch.dcwEnv8Line2.steps[2].level = 0;
    preview = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK_NEAR (preview.line1Dcw, engineDcw (patch.dcwEnv8, true), 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, engineDcw (patch.dcwEnv8Line2, true), 1.0e-5f);
    CHECK_NEAR (preview.line1Dcw, 7.0f * 99.0f / 127.0f, 1.0e-5f);
    CHECK_NEAR (preview.line2Dcw, 7.0f * 99.0f / 127.0f, 1.0e-5f);
}

TEST_CASE (waveform_preview_math_mode_renders_both_lines)
{
    Patch patch;
    patch.useUpd933 = false;
    patch.use8StageEnvelopes = true;
    patch.lineSelect = 3;
    patch.line1.wave = 2;
    patch.line2.wave = 1;
    patch.resonance = true;
    patch.dcwEnv8.enabled = true;
    patch.dcwEnv8.endStep = 4;
    patch.dcwEnv8.sustainStep = 1;
    patch.dcwEnv8.steps[1].level = 20;
    patch.dcwEnv8Line2.enabled = true;
    patch.dcwEnv8Line2.endStep = 5;
    patch.dcwEnv8Line2.sustainStep = 2;
    patch.dcwEnv8Line2.steps[2].level = 80;

    const auto l1 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    const auto l2 = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    const auto mix = cz101::renderWaveformPreview (patch, cz101::WaveformView::mix);
    CHECK (! mix.source.useUpd933);
    CHECK (mix.line2Wave == -1);
    CHECK_NEAR (mix.line1Dcw, 25.0f * (99.0f / 127.0f), 1.0e-6f);
    CHECK_NEAR (mix.line2Dcw, 102.0f * 99.0f / 127.0f, 1.0e-6f);
    CHECK (rms (l1.points.data(), (int) l1.points.size()) > 0.001);
    CHECK (rms (l2.points.data(), (int) l2.points.size()) > 0.001);
    CHECK (l1.points != l2.points);

    if (l1.points.size() == l2.points.size() && mix.points.size() == l1.points.size())
        for (size_t i = 0; i < mix.points.size(); ++i)
            CHECK_NEAR (mix.points[i], l1.points[i] + l2.points[i], 1.0e-6f);

    patch.lineSelect = 2;
    const auto shared = cz101::renderWaveformPreview (patch, cz101::WaveformView::line2);
    CHECK (shared.line2UsesLine1);
    CHECK (shared.line2Wave == -1);
    CHECK_NEAR (shared.line2Dcw, 25.0f * (99.0f / 127.0f), 1.0e-6f);

    patch.line1.wave = 7;
    const auto clamped = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    patch.line1.wave = 2;
    const auto expected = cz101::renderWaveformPreview (patch, cz101::WaveformView::line1);
    CHECK (clamped.points == expected.points);
}

TEST_CASE (waveform_display_view_buttons_are_ui_only)
{
    EditorFixture fx;
    const auto displays = findAll<cz101::WaveformDisplay> (*fx.editor);
    CHECK (displays.size() == 1);
    if (displays.isEmpty())
        return;

    auto* display = displays[0];
    CHECK (display->isVisible());
    CHECK (display->getView() == cz101::WaveformView::mix);
    const auto buttons = findAll<juce::ToggleButton> (*display);
    CHECK (buttons.size() == 3);
    if (buttons.size() != 3)
        return;

    CHECK (buttons[0]->getButtonText() == "L1");
    CHECK (buttons[1]->getButtonText() == "L2");
    CHECK (buttons[2]->getButtonText() == "MIX");
    CHECK (buttons[0]->getRight() <= buttons[1]->getX());
    CHECK (buttons[1]->getRight() <= buttons[2]->getX());

    const auto before = cz101::Parameters::readPatch (apvts (fx.processor));
    buttons[0]->triggerClick();
    pumpMessageLoop (20);
    CHECK (display->getView() == cz101::WaveformView::line1);
    buttons[1]->triggerClick();
    pumpMessageLoop (20);
    CHECK (display->getView() == cz101::WaveformView::line2);
    buttons[2]->triggerClick();
    pumpMessageLoop (20);
    CHECK (display->getView() == cz101::WaveformView::mix);
    CHECK (! buttons[0]->getToggleState());
    CHECK (! buttons[1]->getToggleState());
    CHECK (buttons[2]->getToggleState());
    CHECK (patchesEqual (before, cz101::Parameters::readPatch (apvts (fx.processor))));
    fx.editor->setSize (960, 600);
    CHECK (display->isVisible());
}

TEST_CASE (waveform_display_legacy_layout_protects_strips)
{
    EditorFixture fx;
    fx.processor.setEnvelopeMode (false);
    pumpMessageLoop (150);
    fx.editor->setSize (960, 600);

    const auto displays = findAll<cz101::WaveformDisplay> (*fx.editor);
    const auto panels = findAll<cz101::SectionPanel> (*fx.editor);
    CHECK (displays.size() == 1);
    CHECK (panels.size() == 3);
    if (displays.isEmpty() || panels.size() != 3)
        return;

    auto* display = displays[0];
    CHECK (! display->isVisible());

    juce::Array<cz101::ParameterStrip*> strips;
    for (auto* child : panels[0]->getChildren())
        if (auto* strip = dynamic_cast<cz101::ParameterStrip*> (child))
            if (strip->isVisible())
                strips.add (strip);

    CHECK (strips.size() == 15);
    for (int i = 0; i < strips.size(); ++i)
        for (int j = i + 1; j < strips.size(); ++j)
            CHECK (! strips[i]->getBounds().intersects (strips[j]->getBounds()));

    fx.editor->setSize (1180, 720);
    CHECK (display->isVisible());
    if (display->isVisible())
        for (auto* strip : strips)
            CHECK (strip->getBottom() <= display->getY());
}

TEST_CASE (every_strip_slider_sets_its_parameter_across_the_range)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    if (fx.editor == nullptr)
        return;

    // Open the automatic legacy compatibility page so every APVTS strip is
    // visible. Current ROM presets otherwise hide the fallback-only strips.
    fx.processor.setEnvelopeMode (false);
    pumpMessageLoop (150);  // allow the editor's 10 Hz page timer to fire
    CHECK (! fx.processor.is8StageEnvelopeMode());

    const auto strips = findAll<cz101::ParameterStrip> (*fx.editor);
    CHECK (strips.size() == 39);   // 15 tone + 5 envelope + 19 mod

    int stripsFullyChecked = 0;

    for (auto* strip : strips)
    {
        const auto sliders = findAll<juce::Slider> (*strip);
        CHECK (sliders.size() == 1);
        CHECK (strip->isVisible());

        if (sliders.isEmpty())
            continue;

        auto* slider = sliders[0];
        CHECK (slider->isVisible());

        const int id = strip->getParameterId();
        auto* param = fx.processor.parameters().getParameter (cz101::Parameters::paramId (id));
        CHECK (param != nullptr);

        if (param == nullptr)
            continue;

        const int min = cz101::Parameters::minValue (id);
        const int max = cz101::Parameters::maxValue (id);
        const auto read = [&] { return cz101::Parameters::getInt (fx.processor.parameters(), id); };

        // Dragging (simulated by setting the slider) reaches the parameter at
        // every discrete step of the range.
        for (int v = min; v <= max; ++v)
        {
            slider->setValue ((double) v, juce::sendNotificationSync);
            CHECK (read() == v);
        }

        // Automation/parameter changes come back to the slider: near the top,
        // in the middle, at the bottom and at the top.
        const int mid = min + (max - min) / 2;

        param->setValueNotifyingHost (param->convertTo0to1 ((float) (max - 1)));
        CHECK (slider->getValue() == (double) (max - 1));
        param->setValueNotifyingHost (param->convertTo0to1 ((float) mid));
        CHECK (slider->getValue() == (double) mid);
        param->setValueNotifyingHost (param->convertTo0to1 ((float) min));
        CHECK (slider->getValue() == (double) min);
        param->setValueNotifyingHost (param->convertTo0to1 ((float) max));
        CHECK (slider->getValue() == (double) max);

        ++stripsFullyChecked;
    }

    CHECK (stripsFullyChecked == 39);
}

TEST_CASE (editor_has_no_adsr_or_prototype_switch_and_preserves_legacy_sessions)
{
    EditorFixture fx;
    const auto editors = findAll<cz101::Envelope8Editor> (*fx.editor);
    CHECK (editors.size() == 1);
    CHECK (findButtonDeep (*fx.editor, "8-STAGE") == nullptr);
    CHECK (findButtonDeep (*fx.editor, "ADSR") == nullptr);
    CHECK (findButtonDeep (*fx.editor, "PROTO") == nullptr);
    CHECK (findButtonDeep (*fx.editor, "EXPAND") != nullptr);

    if (editors.isEmpty())
        return;

    auto* editor = editors[0];
    const auto before = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (before.use8StageEnvelopes);
    CHECK (editor->isVisible());

    const auto countVisibleStrips = [&]
    {
        int count = 0;
        for (auto* strip : findAll<cz101::ParameterStrip> (*fx.editor))
            if (strip->isVisible())
                ++count;
        return count;
    };

    CHECK (countVisibleStrips() == 24);  // 8 tone + 16 mod; no ADSR envelope strips

    // A legacy session still opens its old page automatically, but there is no
    // user-facing mode button and the stored hardware data remains untouched.
    fx.processor.setEnvelopeMode (false);
    pumpMessageLoop (150);  // allow the editor's 10 Hz page timer to fire

    const auto legacy = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (! fx.processor.is8StageEnvelopeMode());
    CHECK (! legacy.use8StageEnvelopes);
    CHECK (! editor->isVisible());
    CHECK (legacy.dcaEnv8.steps[0].rate == before.dcaEnv8.steps[0].rate);
    CHECK (legacy.dcwEnv8Line2.steps[0].level == before.dcwEnv8Line2.steps[0].level);
    CHECK (countVisibleStrips() == 39);
    CHECK (findButtonDeep (*fx.editor, "ADSR") == nullptr);

    juce::MemoryBlock block;
    fx.processor.getStateInformation (block);
    cz101::CZ101Processor restored;
    restored.setStateInformation (block.getData(), (int) block.getSize());
    CHECK (! restored.is8StageEnvelopeMode());
    CHECK (cz101::Parameters::readPatch (apvts (restored)).dcaEnv8.steps[0].rate
           == before.dcaEnv8.steps[0].rate);

    fx.processor.setEnvelopeMode (true);
    pumpMessageLoop (150);  // allow the editor's 10 Hz page timer to fire

    const auto hardware = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (fx.processor.is8StageEnvelopeMode());
    CHECK (hardware.use8StageEnvelopes);
    CHECK (editor->isVisible());
    CHECK (countVisibleStrips() == 24);
    CHECK (hardware.dcaEnv8.enabled && hardware.dcwEnv8.enabled && hardware.dcoEnv8.enabled);
    CHECK (hardware.dcaEnv8Line2.enabled && hardware.dcwEnv8Line2.enabled && hardware.dcoEnv8Line2.enabled);
    CHECK (hardware.dcaEnv8.steps[0].rate == before.dcaEnv8.steps[0].rate);
}

TEST_CASE (envelope_mode_switch_keeps_held_notes_alive)
{
    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);
    auto patch = examplePatch();
    patch.lineSelect = 3;
    cz101::Parameters::applyPatch (apvts (proc), patch);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    const auto render = [&] (int blocks)
    {
        double sum = 0.0;
        for (int i = 0; i < blocks; ++i)
        {
            buffer.clear();
            midi.clear();
            proc.processBlock (buffer, midi);
            if (i >= blocks - 10)   // measure the settled tail, not the attack
                sum += rms (buffer.getReadPointer (0), buffer.getNumSamples());
        }
        return sum;
    };

    proc.keyboard().noteOn (1, 60, 0.9f);
    CHECK (render (40) > 0.0001);

    proc.setEnvelopeMode (false);
    CHECK (render (40) > 0.0001);

    proc.setEnvelopeMode (true);
    CHECK (render (40) > 0.0001);
    proc.panic();
}

TEST_CASE (envelope8_editor_edits_steps_and_switches_layouts)
{
    EditorFixture fx;
    auto* czEditor = dynamic_cast<cz101::CZ101Editor*> (fx.editor.get());
    CHECK (czEditor != nullptr);
    if (czEditor == nullptr)
        return;

    fx.editor->setSize (960, 600);
    const auto editors = findAll<cz101::Envelope8Editor> (*fx.editor);
    CHECK (editors.size() == 1);
    if (editors.isEmpty())
        return;

    auto* editor = editors[0];
    CHECK (editor->isVisible());
    CHECK (editor->isCompactLayout());

    const auto sliders = findAll<juce::Slider> (*editor);
    const auto boxes = findAll<juce::ComboBox> (*editor);
    const auto toggles = findAll<juce::ToggleButton> (*editor);
    CHECK (sliders.size() == 2);       // rate, level
    CHECK (boxes.size() == 2);         // end, sustain
    CHECK (toggles.size() == 6);       // 3 targets + 2 lines + direction
    if (sliders.size() != 2 || boxes.size() != 2 || toggles.size() != 6)
        return;

    const auto checkRotaryLayout = [&]
    {
        for (auto* slider : sliders)
        {
            CHECK (slider->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag);
            CHECK (slider->getTextBoxPosition() == juce::Slider::TextBoxBelow);
            CHECK (slider->getTextBoxHeight() >= 12);
            CHECK (slider->getHeight() >= 42);
        }
        CHECK (sliders[0]->getRight() <= sliders[1]->getX());
        CHECK (sliders[1]->getRight() <= toggles[5]->getX());
    };
    checkRotaryLayout();

    toggles[1]->triggerClick();
    pumpMessageLoop (20);
    CHECK (editor->getTargetIndex() == 1);
    toggles[0]->triggerClick();
    pumpMessageLoop (20);
    CHECK (editor->getTargetIndex() == 0);

    auto* lineSelect = apvts (fx.processor).getParameter ("line_select");
    CHECK (lineSelect != nullptr);
    if (lineSelect == nullptr)
        return;

    lineSelect->setValueNotifyingHost (lineSelect->convertTo0to1 (3.0f));
    editor->refresh();

    const auto envFor = [] (const Patch& patch, int target, int line) -> const Patch::Envelope8Data&
    {
        if (line == 0)
        {
            if (target == 1) return patch.dcwEnv8;
            if (target == 2) return patch.dcoEnv8;
            return patch.dcaEnv8;
        }
        if (target == 1) return patch.dcwEnv8Line2;
        if (target == 2) return patch.dcoEnv8Line2;
        return patch.dcaEnv8Line2;
    };

    constexpr int step = 3;
    for (int target = 0; target < 3; ++target)
    {
        for (int line = 0; line < 2; ++line)
        {
            editor->selectTarget (target);
            editor->selectLine (line);
            editor->selectStep (step);

            const int rate = 11 + target * 17 + line * 3;
            const int level = 91 - target * 13 - line * 5;
            sliders[0]->setValue (rate, juce::sendNotificationSync);
            sliders[1]->setValue (level, juce::sendNotificationSync);

            const auto patch = cz101::Parameters::readPatch (apvts (fx.processor));
            const auto& env = envFor (patch, target, line);
            CHECK (editor->getTargetIndex() == target);
            CHECK (editor->getLineIndex() == line);
            CHECK (editor->getStepIndex() == step);
            CHECK (env.steps[step].rate == rate);
            CHECK (env.steps[step].level == level);
            CHECK (env.enabled);
        }
    }

    editor->selectStep (step);
    CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (editor->getStepIndex() == step + 1);
    CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (editor->getStepIndex() == step);

    auto patch = cz101::Parameters::readPatch (apvts (fx.processor));
    const int oldLevel = envFor (patch, 2, 1).steps[step].level;
    const int oldRate = envFor (patch, 2, 1).steps[step].rate;
    CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    patch = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (envFor (patch, 2, 1).steps[step].level == juce::jmin (99, oldLevel + 1));
    CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::upKey,
                                               juce::ModifierKeys::shiftModifier, 0)));
    patch = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (envFor (patch, 2, 1).steps[step].rate == juce::jmin (99, oldRate + 1));

    boxes[0]->setSelectedId (5, juce::sendNotificationSync);  // end step index 4
    boxes[1]->setSelectedId (4, juce::sendNotificationSync);  // sustain step index 2
    patch = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (envFor (patch, 2, 1).endStep == 4);
    CHECK (envFor (patch, 2, 1).sustainStep == 2);
    CHECK (! boxes[1]->isItemEnabled (7));  // sustain step index 5 is past END

    const bool oldDirection = envFor (patch, 2, 1).steps[step].directionDown;
    toggles[5]->triggerClick();
    pumpMessageLoop (20);
    patch = cz101::Parameters::readPatch (apvts (fx.processor));
    CHECK (envFor (patch, 2, 1).steps[step].directionDown != oldDirection);

    lineSelect->setValueNotifyingHost (lineSelect->convertTo0to1 (2.0f));
    editor->refresh();
    editor->selectLine (1);
    CHECK (editor->getLineIndex() == 0);
    CHECK (! toggles[4]->isEnabled());

    const auto beforeExpand = cz101::Parameters::readPatch (apvts (fx.processor));
    czEditor->setEnvelopeExpanded (true);
    CHECK (patchesEqual (beforeExpand,
                         cz101::Parameters::readPatch (apvts (fx.processor))));
    CHECK (! editor->isCompactLayout());
    checkRotaryLayout();
    const auto panels = findAll<cz101::SectionPanel> (*fx.editor);
    CHECK (panels.size() == 3);
    if (panels.size() == 3)
    {
        CHECK (! panels[0]->isVisible());
        CHECK (panels[1]->isVisible());
        CHECK (! panels[2]->isVisible());
    }

    const auto beforeCollapse = cz101::Parameters::readPatch (apvts (fx.processor));
    czEditor->setEnvelopeExpanded (false);
    CHECK (patchesEqual (beforeCollapse,
                         cz101::Parameters::readPatch (apvts (fx.processor))));
    CHECK (editor->isVisible());
    CHECK (editor->isCompactLayout());
    checkRotaryLayout();
    if (panels.size() == 3)
    {
        CHECK (panels[0]->isVisible());
        CHECK (panels[1]->isVisible());
        CHECK (panels[2]->isVisible());
    }

    fx.editor->setSize (1700, 1000);
    CHECK (editor->isCompactLayout());
    checkRotaryLayout();
}

TEST_CASE (envelope8_display_timing_matches_dsp_at_output_rates)
{
    cz101::CZ101Processor processor;
    processor.prepareToPlay (48000.0, 512);
    CHECK_NEAR (processor.getSampleRate(), 48000.0, 1.0e-9);

    Patch::Envelope8Data env;
    env.kind = 0;
    env.endStep = 5;
    env.sustainStep = -1;
    env.keyFollowScale = 0x2C;
    const int rates[] = { 50, 99, 33, 75, 60, 82 };
    const int levels[] = { 20, 80, 35, 90, 45, 70 };
    for (int i = 0; i < 6; ++i)
    {
        env.steps[i].rate = rates[i];
        env.steps[i].level = levels[i];
    }
    env.steps[0].directionDown = false;
    env.steps[1].directionDown = false;
    env.steps[2].directionDown = true;
    env.steps[3].directionDown = false;
    env.steps[4].directionDown = true;
    env.steps[5].directionDown = true;

    for (const double sampleRate : { 40000.0, 44100.0, 48000.0 })
    {
        const auto timing = Env8Generator::computeTiming (env, 84, false, sampleRate);
        const auto displayed = cz101::Envelope8Renderer::compute (
            env, cz101::Envelope8Renderer::Options (84, false, sampleRate));
        CHECK (timing.noteOnCount == 6);
        CHECK (timing.releaseCount == 0);
        CHECK (timing.keyFollowOffset == 10);
        CHECK (timing.noteOnSegments[1].storedRate == 0x7F);
        CHECK (timing.noteOnSegments[5].storedRate <= 0x66);
        CHECK (displayed.segments.size() == 6);
        CHECK (displayed.earlyReleaseJumpsToEnd);
        CHECK (! displayed.hasSustain);

        Env8Generator generator;
        configureEnv8 (generator, env, 84, false, sampleRate);
        for (int i = 0; i < timing.noteOnCount; ++i)
        {
            const auto& segment = timing.noteOnSegments[(size_t) i];
            checkDcaSegmentAgainstDsp (generator, segment, sampleRate);
            CHECK_NEAR (displayed.segments[(size_t) i].durationMs,
                        segment.durationMs, 1.0e-9);
            const double width = displayed.segments[(size_t) i].x1
                               - displayed.segments[(size_t) i].x0;
            CHECK_NEAR (width, segment.durationMs / timing.totalMs(), 2.0e-5);
        }
        CHECK (! generator.isActive());
        CHECK_NEAR (displayed.totalMs, timing.totalMs(), 1.0e-9);
    }

    CHECK (cz101::Envelope8Renderer::formatDuration (0.025) == "0.025 ms");
    CHECK (cz101::Envelope8Renderer::formatDuration (135.6) == "135.6 ms");
    CHECK (cz101::Envelope8Renderer::formatDuration (1234.0) == "1.23 s");
    CHECK (cz101::Envelope8Renderer::formatDuration (255590.4) == "255.6 s");
}

TEST_CASE (envelope8_display_sustain_release_matches_dsp)
{
    Patch::Envelope8Data env;
    env.kind = 0;
    env.endStep = 5;
    env.sustainStep = 2;
    const int rates[] = { 40, 55, 70, 35, 80, 99 };
    const int levels[] = { 30, 75, 50, 85, 40, 0 };
    for (int i = 0; i < 6; ++i)
    {
        env.steps[i].rate = rates[i];
        env.steps[i].level = levels[i];
    }
    env.steps[0].directionDown = false;
    env.steps[1].directionDown = false;
    env.steps[2].directionDown = true;
    env.steps[3].directionDown = false;
    env.steps[4].directionDown = true;
    env.steps[5].directionDown = true;

    constexpr double sampleRate = 40000.0;
    const auto timing = Env8Generator::computeTiming (env, 60, false, sampleRate);
    CHECK (timing.noteOnCount == 3);
    CHECK (timing.releaseCount == 3);
    CHECK (timing.sustainStep == 2);
    CHECK (timing.earlyReleaseJumpsToEnd);

    Env8Generator generator;
    configureEnv8 (generator, env, 60, false, sampleRate);
    for (int i = 0; i < timing.noteOnCount; ++i)
        checkDcaSegmentAgainstDsp (generator, timing.noteOnSegments[(size_t) i], sampleRate);

    CHECK (generator.isHolding());
    const double held = generator.process();
    CHECK_NEAR (held, timing.noteOnSegments[2].targetFixed, 1.0e-9);
    for (int i = 0; i < 100; ++i)
        CHECK_NEAR (generator.process(), held, 1.0e-9);

    generator.release();
    CHECK (generator.getCurrentStep() == 3);
    for (int i = 0; i < timing.releaseCount; ++i)
        checkDcaSegmentAgainstDsp (generator, timing.releaseSegments[(size_t) i], sampleRate);
    CHECK (! generator.isActive());

    const auto displayed = cz101::Envelope8Renderer::compute (env);
    CHECK (displayed.segments.size() == 6);
    CHECK (displayed.hasSustain);
    CHECK (displayed.hasRelease);
    CHECK_NEAR (displayed.holdEndX - displayed.sustainX, 0.18, 1.0e-5);
    CHECK_NEAR (displayed.sustainX, displayed.segments[2].x1, 1.0e-6);
    CHECK_NEAR (displayed.holdEndX, displayed.segments[3].x0, 1.0e-6);
    CHECK_NEAR (displayed.totalMs, timing.totalMs(), 1.0e-9);

    for (size_t i = 0; i < displayed.segments.size(); ++i)
    {
        const auto& segment = i < 3 ? timing.noteOnSegments[i]
                                    : timing.releaseSegments[i - 3];
        const auto& renderSegment = displayed.segments[i];
        CHECK (renderSegment.release == (i >= 3));
        CHECK_NEAR (renderSegment.durationMs, segment.durationMs, 1.0e-9);
        const double width = renderSegment.x1 - renderSegment.x0;
        CHECK_NEAR (width, segment.durationMs / timing.totalMs() * 0.82, 2.0e-5);
    }
    CHECK (cz101::Envelope8Renderer::label (env).contains ("S3"));
}

TEST_CASE (envelope8_display_early_release_and_sustain_at_end)
{
    Patch::Envelope8Data env;
    env.kind = 0;
    env.endStep = 4;
    env.sustainStep = -1;
    for (int i = 0; i < 4; ++i)
    {
        env.steps[i].rate = 50 + i * 5;
        env.steps[i].level = 20 + i * 20;
        env.steps[i].directionDown = false;
    }
    env.steps[4].rate = 99;
    env.steps[4].directionDown = true;

    const auto timing = Env8Generator::computeTiming (env);
    CHECK (timing.noteOnCount == 5);
    CHECK (timing.releaseCount == 0);
    CHECK (timing.earlyReleaseJumpsToEnd);

    Env8Generator generator;
    configureEnv8 (generator, env, 60, false, 40000.0);
    checkDcaSegmentAgainstDsp (generator, timing.noteOnSegments[0], 40000.0);
    CHECK (generator.getCurrentStep() == 1);
    generator.release();
    CHECK (generator.getCurrentStep() == env.endStep);

    const auto displayed = cz101::Envelope8Renderer::compute (env);
    CHECK (displayed.earlyReleaseJumpsToEnd);
    CHECK (! displayed.hasSustain);
    CHECK (! displayed.hasRelease);

    // Note-off before a later sustain also jumps directly to END; the
    // post-sustain release path does not replace that early-release rule.
    env.sustainStep = 2;
    const auto withSustain = Env8Generator::computeTiming (env);
    CHECK (withSustain.sustainStep == 2);
    CHECK (withSustain.earlyReleaseJumpsToEnd);
    Env8Generator earlyGenerator;
    configureEnv8 (earlyGenerator, env, 60, false, 40000.0);
    checkDcaSegmentAgainstDsp (earlyGenerator, withSustain.noteOnSegments[0], 40000.0);
    CHECK (earlyGenerator.getCurrentStep() == 1);
    earlyGenerator.release();
    CHECK (earlyGenerator.getCurrentStep() == env.endStep);
    const auto sustainedDisplay = cz101::Envelope8Renderer::compute (env);
    CHECK (sustainedDisplay.hasSustain);
    CHECK (sustainedDisplay.earlyReleaseJumpsToEnd);

    env.sustainStep = env.endStep;
    const auto endSustain = Env8Generator::computeTiming (env);
    const auto endDisplayed = cz101::Envelope8Renderer::compute (env);
    CHECK (endSustain.markedSustainStep == env.endStep);
    CHECK (endSustain.sustainStep == -1);
    CHECK (endSustain.earlyReleaseJumpsToEnd);
    CHECK (endDisplayed.markedSustainStep == env.endStep);
    CHECK (! endDisplayed.hasSustain);
    CHECK (cz101::Envelope8Renderer::label (env).contains ("S5(END)"));
}

TEST_CASE (envelope8_display_dcw_key_follow_resonance_matches_dsp)
{
    Patch::Envelope8Data env;
    env.kind = 1;
    env.endStep = 2;
    env.sustainStep = -1;
    env.keyFollowScale = 255;
    env.steps[0].rate = 50;
    env.steps[0].level = 99;
    env.steps[0].directionDown = false;
    env.steps[1].rate = 40;
    env.steps[1].level = 20;
    env.steps[1].directionDown = true;
    env.steps[2].rate = 99;
    env.steps[2].level = 99;
    env.steps[2].directionDown = false;

    constexpr double sampleRate = 40000.0;
    const auto timing = Env8Generator::computeTiming (env, 84, true, sampleRate);
    CHECK (timing.keyFollowOffset == 60);
    CHECK (timing.noteOnCount == 3);
    CHECK (timing.noteOnSegments[0].storedLevel == 67);
    CHECK (timing.noteOnSegments[1].storedLevel == 7);
    CHECK (timing.noteOnSegments[2].storedLevel == 7);
    CHECK_NEAR (timing.noteOnSegments[1].targetLevel, 7.0 / 127.0, 1.0e-9);
    CHECK_NEAR (timing.noteOnSegments[2].durationMs, 0.0, 1.0e-9);

    Env8Generator generator;
    configureEnv8 (generator, env, 84, true, sampleRate);
    for (int i = 0; i < 2; ++i)
    {
        const auto& segment = timing.noteOnSegments[(size_t) i];
        const int expected = expectedEnv8Samples (segment, sampleRate);
        int actual = 0;
        while (generator.getCurrentStep() == i && actual < expected + 4)
        {
            generator.process();
            ++actual;
        }
        CHECK (actual == expected);
        CHECK (generator.getCurrentStep() == i + 1);
    }

    // Step 1 arrived at stored level 7 and immediately wrote the held END,
    // which has the same target. The displayed zero-ms END needs no sample.
    CHECK (generator.getCurrentStep() == 2);
    CHECK_NEAR (generator.process(), timing.noteOnSegments[2].targetFixed, 1.0e-9);
    CHECK (generator.getCurrentStep() == 2);

    const auto displayed = cz101::Envelope8Renderer::compute (
        env, cz101::Envelope8Renderer::Options (84, true, sampleRate));
    CHECK (displayed.keyFollowOffset == 60);
    CHECK_NEAR (displayed.segments[2].durationMs, 0.0, 1.0e-9);
    CHECK_NEAR (displayed.segments[2].x1 - displayed.segments[2].x0, 0.0, 1.0e-5);
    const juce::Rectangle<int> hitArea (0, 0, 1000, 100);
    const auto hitPlot = cz101::Envelope8Renderer::plotArea (hitArea);
    CHECK (cz101::Envelope8Renderer::hitTest (
               { hitPlot.getRight() - 1.0f, hitPlot.getCentreY() }, hitArea, env,
               cz101::Envelope8Renderer::Options (84, true, sampleRate)) == 2);

    const auto noResonance = Env8Generator::computeTiming (env, 84, false, sampleRate);
    CHECK (noResonance.noteOnSegments[1].storedLevel == 0);
    CHECK (noResonance.noteOnSegments[2].storedLevel == 0);
    CHECK_NEAR (noResonance.noteOnSegments[2].durationMs, 0.0, 1.0e-9);
}

TEST_CASE (envelope8_display_extreme_durations_match_dsp)
{
    Patch::Envelope8Data env;
    env.kind = 2;
    env.endStep = 1;
    env.sustainStep = -1;
    env.steps[0].rate = 0;
    env.steps[0].level = 99;
    env.steps[0].directionDown = false;
    env.steps[1].rate = 99;
    env.steps[1].level = 0;
    env.steps[1].directionDown = true;

    constexpr double sampleRate = 40000.0;
    const auto timing = Env8Generator::computeTiming (env, 60, false, sampleRate);
    const auto& slow = timing.noteOnSegments[0];
    const auto& fastEnd = timing.noteOnSegments[1];
    CHECK (slow.storedRate == 0);
    CHECK (slow.storedLevel == 103);
    CHECK_NEAR (slow.targetFixed, 39.0 * 65536.0 * 32.0, 1.0e-9);
    CHECK_NEAR (slow.durationMs, 255590.4, 1.0e-6);
    CHECK_NEAR (fastEnd.durationMs, 4.175, 1.0e-9);
    CHECK (cz101::Envelope8Renderer::formatDuration (slow.durationMs) == "255.6 s");

    auto keyFollowEnv = env;
    keyFollowEnv.keyFollowScale = 255;
    const auto highNote = Env8Generator::computeTiming (keyFollowEnv, 84, false, sampleRate);
    const auto lowNote = Env8Generator::computeTiming (keyFollowEnv, 20, false, sampleRate);
    CHECK (highNote.keyFollowOffset == 60);
    CHECK (lowNote.keyFollowOffset == 0);
    for (int i = 0; i < 2; ++i)
    {
        CHECK_NEAR (highNote.noteOnSegments[(size_t) i].durationMs,
                    lowNote.noteOnSegments[(size_t) i].durationMs, 1.0e-9);
        CHECK_NEAR (highNote.noteOnSegments[(size_t) i].targetFixed,
                    lowNote.noteOnSegments[(size_t) i].targetFixed, 1.0e-9);
        CHECK (highNote.noteOnSegments[(size_t) i].storedRate
               == lowNote.noteOnSegments[(size_t) i].storedRate);
    }

    const auto displayed = cz101::Envelope8Renderer::compute (env);
    for (int i = 0; i < 2; ++i)
    {
        const auto& segment = timing.noteOnSegments[(size_t) i];
        const double width = displayed.segments[(size_t) i].x1
                           - displayed.segments[(size_t) i].x0;
        CHECK_NEAR (width, segment.durationMs / timing.totalMs(), 2.0e-6);
    }

    Env8Generator generator;
    configureEnv8 (generator, env, 60, false, sampleRate);
    const int expectedSlow = expectedEnv8Samples (slow, sampleRate);
    int actualSlow = 0;
    while (generator.getCurrentStep() == 0 && actualSlow < expectedSlow + 1)
    {
        generator.process();
        ++actualSlow;
    }
    CHECK (actualSlow == expectedSlow);
    CHECK (generator.getCurrentStep() == 1);

    const int expectedEnd = expectedEnv8Samples (fastEnd, sampleRate);
    int actualEnd = 0;
    while (actualEnd < expectedEnd + 1)
    {
        const double value = generator.process();
        ++actualEnd;
        if (value == fastEnd.targetFixed)
            break;
    }
    CHECK (actualEnd == expectedEnd);
}

TEST_CASE (envelope8_display_zero_distance_and_direction_match_dsp)
{
    using G = Env8Generator;
    CHECK_NEAR (G::rateToMs (100.0, 100.0, 8.0, false, true, 40000.0), 0.0, 1.0e-9);
    CHECK_NEAR (G::rateToMs (100.0, 100.0, 8.0, false, false, 40000.0), 0.025, 1.0e-9);
    CHECK_NEAR (G::rateToMs (0.0, 100.0, 8.0, true, false, 40000.0), 0.025, 1.0e-9);

    Patch::Envelope8Data instant;
    instant.kind = 0;
    instant.endStep = 3;
    instant.sustainStep = -1;
    for (auto& step : instant.steps)
    {
        step.rate = 50;
        step.level = 0;
        step.directionDown = false;
    }

    const auto instantTiming = G::computeTiming (instant);
    const auto instantDisplayed = cz101::Envelope8Renderer::compute (instant);
    CHECK (instantTiming.noteOnCount == 4);
    CHECK_NEAR (instantTiming.totalMs(), 0.1, 1.0e-9);
    G instantGenerator;
    configureEnv8 (instantGenerator, instant, 60, false, 40000.0);
    for (int i = 0; i < 4; ++i)
    {
        CHECK_NEAR (instantTiming.noteOnSegments[(size_t) i].durationMs, 0.025, 1.0e-9);
        checkDcaSegmentAgainstDsp (instantGenerator,
                                   instantTiming.noteOnSegments[(size_t) i], 40000.0);
        CHECK_NEAR (instantDisplayed.segments[(size_t) i].x1
                    - instantDisplayed.segments[(size_t) i].x0, 0.25, 1.0e-5);
    }
    CHECK (! instantGenerator.isActive());

    Patch::Envelope8Data wrongDirection = instant;
    wrongDirection.endStep = 1;
    wrongDirection.steps[0].level = 80;
    wrongDirection.steps[0].directionDown = true;
    wrongDirection.steps[1].rate = 99;
    wrongDirection.steps[1].directionDown = true;
    const auto wrongTiming = G::computeTiming (wrongDirection);
    CHECK_NEAR (wrongTiming.noteOnSegments[0].durationMs, 0.025, 1.0e-9);
    G wrongGenerator;
    configureEnv8 (wrongGenerator, wrongDirection, 60, false, 40000.0);
    checkDcaSegmentAgainstDsp (wrongGenerator, wrongTiming.noteOnSegments[0], 40000.0);
    checkDcaSegmentAgainstDsp (wrongGenerator, wrongTiming.noteOnSegments[1], 40000.0);
    CHECK (! wrongGenerator.isActive());

    // The click mapping must use the same padded plot rectangle as draw().
    // This fast-first/slow-END envelope puts a real boundary within a few
    // pixels of the left edge, where the old full-area mapping chose END.
    Patch::Envelope8Data mapping;
    mapping.kind = 0;
    mapping.endStep = 1;
    mapping.sustainStep = -1;
    mapping.steps[0].rate = 99;
    mapping.steps[0].level = 99;
    mapping.steps[0].directionDown = false;
    mapping.steps[1].rate = 0;
    mapping.steps[1].level = 0;
    mapping.steps[1].directionDown = true;
    const auto mappingDisplay = cz101::Envelope8Renderer::compute (mapping);
    const juce::Rectangle<int> mappingArea (0, 0, 1000, 100);
    const auto mappingPlot = cz101::Envelope8Renderer::plotArea (mappingArea);
    const float boundary = mappingPlot.getX() + mappingDisplay.segments[0].x1
                         * mappingPlot.getWidth();
    CHECK (cz101::Envelope8Renderer::hitTest (
               { boundary, mappingPlot.getCentreY() }, mappingArea, mapping) == 0);
    CHECK (cz101::Envelope8Renderer::hitTest (
               { boundary + 1.0f, mappingPlot.getCentreY() }, mappingArea, mapping) == 1);
}

TEST_CASE (envelope8_display_release_edge_cases_match_dsp)
{
    Patch::Envelope8Data env;
    env.kind = 0;
    env.endStep = 2;
    env.sustainStep = 0;
    env.steps[0].rate = 50;
    env.steps[0].level = 0;
    env.steps[0].directionDown = false;
    env.steps[1].rate = 50;
    env.steps[1].level = 80;
    env.steps[1].directionDown = true;  // wrong direction from the sustain value
    env.steps[2].rate = 99;
    env.steps[2].level = 0;
    env.steps[2].directionDown = true;

    constexpr double sampleRate = 40000.0;
    const auto timing = Env8Generator::computeTiming (env, 60, false, sampleRate);
    CHECK (timing.noteOnCount == 1);
    CHECK (timing.releaseCount == 2);
    CHECK_NEAR (timing.noteOnSegments[0].durationMs, 0.025, 1.0e-9);
    CHECK_NEAR (timing.releaseSegments[0].durationMs, 0.025, 1.0e-9);

    Env8Generator generator;
    configureEnv8 (generator, env, 60, false, sampleRate);
    checkDcaSegmentAgainstDsp (generator, timing.noteOnSegments[0], sampleRate);
    CHECK (generator.isHolding());
    generator.release();
    CHECK (generator.getCurrentStep() == 1);
    checkDcaSegmentAgainstDsp (generator, timing.releaseSegments[0], sampleRate);
    CHECK (generator.getCurrentStep() == 2);
    checkDcaSegmentAgainstDsp (generator, timing.releaseSegments[1], sampleRate);
    CHECK (! generator.isActive());
}

TEST_CASE (envelope8_rate_to_ms_matches_mid_segment_early_release)
{
    Patch::Envelope8Data env;
    env.kind = 0;
    env.endStep = 3;
    env.sustainStep = 2;
    env.steps[0].rate = 10;
    env.steps[0].level = 99;
    env.steps[0].directionDown = false;
    env.steps[1].rate = 50;
    env.steps[1].level = 80;
    env.steps[1].directionDown = true;
    env.steps[2].rate = 50;
    env.steps[2].level = 40;
    env.steps[2].directionDown = true;
    env.steps[3].rate = 1;  // multi-sample, fractional mid-segment END fall
    env.steps[3].level = 0;
    env.steps[3].directionDown = true;

    for (const double sampleRate : { 40000.0, 44100.0, 48000.0 })
    {
        const auto timing = Env8Generator::computeTiming (env, 60, false, sampleRate);
        Env8Generator generator;
        configureEnv8 (generator, env, 60, false, sampleRate);

        double current = 0.0;
        for (int i = 0; i < 11; ++i)
            current = generator.process();
        CHECK (generator.getCurrentStep() == 0);
        CHECK (current > 0.0);
        CHECK (current < timing.noteOnSegments[0].targetFixed);

        const auto& end = timing.releaseSegments[(size_t) timing.releaseCount - 1];
        const double predictedMs = Env8Generator::rateToMs (
            current, end.targetFixed, end.ratePerSample,
            end.directionDown, end.sustainHold, sampleRate);
        const double predictedSamples = predictedMs * sampleRate / 1000.0;
        const double rawDistance = end.directionDown ? current - end.targetFixed
                                                     : end.targetFixed - current;
        const double rawSamples = rawDistance / (end.ratePerSample * (40000.0 / sampleRate));
        CHECK (rawSamples > 2.0);
        CHECK (std::abs (rawSamples - std::floor (rawSamples)) > 0.01);
        CHECK_NEAR (predictedSamples, std::ceil (rawSamples), 1.0e-9);
        const int expected = (int) std::lround (predictedSamples);

        generator.release();
        CHECK (generator.getCurrentStep() == env.endStep);
        int actual = 0;
        while (generator.isActive() && actual < expected + 2)
        {
            generator.process();
            ++actual;
        }
        CHECK (actual == expected);
        CHECK (! generator.isActive());
    }
}

TEST_CASE (envelope8_display_end_step_zero_matches_dsp)
{
    for (const int kind : { 1, 2 })
    {
        Patch::Envelope8Data env;
        env.kind = kind;
        env.endStep = 0;
        env.sustainStep = 0;
        env.steps[0].rate = 50;
        env.steps[0].level = 0;
        env.steps[0].directionDown = false;

        const auto timing = Env8Generator::computeTiming (env, 60, false, 40000.0);
        CHECK (timing.markedSustainStep == 0);
        CHECK (timing.sustainStep == -1);
        CHECK (timing.noteOnCount == 1);
        CHECK (timing.releaseCount == 0);
        CHECK (! timing.earlyReleaseJumpsToEnd);
        CHECK (timing.noteOnSegments[0].sustainHold);
        CHECK_NEAR (timing.totalMs(), 0.0, 1.0e-9);

        const auto displayed = cz101::Envelope8Renderer::compute (env);
        CHECK (displayed.segments.size() == 1);
        CHECK_NEAR (displayed.segments[0].x0, 0.0, 1.0e-9);
        CHECK_NEAR (displayed.segments[0].x1, 1.0, 1.0e-9);
        CHECK (cz101::Envelope8Renderer::label (env).contains ("S1(END)"));

        Env8Generator generator;
        configureEnv8 (generator, env, 60, false, 40000.0);
        CHECK_NEAR (generator.process(), timing.noteOnSegments[0].targetFixed, 1.0e-9);
        CHECK (generator.getCurrentStep() == 0);
        CHECK (generator.isActive());
    }

    // Resonance END at step zero starts below its forced stored level 7.
    // Direction-down therefore snaps upward in one sample instead of taking
    // the zero-sample already-held path.
    Patch::Envelope8Data resonance;
    resonance.kind = 1;
    resonance.endStep = 0;
    resonance.sustainStep = 0;
    resonance.steps[0].rate = 50;
    resonance.steps[0].level = 0;
    const auto timing = Env8Generator::computeTiming (resonance, 60, true, 40000.0);
    CHECK_NEAR (timing.noteOnSegments[0].targetFixed, 7.0 * 524288.0, 1.0e-9);
    CHECK_NEAR (timing.totalMs(), 0.025, 1.0e-9);

    Env8Generator generator;
    configureEnv8 (generator, resonance, 60, true, 40000.0);
    CHECK (generator.dcwHardwareValue() == 0);
    CHECK_NEAR (generator.process(), timing.noteOnSegments[0].targetFixed, 1.0e-9);
    CHECK (generator.getCurrentStep() == 0);
    CHECK (generator.isActive());
}

TEST_CASE (chorus_and_output_sliders_track_their_parameter_both_ways)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    const int ids[] = { cz101::pid::chorus, cz101::pid::outputLevel };
    const auto knobs = findAll<cz101::KnobStrip> (*fx.editor);
    CHECK (knobs.size() == 2);

    for (int i = 0; i < (int) knobs.size() && i < 2; ++i)
    {
        const int id = ids[i];
        auto* param = fx.processor.parameters().getParameter (cz101::Parameters::paramId (id));
        CHECK (param != nullptr);

        const auto sliders = findAll<juce::Slider> (*knobs[i]);
        CHECK (sliders.size() == 1);

        if (sliders.isEmpty() || param == nullptr)
            continue;

        auto* slider = sliders[0];
        const int min = cz101::Parameters::minValue (id);
        const int max = cz101::Parameters::maxValue (id);

        if (id == cz101::pid::outputLevel)
            CHECK (slider->getValue() == 40.0);

        // Moving the slider updates the parameter (host-visible).
        slider->setValue ((double) (min + 1), juce::sendNotificationSync);
        CHECK (cz101::Parameters::getInt (fx.processor.parameters(), id) == min + 1);

        slider->setValue ((double) max, juce::sendNotificationSync);
        CHECK (cz101::Parameters::getInt (fx.processor.parameters(), id) == max);

        // Parameter/automation changes come back to the slider.
        param->setValueNotifyingHost (param->convertTo0to1 ((float) (min + 5)));
        CHECK (slider->getValue() == (double) (min + 5));
    }
}

TEST_CASE (default_output_avoids_soft_clipping_across_factory_presets)
{
    // SynthEngine's softClip() is linear through this knee; above it tanh engages.
    constexpr float softClipKnee = 0.75f;
    const auto& programs = cz101::PresetManager::factoryPrograms();
    float worstPeak = 0.0f;
    const char* worstPreset = "";

    for (size_t i = 0; i < programs.size(); ++i)
    {
        cz101::CZ101Processor proc;
        CHECK (cz101::Parameters::getInt (apvts (proc), cz101::pid::outputLevel)
               == cz101::Parameters::defaultValue (cz101::pid::outputLevel));

        const float peak = renderFactoryPresetPeak (proc, (int) i);

        if (peak > worstPeak)
        {
            worstPeak = peak;
            worstPreset = programs[i].name;
        }

        if (peak > softClipKnee)
            std::printf ("  soft clipping: %s peak=%.6f\n", programs[i].name, peak);

        CHECK (peak <= softClipKnee);
    }

    std::printf ("  worst default-output peak: %s %.6f (soft-clip knee %.2f)\n",
                 worstPreset, worstPeak, softClipKnee);
}

TEST_CASE (output_parameter_drives_the_engine_gain)
{
    EditorFixture fx;

    auto* output = fx.processor.parameters().getParameter (
        cz101::Parameters::paramId (cz101::pid::outputLevel));
    CHECK (output != nullptr);

    if (output == nullptr)
        return;

    fx.processor.keyboard().noteOn (1, 60, 0.9f);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    // Muted: the held note must render silence. The first block still carries
    // the level smoother's transient, so only the settled blocks count.
    output->setValueNotifyingHost (output->convertTo0to1 (0.0f));

    double muted = 0.0;

    for (int i = 0; i < 30; ++i)
    {
        buffer.clear();
        midi.clear();
        fx.processor.processBlock (buffer, midi);

        if (i > 2)   // skip the smoother's settle transient (a few blocks)
            muted += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (muted < 1.0e-5);

    // Full output: clearly audible.
    output->setValueNotifyingHost (output->convertTo0to1 (100.0f));

    double full = 0.0;

    for (int i = 0; i < 60; ++i)
    {
        buffer.clear();
        midi.clear();
        fx.processor.processBlock (buffer, midi);
        full += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (full > 0.05);
}

TEST_CASE (program_selector_buttons_cycle_both_ways)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    const auto selectors = findAll<cz101::ProgramSelector> (*fx.editor);
    CHECK (selectors.size() == 1);

    if (selectors.isEmpty())
        return;

    auto* prev = findButton (*selectors[0], "<");
    auto* next = findButton (*selectors[0], ">");
    CHECK (prev != nullptr);
    CHECK (next != nullptr);

    if (prev == nullptr || next == nullptr)
        return;

    const int count = (int) cz101::PresetManager::factoryPrograms().size();
    auto& presets = fx.processor.presets();

    presets.loadProgram (count - 1);
    next->triggerClick();
    pumpMessageLoop();
    CHECK (presets.getCurrentIndex() == 0);            // wraps forward
    prev->triggerClick();
    pumpMessageLoop();
    CHECK (presets.getCurrentIndex() == count - 1);    // wraps back

    next->triggerClick();
    pumpMessageLoop();
    next->triggerClick();
    pumpMessageLoop();
    CHECK (presets.getCurrentIndex() == 1);
    prev->triggerClick();
    pumpMessageLoop();
    CHECK (presets.getCurrentIndex() == 0);
}

TEST_CASE (program_selector_menu_loads_and_tracks_factory_programs)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    const auto selectors = findAll<cz101::ProgramSelector> (*fx.editor);
    CHECK (selectors.size() == 1);

    if (selectors.isEmpty())
        return;

    const auto menus = findAll<juce::ComboBox> (*selectors[0]);
    CHECK (menus.size() == 1);

    if (menus.isEmpty())
        return;

    auto& menu = *menus[0];
    const auto& programs = cz101::PresetManager::factoryPrograms();
    CHECK (menu.getNumItems() == (int) programs.size());

    for (size_t i = 0; i < programs.size(); ++i)
    {
        const auto number = juce::String ((int) i + 1).paddedLeft ('0', 2);
        const auto expected = number + "  " + juce::String (programs[i].name).toUpperCase();
        CHECK (menu.getItemText ((int) i) == expected);
        CHECK (menu.getItemId ((int) i) == (int) i + 1);
    }

    juce::StringArray bankHeadings;
    int separatorCount = 0;

    for (juce::PopupMenu::MenuItemIterator it (*menu.getRootMenu(), true); it.next();)
    {
        const auto& item = it.getItem();
        if (item.isSectionHeader)
            bankHeadings.add (item.text);
        if (item.isSeparator)
            ++separatorCount;
    }

    CHECK (bankHeadings.size() == 1);
    if (bankHeadings.size() > 0)
        CHECK (bankHeadings[0] == "HW FACTORY");
    CHECK (separatorCount == 0);       // one bank: no inter-bank separators

    // Choosing a menu item follows the same path as clicking its popup entry.
    const int chosen = 5;
    menu.setSelectedId (chosen + 1, juce::sendNotificationSync);
    CHECK (fx.processor.getCurrentProgram() == chosen);
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (fx.processor)),
                         programs[(size_t) chosen].patch));

    // Host/programmatic changes flow back into the menu on refresh.
    fx.processor.setCurrentProgram (2);
    selectors[0]->refresh();
    CHECK (menu.getSelectedId() == 3);
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (fx.processor)),
                         programs[2].patch));
}

TEST_CASE (user_presets_save_to_data_directory_and_restore_full_state)
{
    TempPresetDirectory directory;
    CHECK (directory.path.isDirectory());

    cz101::CZ101Processor source (directory.path);
    cz101::Parameters::applyPatch (apvts (source), examplePatch());

    const int extensionIds[] = { cz101::pid::chorus, cz101::pid::outputLevel,
                                 cz101::pid::bendRange, cz101::pid::portamentoTime,
                                 cz101::pid::portamentoOn };
    const int extensionValues[] = { 77, 63, 7, 42, 1 };
    for (int i = 0; i < 5; ++i)
    {
        auto* parameter = apvts (source).getParameter (cz101::Parameters::paramId (extensionIds[i]));
        CHECK (parameter != nullptr);
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) extensionValues[i]));
    }

    juce::String error;
    CHECK (source.presets().saveUserPreset ("My Preset", "My Bank", { "One", "HW" }, error));
    CHECK (error.isEmpty());
    CHECK (source.presets().getUserPresetDirectory() == directory.path);
    CHECK (source.presets().getUserPresetCount() == 1);
    CHECK (source.presets().getProgramCount() == 17);
    CHECK (source.getCurrentProgram() == 16);

    juce::Array<juce::File> files;
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    CHECK (files.size() == 1);

    const auto info = source.presets().getProgramInfo (16);
    CHECK (info.name == "My Preset");
    CHECK (info.bank == "My Bank");
    CHECK (info.tags.joinIntoString ("/") == "One/HW");
    CHECK (info.description.isNotEmpty());
    CHECK (! info.readOnly);
    CHECK (! info.isHW);
    CHECK (source.presets().getProgramInfo (0).readOnly);
    CHECK (source.presets().getProgramInfo (0).isHW);

    cz101::CZ101Processor restored (directory.path);
    CHECK (restored.presets().getUserPresetCount() == 1);
    restored.setCurrentProgram (16);
    CHECK (restored.getCurrentProgram() == 16);
    CHECK (restored.getProgramName (16) == "My Preset");
    CHECK (restored.parameters().state.isEquivalentTo (source.parameters().state));
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (restored)),
                         cz101::Parameters::readPatch (apvts (source))));

    juce::MemoryBlock session;
    source.getStateInformation (session);
    CHECK (session.getSize() > 0);
    cz101::CZ101Processor restoredSession (directory.path);
    restoredSession.setStateInformation (session.getData(), (int) session.getSize());
    CHECK (restoredSession.getCurrentProgram() == 16);
    CHECK (restoredSession.parameters().state.isEquivalentTo (source.parameters().state));
}

TEST_CASE (user_preset_recall_does_not_alias_live_state)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    cz101::Parameters::applyPatch (apvts (proc), examplePatch());

    juce::String error;
    CHECK (proc.presets().saveUserPreset ("Snapshot", "User", { "Test" }, error));
    const auto savedState = proc.parameters().state.createCopy();

    proc.setCurrentProgram (16);
    auto dca = proc.parameters().state.getChildWithName ("env8").getChildWithName ("dca");
    CHECK (dca.isValid());
    if (dca.isValid())
        dca.setProperty ("level0", 1, nullptr);

    // Navigating away and back must recall the file snapshot, not the edited
    // live tree or the HW preset that was loaded in between.
    proc.setCurrentProgram (0);
    proc.setCurrentProgram (16);

    CHECK (proc.parameters().state.isEquivalentTo (savedState));
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (proc)), examplePatch()));
}

TEST_CASE (missing_user_preset_does_not_repoint_selection)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;
    CHECK (proc.presets().saveUserPreset ("A", "User", { "First" }, error));
    CHECK (proc.presets().saveUserPreset ("B", "User", { "Second" }, error));

    proc.presets().loadProgram (16);
    CHECK (proc.presets().getProgramInfo (16).name == "A");
    if (proc.presets().getProgramInfo (16).name != "A")
        return;

    juce::Array<juce::File> files;
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    juce::File missingFile;
    juce::File remainingFile;
    juce::String missingContent;
    juce::String remainingContent;
    for (const auto& file : files)
    {
        const auto text = file.loadFileAsString();
        if (text.contains ("name=\"A\"")) { missingFile = file; missingContent = text; }
        if (text.contains ("name=\"B\"")) { remainingFile = file; remainingContent = text; }
    }

    CHECK (missingFile.exists());
    CHECK (remainingFile.exists());
    if (! missingFile.exists() || ! remainingFile.exists())
        return;

    CHECK (missingFile.deleteFile());
    proc.presets().reloadUserPresets();
    CHECK (! proc.presets().hasValidSelection());
    CHECK (proc.presets().getCurrentIndex() == 0);
    CHECK (proc.presets().getUserPresetCount() == 1);

    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    const auto selectors = findAll<cz101::ProgramSelector> (*editor);
    CHECK (selectors.size() == 1);
    if (selectors.isEmpty())
        return;
    const auto menus = findAll<juce::ComboBox> (*selectors[0]);
    CHECK (menus.size() == 1);
    if (menus.isEmpty())
        return;
    CHECK (menus[0]->getSelectedId() == 0);
    editor.reset();

    // The unresolved Name/Bank marker is retained, so restoring the file can
    // recover the selection without ever selecting B by position.
    CHECK (missingFile.replaceWithText (missingContent, false, false, "\n"));
    proc.presets().reloadUserPresets();
    CHECK (proc.presets().hasValidSelection());
    CHECK (proc.presets().getCurrentIndex() == 16);
    CHECK (proc.presets().getProgramInfo (16).name == "A");
    CHECK (remainingFile.loadFileAsString() == remainingContent);
}

TEST_CASE (unmatched_selector_can_load_first_program)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;
    CHECK (proc.presets().saveUserPreset ("Base", "User", { "Test" }, error));
    proc.presets().markSelectionUnmatched();

    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    const auto selectors = findAll<cz101::ProgramSelector> (*editor);
    CHECK (selectors.size() == 1);
    if (selectors.isEmpty())
        return;
    const auto menus = findAll<juce::ComboBox> (*selectors[0]);
    CHECK (menus.size() == 1);
    if (menus.isEmpty())
        return;

    auto& menu = *menus[0];
    CHECK (menu.getSelectedId() == 0);
    menu.setSelectedId (1, juce::sendNotificationSync);

    CHECK (proc.presets().hasValidSelection());
    CHECK (proc.getCurrentProgram() == 0);
    CHECK (menu.getSelectedId() == 1);
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (proc)),
                         cz101::PresetManager::factoryPrograms()[0].patch));
}

TEST_CASE (external_patch_import_clears_selection_identity)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;
    CHECK (proc.presets().saveUserPreset ("Base", "User", { "Test" }, error));
    CHECK (proc.presets().hasValidSelection());

    proc.presets().markSelectionUnmatched();
    CHECK (! proc.presets().hasValidSelection());
    CHECK (proc.presets().getCurrentIndex() == 0);
    CHECK (proc.parameters().state.getProperty ("currentPresetName", "").toString().isEmpty());
    CHECK (proc.parameters().state.getProperty ("currentPresetBank", "").toString().isEmpty());
}

TEST_CASE (user_preset_overwrite_identity_and_hw_protection)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;

    const auto countFiles = [&]
    {
        juce::Array<juce::File> files;
        directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
        return files.size();
    };

    CHECK (proc.presets().saveUserPreset ("Shared", "Bank A", { "one" }, error));
    CHECK (proc.presets().getProgramCount() == 17);
    CHECK (countFiles() == 1);

    juce::Array<juce::File> files;
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    const auto beforeOverwrite = files.size() == 1 ? files[0].loadFileAsString() : juce::String();

    auto* wave = apvts (proc).getParameter ("line1_wave");
    CHECK (wave != nullptr);
    if (wave != nullptr)
        wave->setValueNotifyingHost (wave->convertTo0to1 (4.0f));

    // Same name + bank replaces the user file, even when tags change.
    CHECK (proc.presets().saveUserPreset ("Shared", "Bank A", { "two" }, error));
    CHECK (proc.presets().getProgramCount() == 17);
    CHECK (countFiles() == 1);
    CHECK (proc.presets().getProgramInfo (proc.getCurrentProgram()).tags.joinIntoString ("/") == "two");
    files.clear();
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    if (files.size() == 1)
        CHECK (files[0].loadFileAsString() != beforeOverwrite);
    else
        CHECK (files.size() == 1);

    // Either half of the identity may differ without replacing the first file.
    CHECK (proc.presets().saveUserPreset ("Shared", "Bank B", { "three" }, error));
    CHECK (proc.presets().getProgramCount() == 18);
    CHECK (countFiles() == 2);
    CHECK (proc.presets().saveUserPreset ("Other", "Bank A", { "four" }, error));
    CHECK (proc.presets().getProgramCount() == 19);
    CHECK (countFiles() == 3);

    const auto& hw = cz101::PresetManager::factoryPrograms()[0];
    const auto hwPatch = hw.patch;
    error.clear();
    CHECK (! proc.presets().saveUserPreset (hw.name, "HW Factory", { "User" }, error));
    CHECK (error.contains ("read-only"));
    CHECK (proc.presets().getProgramCount() == 19);
    CHECK (countFiles() == 3);
    CHECK (patchesEqual (hw.patch, hwPatch));

    // The protection is identity-based, not a blanket ban on the HW name.
    CHECK (proc.presets().saveUserPreset (hw.name, "User", { "User" }, error));
    CHECK (proc.presets().getProgramCount() == 20);
    CHECK (countFiles() == 4);
    CHECK (patchesEqual (hw.patch, hwPatch));
}

TEST_CASE (user_preset_filename_collisions_do_not_overwrite_other_identities)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;

    CHECK (proc.presets().saveUserPreset ("A/B", "Bank", { "first" }, error));
    juce::Array<juce::File> files;
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    const auto original = files.size() == 1 ? files[0].loadFileAsString() : juce::String();

    // Both names sanitize to the same legal filename, but their identities
    // differ, so the second save must choose a sibling instead of replacing.
    CHECK (proc.presets().saveUserPreset ("A?B", "Bank", { "second" }, error));
    CHECK (proc.presets().getProgramCount() == 18);

    files.clear();
    directory.path.findChildFiles (files, juce::File::findFiles, false, "*.cz101preset");
    CHECK (files.size() == 2);

    bool originalPreserved = false;
    for (const auto& file : files)
        if (file.loadFileAsString() == original)
            originalPreserved = true;
    CHECK (originalPreserved);
}

TEST_CASE (program_selector_loads_user_presets_after_hw_entries)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;
    CHECK (proc.presets().saveUserPreset ("User One", "User", { "Custom" }, error));

    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    const auto selectors = findAll<cz101::ProgramSelector> (*editor);
    CHECK (selectors.size() == 1);
    if (selectors.isEmpty())
        return;

    const auto menus = findAll<juce::ComboBox> (*selectors[0]);
    CHECK (menus.size() == 1);
    if (menus.isEmpty())
        return;

    auto& menu = *menus[0];
    CHECK (menu.getNumItems() == 17);
    CHECK (menu.getItemId (16) == 17);
    CHECK (menu.getItemText (16).contains ("USER ONE"));

    menu.setSelectedId (17, juce::sendNotificationSync);
    CHECK (proc.getCurrentProgram() == 16);
    CHECK (! proc.presets().getProgramInfo (16).isHW);
    CHECK (proc.presets().getProgramInfo (0).readOnly);
}

TEST_CASE (editor_reopen_reloads_external_user_presets)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    juce::String error;
    CHECK (proc.presets().saveUserPreset ("First", "User", { "One" }, error));

    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor.reset();

    {
        cz101::CZ101Processor otherInstance (directory.path);
        CHECK (otherInstance.presets().saveUserPreset ("External", "External", { "Two" }, error));
    }

    // The first processor has not saved or rescanned since the other instance
    // wrote the file. Constructing its editor must refresh the library.
    CHECK (proc.presets().getUserPresetCount() == 1);
    editor.reset (proc.createEditor());
    CHECK (proc.presets().getUserPresetCount() == 2);

    const auto selectors = findAll<cz101::ProgramSelector> (*editor);
    CHECK (selectors.size() == 1);
    if (selectors.isEmpty())
        return;
    const auto menus = findAll<juce::ComboBox> (*selectors[0]);
    CHECK (menus.size() == 1);
    if (menus.isEmpty())
        return;
    CHECK (menus[0]->getNumItems() == 18);
}

TEST_CASE (init_and_panic_buttons_do_their_jobs)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    auto* init  = findButton (*fx.editor, "INIT");
    auto* panic = findButton (*fx.editor, "PANIC");
    CHECK (init != nullptr);
    CHECK (panic != nullptr);

    if (init == nullptr || panic == nullptr)
        return;

    // INIT returns to the first factory program.
    fx.processor.presets().loadProgram (5);
    init->triggerClick();
    pumpMessageLoop();
    CHECK (fx.processor.presets().getCurrentIndex() == 0);
    CHECK (patchesEqual (cz101::Parameters::readPatch (apvts (fx.processor)),
                         cz101::PresetManager::factoryPrograms()[0].patch));

    // PANIC hard-cuts everything that is sounding. Set the DCA release to
    // its slowest first: a soft "all notes off" would then ring for ~12 s
    // and could not pass as a hard cut.
    if (auto* rel = fx.processor.parameters().getParameter ("dca_release"))
        rel->setValueNotifyingHost (rel->convertTo0to1 (0.0f));

    fx.processor.keyboard().noteOn (1, 48, 0.9f);
    fx.processor.keyboard().noteOn (1, 60, 0.9f);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double sounding = 0.0;

    for (int i = 0; i < 10; ++i)
    {
        buffer.clear();
        midi.clear();
        fx.processor.processBlock (buffer, midi);
        sounding += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (sounding > 0.01);
    CHECK (fx.processor.getEngineStatus().heldNotes > 0);

    panic->triggerClick();
    pumpMessageLoop();

    // Silent from the very next block — no release tail.
    double tail = 0.0;

    for (int i = 0; i < 4; ++i)
    {
        buffer.clear();
        midi.clear();
        fx.processor.processBlock (buffer, midi);
        tail += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    CHECK (fx.processor.getEngineStatus().heldNotes == 0);
    CHECK (tail < 1.0e-4);
}

// ---- Response curves (docs/PLAN_CONTROL_FIDELITY.md step 3) -------------------

namespace
{
/** Goertzel magnitude^2 of one harmonic of `fundamentalHz` in the block. */
double goertzelPower (const std::vector<float>& samples, double fundamentalHz,
                      double sampleRate, int harmonic)
{
    const double w = 6.283185307179586 * (double) harmonic * fundamentalHz / sampleRate;
    const double coeff = 2.0 * std::cos (w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;

    for (auto v : samples)
    {
        s0 = (double) v + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }

    return s1 * s1 + s2 * s2 - coeff * s1 * s2;
}
} // namespace

TEST_CASE (envelope_rate_curve_is_exponential_with_99_fastest)
{
    using G = cz101::EnvelopeGenerator;

    // 0 = the slow end (the manual's flat slope), 99 = the fast end.
    CHECK_NEAR (G::secondsForTime (0.0f, 0.0008, 4.0), 4.0, 1.0e-9);
    CHECK_NEAR (G::secondsForTime (99.0f, 0.0008, 4.0), 0.0008, 1.0e-9);

    // Exponential in between: the middle of the range is the geometric mean.
    CHECK_NEAR (G::secondsForTime (49.5f, 0.0008, 4.0), std::sqrt (0.0008 * 4.0), 1.0e-9);

    // Strictly monotonic across the whole range.
    double last = 1.0e9;

    for (int t = 0; t <= 99; t += 3)
    {
        const double seconds = G::secondsForTime ((float) t, 0.004, 1.2);
        CHECK (seconds < last);
        last = seconds;
    }

    // Behavioural: a fastest (99) attack lands on the peak at once, a slowest
    // (0) attack is still barely off the floor after 100 ms.
    G fast, slow;
    fast.setSampleRate (48000.0);
    slow.setSampleRate (48000.0);
    fast.start();
    slow.start();

    for (int i = 0; i < 4800; ++i)
    {
        fast.process (99.0f, 0.0f, 99.0f);
        slow.process (0.0f, 0.0f, 99.0f);
    }

    CHECK (fast.getValue() > 0.5f);
    CHECK (slow.getValue() < 0.05f);
}

TEST_CASE (dcw_amount_shapes_the_timbre_monotonically)
{
    using POD = cz101::PhaseDistortionOscillator;

    // The DCW amount bends the read phase of the shared table. Rendering the
    // saw shape at four amounts, the energy in harmonics 2-6 relative to the
    // fundamental must rise monotonically: 0 is the pure-ish core (the manual:
    // DCW level 0 = sine), 99 the fully bent wave.
    const float amounts[] = { 0.0f, 33.0f, 66.0f, 99.0f };
    double fractions[4] = { 0.0, 0.0, 0.0, 0.0 };

    for (int a = 0; a < 4; ++a)
    {
        POD osc;
        osc.reset (0.0);
        osc.setSmoothing (150.0, 48000.0);
        std::vector<float> samples;
        samples.reserve (16384);

        for (int i = 0; i < 16384; ++i)
            samples.push_back (osc.process (220.0, amounts[a], POD::Wave::Saw, 1.0f, 48000.0));

        const double fundamental = goertzelPower (samples, 220.0, 48000.0, 1);
        double harmonics = 0.0;

        for (int k = 2; k <= 6; ++k)
            harmonics += goertzelPower (samples, 220.0, 48000.0, k);

        fractions[a] = harmonics / (fundamental + 1.0e-12);
    }

    CHECK (fractions[0] < fractions[1]);
    CHECK (fractions[1] < fractions[2]);
    CHECK (fractions[2] < fractions[3]);
    CHECK (fractions[0] < 0.05);                       // 0 is the pure-ish core
    CHECK (fractions[3] > 4.0 * fractions[0] + 0.2);   // 99 is far richer
}

TEST_CASE (vibrato_rate_delay_and_depth_follow_the_audited_mapping)
{
    // Hardware mapping (firmware vibrato_value_to_exponential_word_2ced):
    // the 0-99 UI values compand into internal words; larger UI = faster
    // rate, longer delay, deeper vibrato.
    double lastRate = 0.0;

    for (int r = 0; r <= 99; r += 5)
    {
        const double word = (double) cz101::Lfo::rateWordForUI (r);
        CHECK (word > lastRate);
        lastRate = word;
    }

    CHECK (cz101::Lfo::delayWordForUI (0) == 0);
    CHECK (cz101::Lfo::delayWordForUI (99) > cz101::Lfo::delayWordForUI (50));
    CHECK (cz101::Lfo::depthWordForUI (0) == 1);   // expWord(1): output always 0
    CHECK (cz101::Lfo::depthWordForUI (99) == 768);

    // Depth scaling: output word = ((C * depthWord) >> 8) << 2, in internal
    // pitch units of 256/semitone. Depth UI 12 -> word 13; triangle peak
    // C = 255 -> output = (255*13>>8)<<2 = 48 -> 48/256 = 0.1875 semitones.
    cz101::Lfo lfo;
    lfo.setSampleRate (48000.0);
    lfo.setPatch (0, 55, 12, cz101::Lfo::Triangle);
    lfo.noteOn();

    double peak = 0.0;

    for (int i = 0; i < 96000; ++i)
    {
        lfo.advance();
        peak = std::max ((double) std::abs (lfo.semitones()), peak);
    }

    CHECK_NEAR (peak, 48.0 / 256.0, 0.01);

    // Delay behaviour: silent while the delay counter runs down (one count
    // per 122.08 Hz LFO step), then running at full depth.
    lfo.setPatch (99, 55, 12, cz101::Lfo::Triangle);   // delay word 639
    lfo.noteOn();

    bool stayedSilent = true;

    for (int i = 0; i < 48000 * 4; ++i)   // 4 s < 639/122.08 = 5.2 s
    {
        lfo.advance();
        if (std::abs (lfo.semitones()) > 0.0001f) { stayedSilent = false; break; }
    }

    CHECK (stayedSilent);

    bool reachedFullDepth = false;

    for (int i = 0; i < 48000 * 4; ++i)   // 4 s more: past the 5.2 s delay
    {
        lfo.advance();
        if (std::abs (lfo.semitones()) > 0.1f) { reachedFullDepth = true; break; }
    }

    CHECK (reachedFullDepth);
}

TEST_CASE (dca_key_follow_shortens_high_note_envelopes)
{
    // KEY FOLLOW 0-9 shortens the envelope as notes rise (hardware direction);
    // 0 = no effect. With a sustain level of 0 and a slow decay (17 ~ 3 s
    // base), the high note under key follow 9 has finished decaying while the
    // low note is still sounding.
    auto lateTailRms = [] (int keyFollow, int note)
    {
        cz101::CZ101Processor proc;
        Patch patch;
        patch.dcaAttack = 99;
        patch.dcaDecay = 17;
        patch.dcaSustain = 0;
        patch.dcaRelease = 99;
        patch.dcaKeyFollow = keyFollow;
        cz101::Parameters::applyPatch (apvts (proc), patch);
        proc.keyboard().noteOn (1, note, 0.9f);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int i = 0; i < 160; ++i)   // 0 .. 1.7 s: smoother settles, decay runs
        {
            buffer.clear();
            midi.clear();
            proc.processBlock (buffer, midi);
        }

        double sum = 0.0;

        for (int i = 0; i < 8; ++i)     // 1.7 .. 1.8 s: the measurement window
        {
            buffer.clear();
            midi.clear();
            proc.processBlock (buffer, midi);
            sum += rms (buffer.getReadPointer (0), buffer.getNumSamples());
        }

        return sum;
    };

    const double flatLow  = lateTailRms (0, 36);
    const double flatHigh = lateTailRms (0, 84);
    const double kfLow    = lateTailRms (9, 36);
    const double kfHigh   = lateTailRms (9, 84);

    CHECK (flatLow > 0.001);            // low note still sounding at 1.7 s+
    CHECK (flatHigh > 0.5 * flatLow);   // key follow 0: no pitch dependence
    CHECK (kfLow > 0.001);
    CHECK (kfHigh < 0.4 * kfLow);       // key follow 9: high note decayed away
}

TEST_CASE (adsr_tweak_auto_disables_corresponding_8stage_envelope)
{
    cz101::CZ101Processor proc;

    // Load a ROM factory preset — these have use8StageEnvelopes=true.
    proc.setCurrentProgram (0);

    auto patchBefore = cz101::Parameters::readPatch (apvts (proc));
    CHECK (patchBefore.use8StageEnvelopes);
    CHECK (patchBefore.dcaEnv8.enabled);
    CHECK (patchBefore.dcwEnv8.enabled);

    // Tweak a DCA ADSR param — should auto-disable only the DCA 8-stage env.
    if (auto* param = apvts (proc).getParameter ("dca_attack"))
        param->setValueNotifyingHost (param->convertTo0to1 (50.0f));

    auto patchAfterDca = cz101::Parameters::readPatch (apvts (proc));
    CHECK (! patchAfterDca.dcaEnv8.enabled);   // DCA switched to ADSR
    CHECK (patchAfterDca.dcwEnv8.enabled);      // DCW still 8-stage
    CHECK (patchAfterDca.use8StageEnvelopes);   // master switch unchanged

    // Tweak a DCW ADSR param — should auto-disable the DCW 8-stage env.
    if (auto* param = apvts (proc).getParameter ("dcw_attack"))
        param->setValueNotifyingHost (param->convertTo0to1 (50.0f));

    auto patchAfterDcw = cz101::Parameters::readPatch (apvts (proc));
    CHECK (! patchAfterDcw.dcwEnv8.enabled);   // DCW switched to ADSR

    // Reloading the preset should re-enable all 8-stage envelopes.
    proc.setCurrentProgram (0);
    auto patchReloaded = cz101::Parameters::readPatch (apvts (proc));
    CHECK (patchReloaded.dcaEnv8.enabled);
    CHECK (patchReloaded.dcwEnv8.enabled);
}

TEST_CASE (sysex_writer_round_trip)
{
    // Build a patch with distinctive values across all parameters.
    Patch original;
    original.line1.wave = 3;       // DBL
    original.line1.window = 2;
    original.line2.wave = 5;       // RES1
    original.line2.window = 4;
    original.resonance = true;
    original.useUpd933 = true;
    original.dcaAttack = 42;
    original.dcaDecay = 67;
    original.dcaSustain = 55;
    original.dcaRelease = 33;
    original.dcaKeyFollow = 5;
    original.dcaVelocity = 2;
    original.dcwValue = 88;
    original.dcwAttack = 21;
    original.dcwDecay = 43;
    original.dcwSustain = 65;
    original.dcwRelease = 87;
    original.dcwKeyFollow = 7;
    original.dcwEnd = 12;
    original.vibrato = 34;
    original.vibratoRate = 56;
    original.vibratoDelay = 78;
    original.vibratoWave = 2;
    original.pitchEnv = 90;
    original.pitchEnvDir = 1;
    original.modLevel = 45;
    original.noiseLevel = 0;
    original.detuneCoarse = 2;
    original.detuneFineSemis = 0.15625f;   // serialized fine 10 -> byte 40; exact 8.8 step

    // 8-stage envelope data (line 1)
    original.use8StageEnvelopes = true;
    original.dcaEnv8.enabled = true;
    original.dcaEnv8.endStep = 5;
    original.dcaEnv8.sustainStep = 2;
    for (int i = 0; i < 8; ++i)
    {
        original.dcaEnv8.steps[i].rate  = 10 + i * 11;
        original.dcaEnv8.steps[i].level = 90 - i * 10;
    }
    original.dcwEnv8.enabled = true;
    original.dcwEnv8.endStep = 4;
    original.dcwEnv8.sustainStep = 1;
    for (int i = 0; i < 8; ++i)
    {
        original.dcwEnv8.steps[i].rate  = 80 - i * 9;
        original.dcwEnv8.steps[i].level = 20 + i * 8;
    }
    original.dcoEnv8.enabled = true;
    original.dcoEnv8.endStep = 3;
    original.dcoEnv8.sustainStep = -1;
    for (int i = 0; i < 8; ++i)
    {
        original.dcoEnv8.steps[i].rate  = 50 + i * 5;
        original.dcoEnv8.steps[i].level = 60 + i * 3;
    }

    // Line 2 envelopes
    original.dcaEnv8Line2.enabled = true;
    original.dcaEnv8Line2.endStep = 6;
    original.dcaEnv8Line2.sustainStep = 3;
    for (int i = 0; i < 8; ++i)
    {
        original.dcaEnv8Line2.steps[i].rate  = 20 + i * 9;
        original.dcaEnv8Line2.steps[i].level = 80 - i * 8;
    }
    original.dcwEnv8Line2.enabled = true;
    original.dcwEnv8Line2.endStep = 5;
    original.dcwEnv8Line2.sustainStep = 2;
    for (int i = 0; i < 8; ++i)
    {
        original.dcwEnv8Line2.steps[i].rate  = 70 - i * 7;
        original.dcwEnv8Line2.steps[i].level = 30 + i * 9;
    }
    original.dcoEnv8Line2.enabled = true;
    original.dcoEnv8Line2.endStep = 2;
    original.dcoEnv8Line2.sustainStep = -1;
    for (int i = 0; i < 8; ++i)
    {
        original.dcoEnv8Line2.steps[i].rate  = 40 + i * 6;
        original.dcoEnv8Line2.steps[i].level = 55 + i * 4;
    }

    // Encode to sysex.
    const auto sysex = cz101::SysexWriter::patchToSysex (original);
    CHECK (sysex.size() == 264);
    CHECK (sysex[0] == 0xF0);
    CHECK (sysex[263] == 0xF7);

    // Decode back to a patch.
    Patch decoded;
    const bool parsed = cz101::SysexParser::parseToPatch (sysex.data(), sysex.size(), decoded);
    CHECK (parsed);

    // Verify key parameters survived the round-trip.
    CHECK (decoded.line1.wave == original.line1.wave);
    CHECK (decoded.line2.wave == original.line2.wave);
    CHECK (decoded.useUpd933 == original.useUpd933);
    CHECK (decoded.use8StageEnvelopes == original.use8StageEnvelopes);
    CHECK (decoded.detuneCoarse == original.detuneCoarse);
    CHECK (decoded.detuneFineSemis == original.detuneFineSemis);

    // Verify 8-stage envelope data survived.
    CHECK (decoded.dcaEnv8.enabled == original.dcaEnv8.enabled);
    CHECK (decoded.dcaEnv8.endStep == original.dcaEnv8.endStep);
    CHECK (decoded.dcaEnv8.sustainStep == original.dcaEnv8.sustainStep);

    for (int i = 0; i <= original.dcaEnv8.endStep; ++i)
    {
        CHECK (decoded.dcaEnv8.steps[i].rate == original.dcaEnv8.steps[i].rate);
        CHECK (decoded.dcaEnv8.steps[i].level == original.dcaEnv8.steps[i].level);
    }

    CHECK (decoded.dcwEnv8.enabled == original.dcwEnv8.enabled);
    CHECK (decoded.dcwEnv8.endStep == original.dcwEnv8.endStep);
    CHECK (decoded.dcwEnv8.sustainStep == original.dcwEnv8.sustainStep);

    for (int i = 0; i <= original.dcwEnv8.endStep; ++i)
    {
        CHECK (decoded.dcwEnv8.steps[i].rate == original.dcwEnv8.steps[i].rate);
        CHECK (decoded.dcwEnv8.steps[i].level == original.dcwEnv8.steps[i].level);
    }

    // Line 2 envelopes.
    CHECK (decoded.dcaEnv8Line2.enabled == original.dcaEnv8Line2.enabled);
    CHECK (decoded.dcaEnv8Line2.endStep == original.dcaEnv8Line2.endStep);
    CHECK (decoded.dcwEnv8Line2.enabled == original.dcwEnv8Line2.enabled);
    CHECK (decoded.dcwEnv8Line2.endStep == original.dcwEnv8Line2.endStep);

    // Key follow survived.
    CHECK (decoded.dcaKeyFollow == original.dcaKeyFollow);
    CHECK (decoded.dcwKeyFollow == original.dcwKeyFollow);
}

TEST_CASE (factory_presets_survive_the_plugin_parameter_round_trip)
{
    // The plugin engine is fed from Parameters::readPatch (PluginProcessor),
    // so every factory preset must survive parseToPatch -> applyPatch ->
    // readPatch unchanged. Regression guard: wave2/wave2Present had no
    // persistence, so every dual-wave alternation preset (Elec. Organ,
    // Fantastic Piano, etc.) played a static wave in the plugin while the
    // render-tool validation path kept the alternation.
    cz101::CZ101Processor proc;
    auto& state = apvts (proc);

    for (int i = 0; i < cz101::numFactorySysexPresets; ++i)
    {
        const auto& preset = cz101::factorySysexPresets[i];

        Patch direct;
        CHECK (cz101::SysexParser::parseToPatch (preset.data, cz101::FactorySysexPreset::size, direct));

        cz101::Parameters::applyPatch (state, direct);
        const Patch roundTripped = cz101::Parameters::readPatch (state);

        if (! patchesEqual (direct, roundTripped))
        {
            std::printf ("  round-trip mismatch: %s (pos %d)\n", preset.name, i);
            std::printf ("    L1 wave %d/%d w2 %d/%d pres %d/%d win %d/%d | L2 wave %d/%d w2 %d/%d pres %d/%d win %d/%d\n",
                direct.line1.wave, roundTripped.line1.wave, direct.line1.wave2, roundTripped.line1.wave2,
                (int) direct.line1.wave2Present, (int) roundTripped.line1.wave2Present,
                direct.line1.window, roundTripped.line1.window,
                direct.line2.wave, roundTripped.line2.wave, direct.line2.wave2, roundTripped.line2.wave2,
                (int) direct.line2.wave2Present, (int) roundTripped.line2.wave2Present,
                direct.line2.window, roundTripped.line2.window);
            std::printf ("    coarse %d/%d fine %.4f/%.4f | dcaKF %d/%d dcaVel %d/%d dcwKF %d/%d\n",
                direct.detuneCoarse, roundTripped.detuneCoarse,
                direct.detuneFineSemis, roundTripped.detuneFineSemis,
                direct.dcaKeyFollow, roundTripped.dcaKeyFollow,
                direct.dcaVelocity, roundTripped.dcaVelocity,
                direct.dcwKeyFollow, roundTripped.dcwKeyFollow);
        }
        CHECK (patchesEqual (direct, roundTripped));

        // line1Mod is derived from the Mod/Noise knobs on read-back; the
        // parser keeps those knobs consistent with the raw bits, so the
        // derivation must reproduce the raw modulation word exactly.
        if (direct.line1Mod != roundTripped.line1Mod)
            std::printf ("  line1Mod mismatch: %s raw=%#04x derived=%#04x\n",
                         preset.name, direct.line1Mod, roundTripped.line1Mod);
        CHECK (direct.line1Mod == roundTripped.line1Mod);
    }
}

namespace
{
Patch sustainedTestPatch()
{
    Patch p;
    p.use8StageEnvelopes = true;
    p.useUpd933 = true;
    p.lineSelect = 0;
    p.line1.wave = 0;
    p.vibrato = 0;
    p.modLevel = 0;
    p.noiseLevel = 0;

    p.dcaEnv8.enabled = true;
    p.dcaEnv8.kind = 0;
    p.dcaEnv8.endStep = 2;
    p.dcaEnv8.sustainStep = 1;
    p.dcaEnv8.steps[0].rate = 99;
    p.dcaEnv8.steps[0].level = 99;
    p.dcaEnv8.steps[1].rate = 99;
    p.dcaEnv8.steps[1].level = 80;
    p.dcaEnv8.steps[2].rate = 0;
    p.dcaEnv8.steps[2].level = 0;

    p.dcwEnv8.enabled = true;
    p.dcwEnv8.kind = 1;
    p.dcwEnv8.endStep = 0;
    p.dcwEnv8.sustainStep = -1;
    p.dcwEnv8.steps[0].rate = 99;
    p.dcwEnv8.steps[0].level = 0;

    return p;
}

double renderProcessorBlocks (cz101::CZ101Processor& proc, int blocks)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double sum = 0.0;

    for (int i = 0; i < blocks; ++i)
    {
        buffer.clear();
        midi.clear();
        proc.processBlock (buffer, midi);
        sum += rms (buffer.getReadPointer (0), buffer.getNumSamples());
    }

    return sum;
}

int findProgramNamed (cz101::CZ101Processor& proc, const juce::String& name)
{
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName (i) == name)
            return i;
    return -1;
}
}

TEST_CASE (factory_preset_change_hard_cuts_a_held_voice)
{
    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);
    cz101::Parameters::applyPatch (apvts (proc), sustainedTestPatch());
    proc.keyboard().noteOn (1, 60, 0.9f);

    CHECK (renderProcessorBlocks (proc, 20) > 0.001);
    CHECK (proc.getEngineStatus().heldNotes == 1);

    proc.setCurrentProgram (1);
    const double tail = renderProcessorBlocks (proc, 4);

    CHECK (proc.getEngineStatus().heldNotes == 0);
    CHECK (proc.getEngineStatus().activeVoices == 0);
    CHECK (tail < 1.0e-4);
}

TEST_CASE (user_preset_change_hard_cuts_a_held_voice)
{
    TempPresetDirectory directory;
    cz101::CZ101Processor proc (directory.path);
    proc.prepareToPlay (48000.0, 512);
    juce::String error;

    cz101::Parameters::applyPatch (apvts (proc), sustainedTestPatch());
    CHECK (proc.presets().saveUserPreset ("A Held", "Test", { "Test" }, error));
    auto second = sustainedTestPatch();
    second.line1.wave = 1;
    cz101::Parameters::applyPatch (apvts (proc), second);
    CHECK (proc.presets().saveUserPreset ("B Held", "Test", { "Test" }, error));

    const int first = findProgramNamed (proc, "A Held");
    const int secondIndex = findProgramNamed (proc, "B Held");
    CHECK (first >= 0);
    CHECK (secondIndex >= 0);
    if (first < 0 || secondIndex < 0)
        return;

    proc.setCurrentProgram (first);
    proc.keyboard().noteOn (1, 60, 0.9f);
    CHECK (renderProcessorBlocks (proc, 20) > 0.001);
    CHECK (proc.getEngineStatus().heldNotes == 1);

    proc.setCurrentProgram (secondIndex);
    const double tail = renderProcessorBlocks (proc, 4);

    CHECK (proc.getEngineStatus().heldNotes == 0);
    CHECK (proc.getEngineStatus().activeVoices == 0);
    CHECK (tail < 1.0e-4);
}

TEST_CASE (preset_change_hard_cuts_an_active_release_tail)
{
    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);
    cz101::Parameters::applyPatch (apvts (proc), sustainedTestPatch());
    proc.keyboard().noteOn (1, 60, 0.9f);
    CHECK (renderProcessorBlocks (proc, 20) > 0.001);

    proc.keyboard().allNotesOff (0);
    CHECK (renderProcessorBlocks (proc, 2) > 0.0001);
    CHECK (proc.getEngineStatus().heldNotes == 0);
    CHECK (proc.getEngineStatus().activeVoices > 0);

    proc.setCurrentProgram (1);
    const double tail = renderProcessorBlocks (proc, 4);

    CHECK (proc.getEngineStatus().activeVoices == 0);
    CHECK (tail < 1.0e-4);
}

TEST_CASE (state_restore_hard_cuts_a_held_voice)
{
    cz101::CZ101Processor source;
    cz101::Parameters::applyPatch (apvts (source), sustainedTestPatch());
    juce::MemoryBlock state;
    source.getStateInformation (state);

    cz101::CZ101Processor proc;
    proc.prepareToPlay (48000.0, 512);
    cz101::Parameters::applyPatch (apvts (proc), sustainedTestPatch());
    proc.keyboard().noteOn (1, 60, 0.9f);
    CHECK (renderProcessorBlocks (proc, 20) > 0.001);
    CHECK (proc.getEngineStatus().heldNotes == 1);

    proc.setStateInformation (state.getData(), (int) state.getSize());
    const double tail = renderProcessorBlocks (proc, 4);

    CHECK (proc.getEngineStatus().heldNotes == 0);
    CHECK (proc.getEngineStatus().activeVoices == 0);
    CHECK (tail < 1.0e-4);
}
