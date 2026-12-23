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

// Chip-exact modulation gains in our float domain. `out` units are
// chip-sample/2048 (see the gain staging comment at the end of
// renderInto): the chip's ring product a*b/4096 becomes a*b/2 here, and
// the pitch mod adds m_last_sample (chip units) to the 512-units/semitone
// pitch word, i.e. partner*2048/512 = partner*4 semitones.
constexpr float kRingGain = 0.5f;
constexpr float kPmGain = 4.0f;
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

    dca.reset();
    dcw.reset();
    dca8.reset();
    dcw8.reset();
    dco8.reset();
    dca8Line2.reset();
    dcw8Line2.reset();
    dco8Line2.reset();
    smoothedGain = 0.0f;
    smoothedGainLine2 = 0.0f;
    held = false;
}

void Voice::setPatch (const Patch& newPatch) noexcept
{
    patch = newPatch;

    // 1+1' line select: the hardware gives BOTH chip voices line-1 params
    // (firmware VOICE_INFO +15 USES_LINE_2_PARAMS is clear on both voices of
    // the pair; the envelope write routines select patch line 1 for both).
    // Line 2's envelopes are ignored sonically in this mode, so drive our
    // line-2 generators from line 1's data. (Waves/window already follow
    // line 1 via line2UsesLine1 in renderInto.)
    if (patch.lineSelect == 2)
    {
        patch.dcaEnv8Line2 = patch.dcaEnv8;
        patch.dcwEnv8Line2 = patch.dcwEnv8;
        patch.dcoEnv8Line2 = patch.dcoEnv8;
    }

    ringLevel = mixGain (patch.modLevel);
    noiseLevel = mixGain (patch.noiseLevel);

    // Line 2 detune: hardware applies signed semitones = coarse (patch
    // byte 3: octave*12+note) + fine (byte 2 / 256) to the even/line-2
    // voice when the lines are paired. Loaded patches carry the exact fine
    // value (detuneFineExact); the knob covers the fine part for live
    // tweaking (+/- ~1 semitone).
    const double fineSemis = patch.detuneFineExact ? (double) patch.detuneFineSemis
                             : ((double) std::clamp (patch.detune, 0, 99) - 50.0) / 50.0;
    const double detuneSemis = (double) patch.detuneCoarse + fineSemis;
    line2Ratio = (float) std::pow (2.0, detuneSemis / 12.0);

    // Forward 8-stage envelope data to the DSP.
    if (patch.use8StageEnvelopes)
    {
        const auto loadEnv = [] (EnvelopeGenerator8& gen, EnvelopeGenerator8::Kind kind,
                                 const Patch::Envelope8Data& data, bool resonanceWave)
        {
            EnvelopeGenerator8::Step steps[8];
            for (int i = 0; i < 8; ++i)
            {
                steps[i].rate  = (float) data.steps[i].rate;
                steps[i].level = (float) data.steps[i].level;
                steps[i].directionDown = data.steps[i].directionDown;
            }
            gen.setKind (kind);
            gen.setSteps (steps, data.endStep, data.sustainStep);
            gen.setKeyFollowScale (data.keyFollowScale);
            gen.setResonanceWave (resonanceWave);
        };

        // Resonance waves (chip case 6) clamp DCW levels to >= 7 on the
        // hardware. Line select 1+1' plays line 1's waveforms on both lines.
        const bool reso1 = patch.line1.wave == 6
                           || (patch.line1.wave2Present && patch.line1.wave2 == 6);
        const bool reso2 = patch.lineSelect == 2 ? reso1
                           : (patch.line2.wave == 6
                              || (patch.line2.wave2Present && patch.line2.wave2 == 6));

        if (patch.dcaEnv8.enabled) loadEnv (dca8, EnvelopeGenerator8::Kind::DCA, patch.dcaEnv8, reso1);
        if (patch.dcwEnv8.enabled) loadEnv (dcw8, EnvelopeGenerator8::Kind::DCW, patch.dcwEnv8, reso1);
        if (patch.dcoEnv8.enabled) loadEnv (dco8, EnvelopeGenerator8::Kind::DCO, patch.dcoEnv8, reso1);
        if (patch.dcaEnv8Line2.enabled) loadEnv (dca8Line2, EnvelopeGenerator8::Kind::DCA, patch.dcaEnv8Line2, reso2);
        if (patch.dcwEnv8Line2.enabled) loadEnv (dcw8Line2, EnvelopeGenerator8::Kind::DCW, patch.dcwEnv8Line2, reso2);
        if (patch.dcoEnv8Line2.enabled) loadEnv (dco8Line2, EnvelopeGenerator8::Kind::DCO, patch.dcoEnv8Line2, reso2);
    }
}

void Voice::start (int midiNote, float velocity, uint64_t order,
                   double glideFromHz, double glideTimeSec) noexcept
{
    note = std::clamp (midiNote, 0, 127);
    startOrder = order;
    held = true;

    // Hardware zeroes the uPD933 phase counters on note-on (regs 98-9f),
    // so both oscillators start at phase 0.
    osc1.reset (0.0);
    osc2.reset (0.0);
    upd933Osc1.reset (0.0);
    upd933Osc2.reset (0.0);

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

    // Hardware key follow: computed once per note-on from the patch's KF
    // scale bytes and the firmware's scaling curve (DCA rate offset,
    // DCW level offset). Replaces the old duration-multiplier approximation.
    if (patch.use8StageEnvelopes && patch.dcaEnv8.enabled)
    {
        dca8.setKeyFollowNote (note);
        dca8.start();
        if (patch.dcwEnv8.enabled) { dcw8.setKeyFollowNote (note); dcw8.start(); }
        if (patch.dcoEnv8.enabled) dco8.start();

        // Line 2 envelopes (independent from line 1 on hardware).
        if (patch.dcaEnv8Line2.enabled)
        {
            dca8Line2.setKeyFollowNote (note);
            dca8Line2.start();
        }
        if (patch.dcwEnv8Line2.enabled) { dcw8Line2.setKeyFollowNote (note); dcw8Line2.start(); }
        if (patch.dcoEnv8Line2.enabled) dco8Line2.start();
    }
    else
    {
        // ADSR fallback path keeps the old key-scaling approximation.
        const double keyScale = std::pow (2.0, (double) (60 - note) / 36.0 * (double) patch.dcaKeyFollow / 9.0);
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

void Voice::renderInto (float& outMono, float vibratoSemitones) noexcept
{
    const bool use8Stage = patch.use8StageEnvelopes;

    // ---- Line 1: DCO pitch envelope ---------------------------------------
    float semitones1 = vibratoSemitones;

    if (use8Stage && patch.dcoEnv8.enabled)
    {
        // Hardware DCO: pitch offset = (m_current >> 11) / 512 semitones
        // (fine units: level6 * 6.25 cents; coarse: level6 * 2 semitones).
        dco8.process();
        semitones1 += (float) dco8.dcoSemitones();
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
        dco8Line2.process();
        semitones2 += (float) dco8Line2.dcoSemitones();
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
        dcw8.process();
        // Hardware DCW value 0-1016 (key follow already applied inside the
        // envelope). Kept in the UI 0-99 domain for display; the oscillator
        // receives it normalized and applies the pitch-dependent dcw_limit.
        amount1 = (float) dcw8.dcwHardwareValue() * (99.0f / 1016.0f);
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
        dcw8Line2.process();
        amount2 = (float) dcw8Line2.dcwHardwareValue() * (99.0f / 1016.0f);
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
    // 8-stage path: hardware fixed-point envelope driving the chip's
    // logarithmic volume table (gain = 2^(13*index/511 - 12), index =
    // m_current >> 16). The ADSR fallback keeps the old linear 0-1 gain.
    float dcaGain1 = 0.0f;
    if (use8Stage && patch.dcaEnv8.enabled)
    {
        dca8.process();
        dcaGain1 = (float) dca8.dcaGain();
    }
    else
        dcaGain1 = dca.process ((float) patch.dcaAttack, (float) patch.dcaDecay,
                                (float) patch.dcaSustain, (float) patch.dcaRelease);

    // ---- Line 2: DCA envelope (independent in 8-stage mode) -----------------
    float dcaGain2 = 0.0f;
    if (use8Stage && patch.dcaEnv8Line2.enabled)
    {
        dca8Line2.process();
        dcaGain2 = (float) dca8Line2.dcaGain();
    }
    else
        dcaGain2 = dcaGain1;  // ADSR fallback: share line 1's DCA

    if (use8Stage && patch.dcaEnv8.enabled)
    {
        // Hardware DCA is sample-smooth by construction (per-sample fixed-
        // point accumulation) — no additional smoothing on the envelope path.
        smoothedGain = dcaGain1;
        smoothedGainLine2 = dcaGain2;
    }
    else
    {
        // ADSR path: smooth to prevent zipper noise from parameter changes.
        smoothedGain += 0.005f * (dcaGain1 - smoothedGain);
        smoothedGainLine2 += 0.005f * (dcaGain2 - smoothedGainLine2);
    }

    // ---- Oscillators --------------------------------------------------------
    float l1 = 0.0f, l2 = 0.0f;
    float out = 0.0f;

    if (patch.useUpd933)
    {
        // Each line is an independent uPD933 voice with its own waveform,
        // window function, DCW amount, and volume.
        const float dcwNorm1 = std::clamp (amount1 / 99.0f, 0.0f, 1.0f);
        const float dcwNorm2 = std::clamp (amount2 / 99.0f, 0.0f, 1.0f);
        const float vol1 = upd933Volume (patch.line1.level);
        const float vol2 = upd933Volume (patch.line2.level);
        // Dual-waveform alternation: the chip alternates wave[0]/wave[1] each
        // cycle (position bit 31). 1+1' mode: line 2 uses line 1's waveforms.
        const bool line2UsesLine1 = patch.lineSelect == 2;
        const int w1a = std::clamp (patch.line1.wave, 0, 7);
        const int w1b = patch.line1.wave2Present ? std::clamp (patch.line1.wave2, 0, 7) : w1a;
        const int w2a = line2UsesLine1 ? w1a : std::clamp (patch.line2.wave, 0, 7);
        const int w2b = line2UsesLine1 ? w1b
                        : (patch.line2.wave2Present ? std::clamp (patch.line2.wave2, 0, 7) : w2a);
        const int win1 = std::clamp (patch.line1.window, 0, 7);
        const int win2 = line2UsesLine1 ? win1 : std::clamp (patch.line2.window, 0, 7);

        // Chip voice routing (verified against MAME mame0285 + firmware voice
        // dumps): the modulated chip voice is always the EVEN one of the pair
        // (modulation bits can only land on even voices, MAME upd933.cpp
        // regs 68-6f). The even voice carries the detune and - in 1+2' mode -
        // line-2 params (firmware VOICE_INFO +15 USES_LINE_2_PARAMS flag); the
        // odd partner always plays line-1 material at base pitch. So in both
        // paired modes: partner = osc1 (line 1), modulated = osc2 (detuned).
        // The firmware clears the modulation bits in the single-line modes.
        const bool paired = patch.lineSelect >= 2;
        const int mod = paired ? patch.line1Mod : 0;

        auto renderLine = [&] (Upd933Oscillator& osc, double freq, int wa, int wb,
                               int win, float dcwN, float vol, bool muted, float dcaGain) -> float
        {
            if (muted)
                return 0.0f;
            return osc.process (freq, wa, wb, win, dcwN, vol) * dcaGain;
        };

        // Pitch modulation, latched every 8 samples like the chip
        // (m_sample_count & 7): source = partner output, or noise
        // (0 / +32 semitones) when the source bit is set.
        auto updatePm = [&] (float partnerSample)
        {
            if ((mod & 0x10) == 0)
            {
                pmSemitones = 0.0f;
                return;
            }
            if (--pmCounter <= 0)
            {
                pmCounter = 8;
                pmSemitones = (mod & 0x08) != 0
                    ? (noise.next() > 0.0f ? 32.0f : 0.0f)
                    : partnerSample * kPmGain;
            }
        };

        float partner = 0.0f, modulated = 0.0f;
        {
            partner = renderLine (upd933Osc1, freq1, w1a, w1b, win1, dcwNorm1, vol1,
                                  muteLine1, smoothedGain);
            updatePm (partner);
            const double f = freq2 * std::pow (2.0, (double) pmSemitones / 12.0);
            modulated = renderLine (upd933Osc2, f, w2a, w2b, win2, dcwNorm2, vol2,
                                    muteLine2, smoothedGainLine2);
        }

        if ((mod & 0x20) != 0)   // ring: the voice output becomes the product
            modulated *= partner * kRingGain;
        if ((mod & 0x04) != 0)   // mute: negates the partner's output
            modulated -= partner;

        out = modulated + partner;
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

        out = l1 * smoothedGain + l2 * smoothedGainLine2;

        // Legacy additive ring/noise for the mathematical mode.
        if (ringLevel > 0.0f)
            out += 2.0f * ringLevel * l1 * l2 * smoothedGain * smoothedGainLine2;

        if (noiseLevel > 0.0f)
            out += 0.3f * noiseLevel * noise.next() * smoothedGain;
    }

    // Hardware-absolute gain staging: one uPD933 voice outputs
    // cos_bipolar * 2^(13*index/511 - 1) in the chip's 16-bit domain, i.e.
    // oscillator output * dcaGain * 2048. With float 1.0 = 32768 (full
    // scale), that is oscillator * dcaGain / 16. Eight chip voices sum to
    // exactly full scale, matching the hardware's gain staging. The engine's
    // output stage applies additional makeup gain for the plugin (the real
    // CZ-101 has an analog output stage after the chip).
    outMono += out * gain * (1.0f / 16.0f);
}

} // namespace cz101
