#pragma once

#include "Parameters.h"
#include "PresetManager.h"
#include "dsp/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace cz101
{
/** Lock-free ring of output samples feeding the editor's scope. */
struct ScopeFifo
{
    static constexpr int size = 1024;
    std::array<float, size> samples {};
    std::atomic<int> writePos { 0 };

    void push (float value) noexcept
    {
        const int pos = writePos.load (std::memory_order_relaxed);
        samples[(size_t) pos] = value;
        writePos.store ((pos + 1) & (size - 1), std::memory_order_relaxed);
    }
};

class CZ101Processor final : public juce::AudioProcessor,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit CZ101Processor (juce::File userPresetDirectory = {});
    ~CZ101Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CZ101"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return presetManager.getProgramCount(); }
    int getCurrentProgram() override { return presetManager.getCurrentIndex(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts; }
    PresetManager& presets() noexcept { return presetManager; }
    ScopeFifo& scope() noexcept { return scopeFifo; }
    const ScopeFifo& scope() const noexcept { return scopeFifo; }
    juce::MidiKeyboardState& keyboard() noexcept { return keyboardState; }

    /** Hard-cut all sound (PANIC button). Safe to call from the message
        thread: the audio thread performs the cut at the top of the next
        block. Also releases all keys in the keyboard state. */
    void panic();

    /** Select the native Rate/Level envelopes or the legacy ADSR fallback.
        The setting is stored in the existing env8 state tree. Selecting
        8-stage re-enables all six stored hardware envelopes; selecting ADSR
        leaves their data intact so switching back is non-destructive. */
    void setEnvelopeMode (bool use8Stage);
    bool is8StageEnvelopeMode() const;

    SynthEngine::Status getEngineStatus() const noexcept { return engine.getStatus(); }
    Patch getCurrentPatch() const noexcept { return patchSnapshot.load (std::memory_order_relaxed); }

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    Parameters parametersState;
    juce::AudioProcessorValueTreeState& apvts;
    PresetManager presetManager;

    SynthEngine engine;
    std::atomic<Patch> patchSnapshot;
    ScopeFifo scopeFifo;
    juce::MidiKeyboardState keyboardState;
    std::atomic<bool> panicRequested { false };   // message thread -> audio thread
    float pitchBendSemitones = 0.0f;  // Current pitch bend offset in semitones

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CZ101Processor)
};

/** Implemented in PluginEditor.cpp, so the shared code does not need the UI. */
juce::AudioProcessorEditor* makeEditor (CZ101Processor&);

} // namespace cz101
