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
    dca8Line2.setSampleRate (sampleRate);
    dcw8Line2.setSampleRate (sampleRate);
    dco8Line2.setSampleRate (sampleRate);
    vibrato.setSampleRate (sampleRate);

    dca.reset();
    dcw.reset();
    dca8.reset();
    dcw8.reset();
    dco8.reset();
    dca8Line2.reset();
    dcw8Line2.reset();
    dco8Line2.reset();
    vibrato.reset();
    smoothedGain = 0.0f;
    smoothedGainLine2 = 0.0f;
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
        if (patch.dcaEnv8Line2.enabled) loadEnv (dca8Line2, patch.dcaEnv8Line2);
        if (patch.dcwEnv8Line2.enabled) loadEnv (dcw8Line2, patch.dcwEnv8Line2);
        if (patch.dcoEnv8Line2.enabled) loadEnv (dco8Line2, patch.dcoEnv8Line2);
    }
}

void Voice::start (int midiNote, float velocity, uint64_t order,
                   double glideFromHz, double glideTimeSec) noexcept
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

    // Portamento glide setup
    if (glideFromHz > 0.0 && glideTimeSec > 0.0)
    {
        glideStartFreq = glideFromHz;
        glideTargetFreq = frequency;
        glideDuration = glideTimeSec;
        glideProgress = 0.0;
        frequency = glideStartFreq;  // Start at glide source
    }
    else
    {
        glideProgress = 1.0;  // No glide
    }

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

        // Line 2 envelopes (independent from line 1 on hardware).
        if (patch.dcaEnv8Line2.enabled)
        {
            dca8Line2.setKeyScaling (keyScale);
            dca8Line2.start();
        }
        if (patch.dcwEnv8Line2.enabled) dcw8Line2.start();
        if (patch.dcoEnv8Line2.enabled) dco8Line2.start();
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
    smoothedGainLine2 = 0.0f;
}

void Voice::release() noexcept
{
    held = false;

    if (patch.use8StageEnvelopes)
    {
        if (patch.dcaEnv8.enabled) dca8.release();
        if (patch.dcwEnv8.enabled) dcw8.release();
        if (patch.dcoEnv8.enabled) dco8.release();
        if (patch.dcaEnv8Line2.enabled) dca8Line2.release();
        if (patch.dcwEnv8Line2.enabled) dcw8Line2.release();
        if (patch.dcoEnv8Line2.enabled) dco8Line2.release();
    }
    else
    {
        dca.release ((float) patch.dcaRelease);
        dcw.release ((float) patch.dcwRelease);
    }
}

void Voice::renderInto (float& outMono) noexcept
{
    const bool use8Stage = patch.use8StageEnvelopes;

    // ---- Shared vibrato ---------------------------------------------------
    float vibratoSemitones = 0.0f;
    if (patch.vibrato > 0)
        vibratoSemitones = vibrato.next (patch.vibratoDelay) * (float) patch.vibrato * (0.5f / 99.0f);

    // ---- Line 1: DCO pitch envelope ---------------------------------------
    float semitones1 = vibratoSemitones;

    if (use8Stage && patch.dcoEnv8.enabled)
    {
        // DCO envelope level 0.0-1.0 maps to 0..+12 semitones pitch deviation.
        // Hardware: level 0 = base pitch, higher levels = upward pitch sweep.
        const float dcoLevel = dco8.process();
        semitones1 += dcoLevel * 12.0f;
    }
    else if (pitchEnvDuration > 0.0 && pitchEnvProgress < 1.0)
    {
        pitchEnvProgress += 1.0 / (pitchEnvDuration * sampleRate);
        const float p = (float) std::min (pitchEnvProgress, 1.0);
        const float level = (1.0f - p) * (1.0f - p);
        semitones1 += (patch.pitchEnvDir == 1 ? 1.0f : -1.0f) * level * 24.0f;
    }

    // ---- Line 2: DCO pitch envelope (independent) --------------------------
    float semitones2 = vibratoSemitones;

    if (use8Stage && patch.dcoEnv8Line2.enabled)
    {
        const float dcoLevel = dco8Line2.process();
        semitones2 += dcoLevel * 12.0f;
    }
    else
    {
        // ADSR fallback: line 2 shares line 1's pitch env (no separate UI).
        semitones2 = semitones1;
    }

    // ---- Line 1: DCW envelope ---------------------------------------------
    float amount1 = 0.0f;

    if (use8Stage && patch.dcwEnv8.enabled)
    {
        const float dcwLevel = dcw8.process() * 99.0f;
        amount1 = pitchmath::dcwForNote ((int) std::lround (dcwLevel), patch.dcwKeyFollow, note);
    }
    else
    {
        const float dcwEnv = dcw.process ((float) patch.dcwAttack, (float) patch.dcwDecay,
                                           (float) patch.dcwSustain, (float) patch.dcwRelease);
        const float startDcw = pitchmath::dcwForNote (patch.dcwValue, patch.dcwKeyFollow, note);
        const float endDcw   = pitchmath::dcwForNote (patch.dcwEnd,   patch.dcwKeyFollow, note);
        amount1 = startDcw + (endDcw - startDcw) * dcwEnv;
    }

    // ---- Line 2: DCW envelope (independent in 8-stage mode) ----------------
    float amount2 = 0.0f;

    if (use8Stage && patch.dcwEnv8Line2.enabled)
    {
        const float dcwLevel = dcw8Line2.process() * 99.0f;
        amount2 = pitchmath::dcwForNote ((int) std::lround (dcwLevel), patch.dcwKeyFollow, note);
    }
    else
    {
        // ADSR fallback or line 2 env8 disabled: share line 1's DCW.
        amount2 = amount1;
    }

    lastDcw = amount1;

    // Portamento glide: interpolate frequency from start to target.
    double currentFreq = frequency;
    if (glideProgress < 1.0)
    {
        glideProgress += 1.0 / (glideDuration * sampleRate);
        const double p = std::min (glideProgress, 1.0);
        // Exponential glide (constant semitone rate) sounds more natural
        currentFreq = glideStartFreq * std::pow (glideTargetFreq / glideStartFreq, p);
    }

    // Octave range: -1, 0, +1 octave transpose (hardware OCTAVE RANGE).
    const double octaveMul = std::pow (2.0, (double) patch.octaveRange);

    // Pitch bend: additional semitone offset from MIDI pitch wheel.
    const double bendMul = std::pow (2.0, (double) pitchBendSemitones / 12.0);

    const double freq1 = currentFreq * octaveMul * bendMul * std::pow (2.0, (double) semitones1 / 12.0);
    const double freq2 = currentFreq * octaveMul * bendMul * std::pow (2.0, (double) semitones2 / 12.0) * (double) line2Ratio;

    // Line select: 0=line1 only, 1=line2 only, 2=1+1', 3=1+2'.
    // 1+1' means both lines play the same waveform (line 2 detuned).
    // 1+2' means lines play different waveforms (current default).
    const bool muteLine1 = (patch.lineSelect == 1);
    const bool muteLine2 = (patch.lineSelect == 0);

    // ---- Line 1: DCA envelope ----------------------------------------------
    float dcaEnv1 = 0.0f;
    if (use8Stage && patch.dcaEnv8.enabled)
        dcaEnv1 = dca8.process();
    else
        dcaEnv1 = dca.process ((float) patch.dcaAttack, (float) patch.dcaDecay,
                               (float) patch.dcaSustain, (float) patch.dcaRelease);

    // ---- Line 2: DCA envelope (independent in 8-stage mode) -----------------
    float dcaEnv2 = 0.0f;
    if (use8Stage && patch.dcaEnv8Line2.enabled)
        dcaEnv2 = dca8Line2.process();
    else
        dcaEnv2 = dcaEnv1;  // ADSR fallback: share line 1's DCA

    if (use8Stage && patch.dcaEnv8.enabled)
    {
        // 8-stage envelope is already sample-smooth (linear interpolation
        // per sample). Apply directly without additional smoothing — the
        // hardware DCA has no extra lowpass on the envelope path.
        smoothedGain = dcaEnv1;
        smoothedGainLine2 = dcaEnv2;
    }
    else
    {
        // ADSR path: smooth to prevent zipper noise from parameter changes.
        smoothedGain += 0.005f * (dcaEnv1 - smoothedGain);
        smoothedGainLine2 += 0.005f * (dcaEnv2 - smoothedGainLine2);
    }

    // ---- Oscillators --------------------------------------------------------
    float l1 = 0.0f, l2 = 0.0f;

    if (patch.useUpd933)
    {
        // Each line is an independent uPD933 voice with its own waveform,
        // window function, DCW amount, and volume.
        const float dcwNorm1 = std::clamp (amount1 / 99.0f, 0.0f, 1.0f);
        const float dcwNorm2 = std::clamp (amount2 / 99.0f, 0.0f, 1.0f);
        const float vol1 = upd933Volume (patch.line1.level);
        const float vol2 = upd933Volume (patch.line2.level);
        const int w1 = std::clamp (patch.line1.wave, 0, 7);
        // 1+1' mode: line 2 uses line 1's waveform (detuned copy)
        const int w2 = patch.lineSelect == 2 ? w1 : std::clamp (patch.line2.wave, 0, 7);
        const int win1 = std::clamp (patch.line1.window, 0, 7);
        const int win2 = patch.lineSelect == 2 ? win1 : std::clamp (patch.line2.window, 0, 7);

        l1 = muteLine1 ? 0.0f : upd933Osc1.process (freq1, w1, w1, win1, dcwNorm1, vol1);
        l2 = muteLine2 ? 0.0f : upd933Osc2.process (freq2, w2, w2, win2, dcwNorm2, vol2);
    }
    else
    {
        using W = PhaseDistortionOscillator::Wave;
        const auto wave1 = static_cast<W> (std::clamp (patch.line1.wave, 0, 2));
        const float gain1 = lineGain (patch.line1.level);
        const float gain2 = lineGain (patch.line2.level);

        l1 = muteLine1 ? 0.0f : osc1.process (freq1, amount1, wave1, gain1, sampleRate);
        osc2.setAmount (amount2);
        l2 = muteLine2 ? 0.0f : osc2.processAtCarrierPhase (gain2, freq2, sampleRate);

        const float resonanceScale = patch.resonance ? 1.4f : 1.0f;
        l1 *= resonanceScale * PhaseDistortionOscillator::waveGain (wave1);
    }

    // ---- Apply DCA per-line, then mix --------------------------------------
    // Hardware architecture: each line has its own DCA before the mixer.
    float out = l1 * smoothedGain + l2 * smoothedGainLine2;

    // ---- Ring modulation and noise (post-mixer, shared) ---------------------
    if (ringLevel > 0.0f)
        out += 2.0f * ringLevel * l1 * l2 * smoothedGain * smoothedGainLine2;

    if (noiseLevel > 0.0f)
        out += 0.3f * noiseLevel * noise.next() * smoothedGain;

    // Fixed voice trim, sized for the worst case like the hardware's fixed
    // gain staging. Two effects stack here: a dual-line voice sums to 2x a
    // single line, and the engine's DC blocker raises the peak of asymmetric
    // waveforms (pulse/resonant shapes at high DCW carry a large authentic
    // DC offset — verified against the MAME uPD933 model — which the blocker
    // removes, redistributing that energy into the peaks; Trumpet measures
    // ~1.7x post-block vs pre-block). Single-line patches stay ~6 dB
    // quieter, matching the hardware's line-select behaviour.
    outMono += out * gain * 0.30f;
}

} // namespace cz101
