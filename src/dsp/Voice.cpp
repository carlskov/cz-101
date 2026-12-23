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

// Normalize a 0-99 level to 0.0-1.0 for the uPD933 oscillator's volume curve.
float upd933Volume (int level) noexcept
{
    return std::clamp (level / 99.0f, 0.0f, 1.0f);
}
} // namespace

void Voice::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;

    PhaseDistortionOscillator::initialise();
    Upd933Oscillator::initialise();
    osc1.setSmoothing (150.0, sampleRate);
    osc2.setSmoothing (150.0, sampleRate);
    upd933Osc1.setSampleRate (sampleRate);
    upd933Osc2.setSampleRate (sampleRate);

    dca.setSampleRate (sampleRate);
    dcw.setSampleRate (sampleRate);
    // DCW envelope releases toward dcwEnd (target 1.0) instead of snapping
    // back to dcwValue (target 0.0). The timbre keeps evolving on release.
    dcw.setReleaseTarget (1.0f);
    dca8.setSampleRate (sampleRate);
    dcw8.setSampleRate (sampleRate);
    dco8.setSampleRate (sampleRate);
    vibrato.setSampleRate (sampleRate);

    dca.reset();
    dcw.reset();
    dca8.reset();
    dcw8.reset();
    dco8.reset();
    vibrato.reset();
    smoothedGain = 0.0f;
    held = false;
}

void Voice::setPatch (const Patch& newPatch) noexcept
{
    patch = newPatch;
    vibrato.setRate (patch.vibratoRate);
    vibrato.setWave (patch.vibratoWave);
    ringLevel = mixGain (patch.modLevel);
    noiseLevel = mixGain (patch.noiseLevel);

    // Line 2 detune: the CZ detune is a fine tuning control, +/- ~1 semitone.
    line2Ratio = (float) std::pow (2.0, (std::clamp (patch.detune, 0, 99) - 50) / 600.0);

    // Forward 8-stage envelope data to the DSP.
    if (patch.use8StageEnvelopes)
    {
        const auto loadEnv = [] (EnvelopeGenerator8& gen, const Patch::Envelope8Data& data)
        {
            EnvelopeGenerator8::Step steps[8];
            for (int i = 0; i < 8; ++i)
            {
                steps[i].rate  = (float) data.steps[i].rate;
                steps[i].level = (float) data.steps[i].level;
            }
            gen.setSteps (steps, data.endStep, data.sustainStep);
        };

        if (patch.dcaEnv8.enabled) loadEnv (dca8, patch.dcaEnv8);
        if (patch.dcwEnv8.enabled) loadEnv (dcw8, patch.dcwEnv8);
        if (patch.dcoEnv8.enabled) loadEnv (dco8, patch.dcoEnv8);
    }
}

void Voice::start (int midiNote, float velocity, uint64_t order) noexcept
{
    note = std::clamp (midiNote, 0, 127);
    startOrder = order;
    held = true;

    const double randomPhase = (double) ((order * 2654435761ull) % 100000ull) / 100000.0;
    osc1.reset (randomPhase);
    osc2.reset (randomPhase);
    upd933Osc1.reset (randomPhase);
    upd933Osc2.reset (randomPhase);

    frequency = pitchmath::noteToHz (note);

    // Velocity is applied in proportion to the DCA velocity setting (0..3).
    const float vel = std::clamp (velocity, 0.0f, 1.0f);
    const float velDepth = (float) patch.dcaVelocity / 3.0f;
    gain = 1.0f - velDepth + velDepth * vel;

    // DCA KEY FOLLOW (0-9): shortens the envelope as notes rise, 0 = off. The
    // scale is a duration multiplier, so it shrinks as the note rises.
    const double keyScale = std::pow (2.0, (double) (60 - note) / 36.0 * (double) patch.dcaKeyFollow / 9.0);

    if (patch.use8StageEnvelopes && patch.dcaEnv8.enabled)
    {
        dca8.setKeyScaling (keyScale);
        dca8.start();
        if (patch.dcwEnv8.enabled) dcw8.start();
        if (patch.dcoEnv8.enabled) dco8.start();
    }
    else
    {
        dca.setKeyScaling (keyScale);
        dca.setAttackPeakFraction (1.0f);
        dca.start();

        dcw.setKeyScaling (1.0);
        dcw.setAttackPeakFraction (1.0f);
        dcw.start();
    }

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

    if (patch.use8StageEnvelopes)
    {
        if (patch.dcaEnv8.enabled) dca8.release();
        if (patch.dcwEnv8.enabled) dcw8.release();
        if (patch.dcoEnv8.enabled) dco8.release();
    }
    else
    {
        dca.release ((float) patch.dcaRelease);
        dcw.release ((float) patch.dcwRelease);
    }
}

void Voice::renderInto (float& outMono) noexcept
{
    // ---- pitch -----------------------------------------------------------
    float semitones = 0.0f;

    if (patch.vibrato > 0)
        semitones += vibrato.next (patch.vibratoDelay) * (float) patch.vibrato * (0.5f / 99.0f);

    const bool use8Stage = patch.use8StageEnvelopes;

    // ---- DCO pitch envelope -----------------------------------------------
    if (use8Stage && patch.dcoEnv8.enabled)
    {
        // 8-stage DCO: level 0-99 maps to pitch. Hardware: 66 = +1 octave,
        // 66+6n = +n octaves. So semitones = (level - 60) * 2.
        const float dcoLevel = dco8.process() * 99.0f;
        semitones += (dcoLevel - 60.0f) * 2.0f;
    }
    else if (pitchEnvDuration > 0.0 && pitchEnvProgress < 1.0)
    {
        pitchEnvProgress += 1.0 / (pitchEnvDuration * sampleRate);
        const float p = (float) std::min (pitchEnvProgress, 1.0);
        const float level = (1.0f - p) * (1.0f - p);   // fast start, slow tail
        semitones += (patch.pitchEnvDir == 1 ? 1.0f : -1.0f) * level * 24.0f;
    }

    // ---- DCW envelope drives the phase distortion -------------------------
    float amount = 0.0f;

    if (use8Stage && patch.dcwEnv8.enabled)
    {
        // 8-stage DCW: envelope output (0-1) maps directly to DCW amount (0-99).
        // Hardware DCW env LEVEL 99 = selected waveform, 00 = pure sine.
        const float dcwLevel = dcw8.process() * 99.0f;
        amount = pitchmath::dcwForNote ((int) std::lround (dcwLevel), patch.dcwKeyFollow, note);
    }
    else
    {
        const float dcwEnv = dcw.process ((float) patch.dcwAttack, (float) patch.dcwDecay,
                                           (float) patch.dcwSustain, (float) patch.dcwRelease);
        // Both ends of the envelope use the same key-follow curve.
        const float startDcw = pitchmath::dcwForNote (patch.dcwValue, patch.dcwKeyFollow, note);
        const float endDcw   = pitchmath::dcwForNote (patch.dcwEnd,   patch.dcwKeyFollow, note);
        amount = startDcw + (endDcw - startDcw) * dcwEnv;
    }

    lastDcw = amount;

    const double freq = frequency * std::pow (2.0, (double) semitones / 12.0);
    const double freq2 = freq * (double) line2Ratio;

    float l1 = 0.0f, l2 = 0.0f;
    float out = 0.0f;

    if (patch.useUpd933)
    {
        // ---- uPD933 chip-accurate path -----------------------------------
        // Each line is an independent uPD933 voice with its own waveform,
        // window function, and volume. DCW amount is shared (from the DCW env).
        const float dcwNormalized = std::clamp (amount / 99.0f, 0.0f, 1.0f);
        const float vol1 = upd933Volume (patch.line1.level);
        const float vol2 = upd933Volume (patch.line2.level);
        const int w1 = std::clamp (patch.line1.wave, 0, 7);
        const int w2 = std::clamp (patch.line2.wave, 0, 7);
        const int win1 = std::clamp (patch.line1.window, 0, 7);
        const int win2 = std::clamp (patch.line2.window, 0, 7);

        l1 = upd933Osc1.process (freq, w1, w1, win1, dcwNormalized, vol1);
        l2 = upd933Osc2.process (freq2, w2, w2, win2, dcwNormalized, vol2);

        out = l1 + l2;
    }
    else
    {
        // ---- mathematical approximation (phi^(1+4c^2)) ---------------------
        using W = PhaseDistortionOscillator::Wave;
        const auto wave1 = static_cast<W> (std::clamp (patch.line1.wave, 0, 2));
        const float gain1 = lineGain (patch.line1.level);
        const float gain2 = lineGain (patch.line2.level);

        // Line 1 (the carrier) uses the DCW envelope; line 2 is read at line 1's
        // already-bent phase so the timbre is consistent, with its own level.
        osc2.setAmount (amount);
        l1 = osc1.process (freq, amount, wave1, gain1, sampleRate);
        l2 = osc2.processAtCarrierPhase (gain2, freq2, sampleRate);

        const float resonanceScale = patch.resonance ? 1.4f : 1.0f;
        out = resonanceScale * (PhaseDistortionOscillator::waveGain (wave1) * l1 + l2);
    }

    // ---- ring modulation and noise (shared by both paths) -------------------

    if (ringLevel > 0.0f)
        out += 2.0f * ringLevel * l1 * l2;

    if (noiseLevel > 0.0f)
        out += 0.3f * noiseLevel * noise.next();

    // ---- DCA -------------------------------------------------------------
    float dcaEnv = 0.0f;

    if (use8Stage && patch.dcaEnv8.enabled)
        dcaEnv = dca8.process();
    else
        dcaEnv = dca.process ((float) patch.dcaAttack, (float) patch.dcaDecay,
                              (float) patch.dcaSustain, (float) patch.dcaRelease);

    smoothedGain += 0.005f * (dcaEnv - smoothedGain);

    outMono += out * smoothedGain * gain;
}

} // namespace cz101
