#include "PluginProcessor.h"

#include "ui/LookAndFeel.h"

namespace cz101
{
CZ101Processor::CZ101Processor (juce::File userPresetDirectory)
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parametersState (*this),
      apvts (parametersState.state()),
      presetManager (apvts, userPresetDirectory),
      patchSnapshot (Patch {})
{
    engine.setPatch (Parameters::readPatch (apvts));
    patchSnapshot.store (Parameters::readPatch (apvts));

    // Listen for ADSR envelope param changes to auto-disable 8-stage mode.
    for (const char* id : { "dca_attack", "dca_decay", "dca_sustain", "dca_release",
                            "dcw_value", "dcw_attack", "dcw_decay", "dcw_sustain",
                            "dcw_release", "dcw_end",
                            "pitch_env", "pitch_env_dir", "pitch_env_rate" })
        apvts.addParameterListener (id, this);

    // Start on the first factory program.
    presetManager.loadProgram (0);
}

CZ101Processor::~CZ101Processor()
{
    for (const char* id : { "dca_attack", "dca_decay", "dca_sustain", "dca_release",
                            "dcw_value", "dcw_attack", "dcw_decay", "dcw_sustain",
                            "dcw_release", "dcw_end",
                            "pitch_env", "pitch_env_dir", "pitch_env_rate" })
        apvts.removeParameterListener (id, this);
}

void CZ101Processor::setEnvelopeMode (bool use8Stage)
{
    auto env8 = apvts.state.getChildWithName ("env8");

    if (! env8.isValid())
    {
        Patch patch = Parameters::readPatch (apvts);
        patch.use8StageEnvelopes = use8Stage;
        Parameters::writeEnvelope8 (apvts, patch);
        env8 = apvts.state.getChildWithName ("env8");
    }

    if (! env8.isValid())
        return;

    env8.setProperty ("use8Stage", use8Stage, nullptr);

    // An explicit return to hardware mode restores all six envelopes. The
    // older per-target ADSR override remains available to legacy sessions and
    // host automation, but must not make the toggle appear broken.
    if (use8Stage)
    {
        for (const char* name : { "dca", "dcw", "dco", "dca2", "dcw2", "dco2" })
        {
            auto node = env8.getChildWithName (name);
            if (node.isValid())
                node.setProperty ("enabled", true, nullptr);
        }
    }
}

bool CZ101Processor::is8StageEnvelopeMode() const
{
    const auto env8 = apvts.state.getChildWithName ("env8");
    return env8.isValid() && (bool) env8.getProperty ("use8Stage", false);
}

void CZ101Processor::parameterChanged (const juce::String& parameterID, float newValue)
{
    // Skip if we're in the middle of a preset load (applyPatch sets ADSR
    // approximation values programmatically — those shouldn't disable env8).
    if ((bool) apvts.state.getProperty ("isLoadingPreset", false))
        return;

    // Map the changed parameter to the envelope it belongs to. When the user
    // tweaks an ADSR envelope param while 8-stage mode is active, disable the
    // corresponding 8-stage envelope so the ADSR path takes over.
    enum class EnvTarget { none, dca, dcw, dco };
    EnvTarget target = EnvTarget::none;

    if (parameterID == "dca_attack" || parameterID == "dca_decay"
        || parameterID == "dca_sustain" || parameterID == "dca_release")
        target = EnvTarget::dca;
    else if (parameterID == "dcw_value" || parameterID == "dcw_attack"
             || parameterID == "dcw_decay" || parameterID == "dcw_sustain"
             || parameterID == "dcw_release" || parameterID == "dcw_end")
        target = EnvTarget::dcw;
    else if (parameterID == "pitch_env" || parameterID == "pitch_env_dir"
             || parameterID == "pitch_env_rate")
        target = EnvTarget::dco;

    if (target == EnvTarget::none)
        return;

    auto env8 = apvts.state.getChildWithName ("env8");
    if (! env8.isValid())
        return;

    if (! (bool) env8.getProperty ("use8Stage", false))
        return;

    const char* nodeName = target == EnvTarget::dca ? "dca"
                         : target == EnvTarget::dcw ? "dcw"
                         : "dco";

    auto node = env8.getChildWithName (nodeName);
    if (node.isValid() && (bool) node.getProperty ("enabled", false))
    {
        node.setProperty ("enabled", false, nullptr);
        DBG ("Auto-disabled 8-stage " << nodeName << " envelope (user tweaked "
             << parameterID << ")");
    }
}

void CZ101Processor::panic()
{
    // Flag the audio thread (it owns the engine); clearing the keyboard
    // state here is safe — MidiKeyboardState has its own lock.
    panicRequested.store (true, std::memory_order_release);
    keyboardState.allNotesOff (0);
}

void CZ101Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
    engine.prepare (sampleRate);
}

bool CZ101Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Stereo only (the chorus needs both sides), like the CZ's own outputs.
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo();
}

void CZ101Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    // PANIC: hard-cut voices before this block renders (set from the
    // message thread by the PANIC button).
    if (panicRequested.exchange (false, std::memory_order_acq_rel))
        engine.panic();

    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    // One patch snapshot per block: no per-sample parameter reads.
    const Patch patch = Parameters::readPatch (apvts);
    engine.setPatch (patch);
    patchSnapshot.store (patch, std::memory_order_relaxed);

    engine.setMasterLevel ((float) Parameters::getInt (apvts, pid::outputLevel) / 100.0f);
    engine.setChorusAmount ((float) Parameters::getInt (apvts, pid::chorus) / 99.0f);

    // Portamento settings (hardware PORTAMENTO TIME + on/off)
    const bool portaOn = Parameters::getInt (apvts, pid::portamentoOn) != 0;
    const int portaTime = Parameters::getInt (apvts, pid::portamentoTime);
    // Map 0-99 to 0-2 seconds (exponential curve, matching hardware feel)
    const double portaSeconds = portaTime <= 0 ? 0.0
        : 0.02 * std::pow (100.0, (double) portaTime / 99.0);
    engine.setPortamento (portaOn, portaSeconds);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;

    auto midiIterator = midi.begin();
    const auto midiEnd = midi.end();

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        // Sample-accurate MIDI: apply every message due at this sample.
        for (; midiIterator != midiEnd; ++midiIterator)
        {
            const auto message = (*midiIterator).getMessage();

            if ((*midiIterator).samplePosition > i)
                break;

            if (message.isNoteOn())
                engine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
            else if (message.isNoteOff())
                engine.noteOff (message.getNoteNumber());
            else if (message.isPitchWheel())
            {
                // MIDI pitch bend: 14-bit value, center at 8192.
                // Map to semitones using the bend range parameter.
                const int bendValue = message.getPitchWheelValue();  // 0..16383
                const float normalized = ((float) bendValue - 8192.0f) / 8192.0f;  // -1..+1
                const int bendRange = Parameters::getInt (apvts, pid::bendRange);
                pitchBendSemitones = normalized * (float) bendRange;
                engine.setPitchBend (pitchBendSemitones);
            }
            else if (message.isAllSoundOff())
                engine.panic();          // CC 120: mute immediately
            else if (message.isAllNotesOff())
                engine.allNotesOff();    // CC 123: release all notes
        }

        float l = 0.0f;
        float r = 0.0f;
        engine.renderSample (l, r);
        left[i] = l;
        right[i] = r;
        scopeFifo.push (0.5f * (l + r));
    }
}

juce::AudioProcessorEditor* CZ101Processor::createEditor()
{
    return makeEditor (*this);
}

void CZ101Processor::setCurrentProgram (int index)
{
    // A program load replaces the patch; it is not a live panel edit. Cut the
    // old voices so held notes and release tails cannot inherit the new patch.
    panic();
    presetManager.loadProgram (index);
}

const juce::String CZ101Processor::getProgramName (int index)
{
    return presetManager.getProgramName (index);
}

void CZ101Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CZ101Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            // Session/host preset restoration is also a wholesale patch load.
            panic();

            // Guard: replaceState changes all parameter values at once,
            // which would trigger parameterChanged and auto-disable env8.
            // Set the guard on the incoming state so it survives the replace.
            auto newState = juce::ValueTree::fromXml (*xml);
            newState.setProperty ("isLoadingPreset", true, nullptr);
            apvts.replaceState (newState);

            // Parameter setter for the migrations below (the isLoadingPreset
            // guard is active, so no env8 auto-disable is triggered).
            const auto setParam = [this] (const char* id, int value)
            {
                if (auto* param = apvts.getParameter (id))
                    param->setValueNotifyingHost (param->convertTo0to1 ((float) value));
            };

            // One-time migration for sessions saved before the detune split:
            // the old build kept a single 0-99 "detune" knob plus derived
            // values as state properties. Move them into the hardware
            // polarity/OCT/NOTE/FINE parameters, then drop the legacy keys.
            if (apvts.state.hasProperty ("detuneCoarse") || apvts.state.hasProperty ("detune"))
            {
                const int coarse = (int) apvts.state.getProperty ("detuneCoarse", 0);
                const bool exact = (bool) apvts.state.getProperty ("detuneFineExact", false);
                const double fineSemis = exact ? (double) apvts.state.getProperty ("detuneFineSemis", 0.0)
                    : ((double) (int) apvts.state.getProperty ("detune", 50) - 50.0) / 50.0;
                const double totalSemis = (double) coarse + fineSemis;
                const bool negative = totalSemis < 0.0;
                const double absTotal = std::abs (totalSemis);
                const double floorAbs = std::floor (absTotal);
                const int notes = std::min (47, (int) floorAbs);
                const int serialised = juce::jlimit (0, 63, (int) std::lround ((absTotal - floorAbs) * 64.0));
                int fine = serialised;
                if (serialised > 15) --fine;
                if (serialised > 31) --fine;
                if (serialised > 47) --fine;
                setParam ("detune_pol", negative ? 1 : 0);
                setParam ("detune_oct", std::min (3, notes / 12));
                setParam ("detune_note", notes % 12);
                setParam ("detune_fine", juce::jlimit (0, 60, fine));
                apvts.state.removeProperty ("detuneCoarse", nullptr);
                apvts.state.removeProperty ("detuneFineSemis", nullptr);
                apvts.state.removeProperty ("detuneFineExact", nullptr);
                apvts.state.removeProperty ("detune", nullptr);
            }

            // Pitch-env remap: sessions saved before pitchEnvRate existed
            // stored the sweep SPEED in "pitch_env" with a fixed +/-24 st
            // depth. Move speed -> pitch_env_rate and depth -> level 72
            // (+24 st in hardware coarse units) to preserve the sound.
            if (apvts.state.hasProperty ("pitch_env") && ! apvts.state.hasProperty ("pitch_env_rate"))
            {
                const int oldSpeed = juce::jlimit (0, 99, (int) apvts.state.getProperty ("pitch_env", 0));
                setParam ("pitch_env_rate", oldSpeed);
                setParam ("pitch_env", oldSpeed > 0 ? 72 : 0);
            }

            // Wave2 alternation moved from legacy state properties to the
            // line1_wave2/line2_wave2 choice params ("---" + 8 waves).
            if (apvts.state.hasProperty ("line1Wave2Present") || apvts.state.hasProperty ("line2Wave2Present"))
            {
                const int w1 = (int) apvts.state.getProperty ("line1Wave2", 0);
                const bool p1 = (bool) apvts.state.getProperty ("line1Wave2Present", false);
                const int w2 = (int) apvts.state.getProperty ("line2Wave2", 0);
                const bool p2 = (bool) apvts.state.getProperty ("line2Wave2Present", false);
                setParam ("line1_wave2", p1 ? w1 + 1 : 0);
                setParam ("line2_wave2", p2 ? w2 + 1 : 0);
                apvts.state.removeProperty ("line1Wave2", nullptr);
                apvts.state.removeProperty ("line1Wave2Present", nullptr);
                apvts.state.removeProperty ("line2Wave2", nullptr);
                apvts.state.removeProperty ("line2Wave2Present", nullptr);
            }

            apvts.state.removeProperty ("isLoadingPreset", nullptr);
            // The state already contains the sound; only restore the selector
            // identity, without loading the preset a second time.
            presetManager.syncCurrentProgramFromState();
        }
}

} // namespace cz101

//==============================================================================
// JUCE factory glue for the plugin formats.
#ifndef CZ101_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new cz101::CZ101Processor();
}
#endif
