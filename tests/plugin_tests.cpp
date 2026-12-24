#include "Test.h"

#include "Parameters.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "SysexParser.h"
#include "SysexWriter.h"
#include "FactorySysexData.h"
#include "dsp/Voice.h"
#include "ui/Controls.h"
#include "ui/LegendButton.h"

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
    { cz101::pid::outputLevel,  0, 100, 80, "ext: hw volume is a physical knob, not patch data" },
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

/** Lets the message loop deliver everything already posted to it. */
void pumpMessageLoop (int milliseconds = 5)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (milliseconds);
}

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

TEST_CASE (every_strip_slider_sets_its_parameter_across_the_range)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    if (fx.editor == nullptr)
        return;

    const auto strips = findAll<cz101::ParameterStrip> (*fx.editor);
    CHECK (strips.size() == 39);   // 15 tone + 6 envelope + 18 mod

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
