#pragma once

#include "dsp/Patch.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace cz101
{
/** Parameter ids. The CZ-101 front panel is a grid of block parameters, each
    stepping through a fixed list of values, so every plugin parameter is a
    discrete 0..N-1 switch with meaningful text ("SAW", "PSU-SAW", "ON"). */
namespace pid
{
enum
{
    // The two oscillator lines (the eight waveforms are built from these)
    line1Wave = 0,      // 0-7: SAW, SQR, PLS, DBL, S/P, RES1, RES2, RES3
    line1Wave2,         // 0-8: --- (off) + 8 waves: second wave / cycle alternation
    line1Window,        // 0-7: ---, RAMP, TRI, 2ND, 1ST, ITRI, ITR2, ITR3
    line2Wave,          // 0-7: same 8 waveforms
    line2Wave2,         // 0-8: --- (off) + 8 waves, same as line1Wave2
    line2Window,        // 0-7: same window functions
    resonance,          // OFF / ON
    oscMode,            // MATH / uPD933

    dcaAttack, dcaDecay, dcaSustain, dcaRelease,
    dcwValue, dcwAttack, dcwDecay, dcwSustain, dcwRelease, dcwKeyFollow, dcwEnd,
    dcaKeyFollow, dcaVelocity,
    vibrato, vibratoRate, vibratoDelay, vibratoWave, pitchEnv, pitchEnvDir, pitchEnvRate,
    modLevel, noiseLevel,
    detunePol, detuneOct, detuneNote, detuneFine,   // hw DETUNE: +/- / OCT 0-3 / NOTE 0-11 / FINE 0-60
    octaveRange,          // -1/0/+1: octave transpose
    lineSelect,           // 0=1, 1=2, 2=1+1', 3=1+2'
    bendRange,            // 0-12 semitones: pitch bend depth (hw BEND RANGE)
    portamentoTime,       // 0-99: glide time (hw PORTAMENTO TIME)
    portamentoOn,         // 0=off, 1=on (hw PORTAMENTO switch / MIDI CC 65)
    chorus, outputLevel,

    numParams
};
} // namespace pid

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

class Parameters
{
public:
    explicit Parameters (juce::AudioProcessor& processor);

    juce::AudioProcessorValueTreeState& state() noexcept { return apvts; }

    Patch readPatch() const { return readPatch (apvts); }
    static Patch readPatch (const juce::AudioProcessorValueTreeState& state);

    void applyPatch (const Patch& patch) { applyPatch (apvts, patch); }
    static void applyPatch (juce::AudioProcessorValueTreeState& state, const Patch& patch);

    /** 8-stage envelope data persistence (stored as ValueTree child nodes,
        not as APVTS parameters — avoids adding 100+ automatable params). */
    static void readEnvelope8 (const juce::AudioProcessorValueTreeState& state, Patch& p);
    static void writeEnvelope8 (juce::AudioProcessorValueTreeState& state, const Patch& p);

    static int getInt (const juce::AudioProcessorValueTreeState& state, int id);

    static juce::String paramId (int id);
    static const char* paramName (int id);
    static int minValue (int id);
    static int maxValue (int id);
    static int defaultValue (int id);
    static juce::String valueText (int id, int value);

private:
    juce::AudioProcessorValueTreeState apvts;
};

inline juce::String idString (int id) { return Parameters::paramId (id); }

} // namespace cz101
