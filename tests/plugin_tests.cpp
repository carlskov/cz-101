#include "Test.h"

#include "Parameters.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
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

/** Invokes a button's action synchronously. (triggerClick posts a command
    message to the message loop — see pumpMessageLoop.) */
void clickSync (juce::Button* button)
{
    if (button != nullptr && button->onClick)
        button->onClick();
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

TEST_CASE (every_parameter_strip_steps_its_parameter_and_clamps)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    if (fx.editor == nullptr)
        return;

    const auto strips = findAll<cz101::ParameterStrip> (*fx.editor);
    CHECK (strips.size() == 24);   // 12 tone + 6 envelope + 6 mod

    int stripsFullyChecked = 0;

    for (auto* strip : strips)
    {
        auto* up   = findButton (*strip, "+");
        auto* down = findButton (*strip, "-");
        CHECK (up != nullptr);
        CHECK (down != nullptr);

        if (up == nullptr || down == nullptr)
            continue;

        const int id = strip->getParameterId();
        auto* param = fx.processor.parameters().getParameter (cz101::Parameters::paramId (id));
        CHECK (param != nullptr);

        if (param == nullptr)
            continue;

        const int min = cz101::Parameters::minValue (id);
        const int max = cz101::Parameters::maxValue (id);
        const auto read = [&] { return cz101::Parameters::getInt (fx.processor.parameters(), id); };

        // From the bottom end: + steps up, - is clamped.
        param->setValueNotifyingHost (param->convertTo0to1 ((float) min));
        clickSync (up);
        CHECK (read() == min + 1);
        clickSync (down);
        CHECK (read() == min);
        clickSync (down);
        CHECK (read() == min);

        // From the top end: - steps down, + is clamped.
        param->setValueNotifyingHost (param->convertTo0to1 ((float) max));
        clickSync (down);
        CHECK (read() == max - 1);
        clickSync (up);
        CHECK (read() == max);
        clickSync (up);
        CHECK (read() == max);

        // Every step in between moves by exactly one.
        for (int v = min + 1; v < max; ++v)
        {
            param->setValueNotifyingHost (param->convertTo0to1 ((float) (v - 1)));
            clickSync (up);
            CHECK (read() == v);
        }

        ++stripsFullyChecked;
    }

    CHECK (stripsFullyChecked == 24);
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

    // PANIC releases everything that is sounding.
    fx.processor.keyboard().noteOn (1, 48, 0.9f);
    fx.processor.keyboard().noteOn (1, 60, 0.9f);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    buffer.clear();
    midi.clear();
    fx.processor.processBlock (buffer, midi);
    CHECK (fx.processor.getEngineStatus().heldNotes > 0);

    panic->triggerClick();
    pumpMessageLoop();
    buffer.clear();
    midi.clear();
    fx.processor.processBlock (buffer, midi);
    CHECK (fx.processor.getEngineStatus().heldNotes == 0);
}

TEST_CASE (strip_button_clicks_deliver_through_the_message_loop)
{
    EditorFixture fx;
    CHECK (fx.editor != nullptr);

    // The exhaustive stepping uses the handlers directly; this test proves the
    // real posted-command path (triggerClick -> message loop -> onClick) also
    // works, once for every strip.
    const auto strips = findAll<cz101::ParameterStrip> (*fx.editor);
    CHECK (strips.size() == 24);

    int clicksDelivered = 0;

    for (auto* strip : strips)
    {
        const int id = strip->getParameterId();
        const int before = cz101::Parameters::getInt (fx.processor.parameters(), id);
        const int max = cz101::Parameters::maxValue (id);
        const int target = before < max ? before + 1 : before - 1;

        auto* button = findButton (*strip, before < max ? "+" : "-");
        CHECK (button != nullptr);

        if (button == nullptr)
            continue;

        button->triggerClick();
        pumpMessageLoop();
        CHECK (cz101::Parameters::getInt (fx.processor.parameters(), id) == target);
        ++clicksDelivered;
    }

    CHECK (clicksDelivered == 24);
}
