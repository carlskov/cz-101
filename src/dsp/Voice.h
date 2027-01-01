#pragma once

#include "EnvelopeGenerator.h"
#include "EnvelopeGenerator8.h"
#include "Patch.h"
#include "PhaseDistortionOscillator.h"
#include "Upd933Oscillator.h"
#include "WhiteNoise.h"

namespace cz101
{
/** One CZ voice.

    Line 1 is the carrier: a sine phase distorted by the DCW envelope and its
    key-followed DCW value. Line 2 is a second sine read at the same (bent)
    phase - so line 1's distortion shapes it - multiplied by its own level and
    possibly detuned.

    Which of the eight waveforms results depends on the two lines:
      line1 = pulse + line2        -> pulse-sine
      line1 = saw + line2 = saw    -> saw-sine (very bright, the famous one)
      line1 = saw + line2 = square -> square-sine / separate lines
      resonance on                 -> resonant (C-shaped) line from line 1
    Ring modulation multiplies the two lines. Mathematical mode adds noise
    afterwards; uPD933 mode uses it as a pitch-modulation source.
*/
class Voice
{
public:
    void prepare (double newSampleRate) noexcept;
    void setPatch (const Patch& newPatch) noexcept;
    void setPitchBend (float semitones) noexcept { pitchBendSemitones = semitones; }

    /** Start with optional portamento glide from a previous frequency.
        glideFromHz <= 0 means no glide (start at target immediately). */
    void start (int midiNote, float velocity, uint64_t order,
                double glideFromHz = 0.0, double glideTimeSec = 0.0) noexcept;
    void release() noexcept;

    /** Hard cut: silence immediately with no release phase (PANIC button,
        MIDI All Sound Off). Forces every envelope to idle so isActive()
        goes false and the engine stops rendering this voice at once. */
    void kill() noexcept;

    /** Adds one sample to `outMono` and advances the envelopes.
        `vibratoSemitones` is the shared hardware vibrato LFO's current
        pitch offset (the engine owns the single shared LFO, as on the
        hardware where all voices use the same channel LFO). */
    void renderInto (float& outMono, float vibratoSemitones) noexcept;

    bool isActive() const noexcept
    {
        // DCA governs voice lifetime. Each line uses the same path selection
        // as start() and renderInto(), including mixed ADSR/env8 patches.
        const bool line1Active = patch.use8StageEnvelopes && patch.dcaEnv8.enabled
            ? dca8.isActive()
            : dca.getStage() != EnvelopeGenerator::Stage::Idle;
        if (line1Active) return true;

        return patch.use8StageEnvelopes && patch.dcaEnv8Line2.enabled
            && dca8Line2.isActive();
    }

    bool isReleasing() const noexcept
    {
        const bool line1Releasing = patch.use8StageEnvelopes && patch.dcaEnv8.enabled
            ? dca8.isReleasing()
            : dca.isReleasing();
        if (line1Releasing) return true;

        return patch.use8StageEnvelopes && patch.dcaEnv8Line2.enabled
            && dca8Line2.isReleasing();
    }
    bool isHeld() const noexcept { return held; }
    int getNote() const noexcept { return note; }
    uint64_t getStartOrder() const noexcept { return startOrder; }
    float getDcwValue() const noexcept { return lastDcw; }

private:
    PhaseDistortionOscillator osc1;
    PhaseDistortionOscillator osc2;
    Upd933Oscillator upd933Osc1;
    Upd933Oscillator upd933Osc2;

    EnvelopeGenerator dca;
    EnvelopeGenerator dcw;
    EnvelopeGenerator8 dca8;   // 8-stage DCA line 1 (used when patch.use8StageEnvelopes)
    EnvelopeGenerator8 dcw8;   // 8-stage DCW line 1
    EnvelopeGenerator8 dco8;   // 8-stage DCO line 1 (pitch)
    EnvelopeGenerator8 dca8Line2;  // 8-stage DCA line 2
    EnvelopeGenerator8 dcw8Line2;  // 8-stage DCW line 2
    EnvelopeGenerator8 dco8Line2;  // 8-stage DCO line 2 (pitch)
    WhiteNoise noise;

    Patch patch;
    double sampleRate = 48000.0;
    double frequency = 440.0;
    double pitchEnvDuration = 0.0;
    double pitchEnvProgress = 1.0;
    float pitchBendSemitones = 0.0f;

    // Portamento glide state
    double glideStartFreq = 0.0;
    double glideTargetFreq = 0.0;
    double glideDuration = 0.0;
    double glideProgress = 1.0;  // 1.0 = glide complete

    int note = 60;
    uint64_t startOrder = 0;
    float gain = 0.0f;
    float smoothedGain = 0.0f;
    float smoothedGainLine2 = 0.0f;
    float ringLevel = 0.0f;
    float noiseLevel = 0.0f;
    float pmSemitones = 0.0f;   // pitch-modulation offset (chip pm_level)
    int pmCounter = 0;          // 8-sample latch counter for pitch mod
    float line2Ratio = 1.0f;
    float lastDcw = 0.0f;
    bool held = false;
};

} // namespace cz101
