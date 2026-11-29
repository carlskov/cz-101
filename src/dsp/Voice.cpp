#include "Voice.h"

namespace cz101
{
namespace
{
// Wave level: squared like the hardware's level controls, with a floor so a
// line is never fully muted (the resonant shapes need a low level, not zero).
float lineGain (int level) noexcept
{
    const float t = std::clamp (level / 99.0f, 0.0f, 1.0f);
    return 0.2f + 0.8f * t * t;
}

float mixGain (int level) noexcept
{
    return level <= 0 ? 0.0f : std::pow (std::clamp (level, 0, 99) / 99.0f, 1.5f);
}

float keyFollowOffset (int follow, int note) noexcept
{
    return (float) follow * (float) (note - 60) / 60.0f;
}
} // namespace

void Voice::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;

    PhaseDistortionOscillator::initialise();
    osc1.setSmoothing (150.0, sampleRate);
    osc2.setSmoothing (150.0, sampleRate);

    dca.setSampleRate (sampleRate);
    dcw.setSampleRate (sampleRate);
    vibrato.setSampleRate (sampleRate);

    dca.reset();
    dcw.reset();
    vibrato.reset();
    smoothedGain = 0.0f;
    held = false;
}

void Voice::setPatch (const Patch& newPatch) noexcept
{
    patch = newPatch;
    vibrato.setRate (patch.vibrato);
    vibrato.setWave (patch.vibratoWave == 1);
    ringLevel = mixGain (patch.modLevel);
    noiseLevel = mixGain (patch.noiseLevel);

    // Line 2 detune: the CZ detune is a fine tuning control, +/- ~1 semitone.
    line2Ratio = (float) std::pow (2.0, (std::clamp (patch.detune, 0, 99) - 50) / 600.0);
}

void Voice::start (int midiNote, float velocity, uint64_t order) noexcept
{
    note = std::clamp (midiNote, 0, 127);
    startOrder = order;
    held = true;

    const double randomPhase = (double) ((order * 2654435761ull) % 100000ull) / 100000.0;
    osc1.reset (randomPhase);
    osc2.reset (randomPhase);

    frequency = pitchmath::noteToHz (note);

    // Velocity is applied in proportion to the DCA velocity setting (0..3).
    const float vel = std::clamp (velocity, 0.0f, 1.0f);
    const float velDepth = (float) patch.dcaVelocity / 3.0f;
    gain = 1.0f - velDepth + velDepth * vel;

    // DCA key follow: shifts the level with the note (negative = quieter up top).
    gain *= std::clamp (1.0f + keyFollowOffset (patch.dcaKeyFollow, note) * 0.6f, 0.1f, 1.0f);

    // Higher notes decay a little faster, as on the instrument (the scale is
    // a duration multiplier, so it shrinks as the note rises).
    dca.setKeyScaling (std::pow (2.0, (double) (60 - note) / 36.0));
    dca.setAttackPeakFraction (1.0f);
    dca.start();

    dcw.setKeyScaling (1.0);
    dcw.setAttackPeakFraction (1.0f);
    dcw.start();

    const float startDcw = pitchmath::dcwForNote (patch.dcwValue, patch.dcwKeyFollow, note);
    osc1.primeAmount (startDcw);
    osc2.primeAmount (0.0f);
    lastDcw = startDcw;

    vibrato.noteOn();

    pitchEnvProgress = 0.0;
    pitchEnvDuration = patch.pitchEnv > 0
                        ? EnvelopeGenerator::secondsForTime ((float) patch.pitchEnv, 0.004, 1.2)
                        : 0.0;

    smoothedGain = 0.0f;
}

void Voice::release() noexcept
{
    held = false;
    dca.release ((float) patch.dcaRelease);
    dcw.release ((float) patch.dcwRelease);
}

void Voice::renderInto (float& outMono) noexcept
{
    // ---- pitch -----------------------------------------------------------
    float semitones = 0.0f;

    if (patch.vibrato > 0)
        semitones += vibrato.next (patch.vibratoDelay) * (float) patch.vibrato * (0.5f / 99.0f);

    if (pitchEnvDuration > 0.0 && pitchEnvProgress < 1.0)
    {
        pitchEnvProgress += 1.0 / (pitchEnvDuration * sampleRate);
        const float p = (float) std::min (pitchEnvProgress, 1.0);
        const float level = (1.0f - p) * (1.0f - p);   // fast start, slow tail
        semitones += (patch.pitchEnvDir == 1 ? 1.0f : -1.0f) * level * 24.0f;
    }

    // ---- DCW envelope drives the phase distortion -------------------------
    const float dcwEnv = dcw.process ((float) patch.dcwAttack, (float) patch.dcwDecay, (float) patch.dcwSustain);
    const float startDcw = pitchmath::dcwForNote (patch.dcwValue, patch.dcwKeyFollow, note);
    const float endDcw = std::clamp ((float) patch.dcwEnd + keyFollowOffset (patch.dcwKeyFollow, note) * 20.0f,
                                     0.0f, 99.0f);
    const float amount = startDcw + (endDcw - startDcw) * dcwEnv;
    lastDcw = amount;

    const double freq = frequency * std::pow (2.0, (double) semitones / 12.0);
    const double freq2 = freq * (double) line2Ratio;

    using W = PhaseDistortionOscillator::Wave;
    const auto wave1 = static_cast<W> (std::clamp (patch.line1.wave, 0, 2));
    const float gain1 = lineGain (patch.line1.level);
    const float gain2 = lineGain (patch.line2.level);

    // Line 1 (the carrier) uses the DCW envelope; line 2 is read at line 1's
    // already-bent phase so the timbre is consistent, with its own level.
    osc2.setAmount (amount);
    const float l1 = osc1.process (freq, amount, wave1, gain1, sampleRate);
    const float l2 = osc2.processAtCarrierPhase (gain2, freq2, sampleRate);

    // ---- sum the lines, then ring modulation and noise -------------------
    const float resonanceScale = patch.resonance ? 1.4f : 1.0f;
    float out = resonanceScale * (PhaseDistortionOscillator::waveGain (wave1) * l1 + l2);

    if (ringLevel > 0.0f)
        out += 2.0f * ringLevel * l1 * l2;

    if (noiseLevel > 0.0f)
        out += 0.3f * noiseLevel * noise.next();

    // ---- DCA -------------------------------------------------------------
    const float dcaEnv = dca.process ((float) patch.dcaAttack, (float) patch.dcaDecay, (float) patch.dcaSustain);
    smoothedGain += 0.005f * (dcaEnv - smoothedGain);

    outMono += out * smoothedGain * gain;
}

} // namespace cz101
