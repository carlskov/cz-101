#include "PluginProcessor.h"

#include "ui/LookAndFeel.h"

namespace cz101
{
CZ101Processor::CZ101Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parametersState (*this),
      apvts (parametersState.state()),
      presetManager (apvts),
      patchSnapshot (Patch {})
{
    engine.setPatch (Parameters::readPatch (apvts));
    patchSnapshot.store (Parameters::readPatch (apvts));

    // Start on the first factory program.
    presetManager.loadProgram (0);
}

void CZ101Processor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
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
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    // One patch snapshot per block: no per-sample parameter reads.
    const Patch patch = Parameters::readPatch (apvts);
    engine.setPatch (patch);
    patchSnapshot.store (patch, std::memory_order_relaxed);

    engine.setMasterLevel ((float) Parameters::getInt (apvts, pid::outputLevel) / 100.0f);
    engine.setChorusAmount ((float) Parameters::getInt (apvts, pid::chorus) / 99.0f);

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
            else if (message.isAllNotesOff() || message.isAllSoundOff())
                engine.allNotesOff();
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
    presetManager.loadProgram (index);
}

const juce::String CZ101Processor::getProgramName (int index)
{
    const auto& programs = PresetManager::factoryPrograms();

    if (programs.empty())
        return {};

    return programs[(size_t) juce::jlimit (0, (int) programs.size() - 1, index)].name;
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
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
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
