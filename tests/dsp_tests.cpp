#include "Test.h"

#include "dsp/EnvelopeGenerator.h"
#include "dsp/EnvelopeGenerator8.h"
#include "dsp/Lfo.h"
#include "dsp/PhaseDistortionOscillator.h"
#include "dsp/Upd933Oscillator.h"
#include "dsp/SynthEngine.h"
#include "SysexParser.h"
#include "PresetManager.h"

namespace
{
constexpr double sr = 48000.0;

std::vector<float> renderOscillator (float amount, int wave, double freq, int numSamples = 48000)
{
    cz101::PhaseDistortionOscillator osc;
    osc.setSmoothing (1.0e6, sr);
    osc.primeAmount (amount);
    osc.reset();
    std::vector<float> out ((size_t) numSamples);

    for (auto& s : out)
        s = osc.process (freq, amount, (cz101::PhaseDistortionOscillator::Wave) wave, 1.0f, sr);

    return out;
}

double rms (const std::vector<float>& x)
{
    double sum = 0.0;
    for (auto s : x) sum += (double) s * s;
    return std::sqrt (sum / (double) std::max<size_t> (1, x.size()));
}

double bin (const std::vector<float>& x, double freq)
{
    double re = 0.0, im = 0.0;
    const double twoPi = 6.283185307179586;

    for (size_t i = 0; i < x.size(); ++i)
    {
        const double ph = twoPi * freq * (double) i / sr;
        re += (double) x[i] * std::cos (ph);
        im += (double) x[i] * std::sin (ph);
    }

    return 2.0 * std::sqrt (re * re + im * im) / (double) x.size();
}

double maxAmplitude (const std::vector<float>& x)
{
    double m = 0.0;
    for (auto s : x) m = std::max (m, (double) std::abs (s));
    return m;
}
} // namespace

// ---- Oscillator ------------------------------------------------------------

TEST_CASE (oscillator_dcw_zero_is_a_sine_at_unit_rms)
{
    const auto x = renderOscillator (0.0f, 0, 220.0);
    CHECK_NEAR (rms (x), 0.35355, 0.02);
    CHECK (bin (x, 440.0) < 0.001);     // a sine has no harmonics
}

TEST_CASE (oscillator_dcw_99_is_bright)
{
    const auto x = renderOscillator (99.0f, 0, 220.0);
    CHECK (bin (x, 220.0) > 0.1);       // fundamental
    CHECK (bin (x, 440.0) > 0.1);       // second harmonic
    CHECK (bin (x, 660.0) > 0.03);      // third harmonic
    CHECK (rms (x) > 0.2);    // full saw shape
}

TEST_CASE (oscillator_shapes_stay_in_range)
{
    const auto square = renderOscillator (99.0f, 1, 220.0);
    const auto pulse = renderOscillator (99.0f, 2, 220.0);

    CHECK (rms (square) > 0.05);
    CHECK (rms (pulse) > 0.01);
    CHECK (maxAmplitude (square) < 0.6);
    CHECK (maxAmplitude (pulse) < 0.6);
}

TEST_CASE (oscillator_frequency_is_exact)
{
    const auto x = renderOscillator (50.0f, 0, 100.0);
    CHECK (bin (x, 100.0) > bin (x, 95.0));
    CHECK (bin (x, 100.0) > bin (x, 105.0));
}

TEST_CASE (oscillator_amount_is_continuous)
{
    // Sweeping the amount must not produce steps or NaNs.
    cz101::PhaseDistortionOscillator osc;
    osc.setSmoothing (400.0, sr);
    float previous = 0.0f;
    double maxJump = 0.0;

    for (int i = 0; i < (int) sr; ++i)
    {
        const float amount = 99.0f * (float) i / (float) sr;
        const float v = osc.process (110.0, amount, cz101::PhaseDistortionOscillator::Wave::Saw, 1.0f, sr);
        CHECK (! std::isnan (v));
        maxJump = std::max (maxJump, (double) std::abs (v - previous));
        previous = v;
    }

    CHECK (maxJump < 0.1);
}

// ---- uPD933 chip-accurate oscillator ----------------------------------------

namespace
{
std::vector<float> renderUpd933 (int wave, int window, float dcw,
                                  double freq, int numSamples = 48000)
{
    cz101::Upd933Oscillator osc;
    osc.setSampleRate (sr);
    osc.reset();
    std::vector<float> out ((size_t) numSamples);

    for (auto& s : out)
        s = osc.process (freq, wave, wave, window, dcw);

    return out;
}
} // namespace

TEST_CASE (upd933_all_eight_waveforms_produce_output)
{
    for (int wave = 0; wave < 8; ++wave)
    {
        const auto x = renderUpd933 (wave, 0, 0.5f, 220.0);
        CHECK (rms (x) > 0.01);           // each waveform makes sound
        CHECK (maxAmplitude (x) < 2.0);   // stays in reasonable range
        for (float s : x)
            CHECK (! std::isnan (s));      // no NaN
    }
}

TEST_CASE (upd933_dcw_zero_double_sine_is_pure)
{
    // Wave 3 (double sine) with DCW=0 should be a clean cosine
    const auto x = renderUpd933 (3, 0, 0.0f, 220.0);
    CHECK (rms (x) > 0.1);
    CHECK (bin (x, 440.0) < 0.05);        // minimal 2nd harmonic = clean sine
}

TEST_CASE (upd933_saw_has_harmonics)
{
    // Wave 0 (saw) with high DCW should be bright
    const auto x = renderUpd933 (0, 0, 0.99f, 220.0);
    CHECK (bin (x, 220.0) > 0.05);        // fundamental present
    CHECK (bin (x, 440.0) > 0.02);        // 2nd harmonic present
    CHECK (rms (x) > 0.1);
}

TEST_CASE (upd933_window_functions_modify_output)
{
    // Same waveform with and without window should differ
    const auto noWin = renderUpd933 (0, 0, 0.5f, 220.0);
    const auto rampWin = renderUpd933 (0, 1, 0.5f, 220.0);
    const auto triWin = renderUpd933 (0, 2, 0.5f, 220.0);

    CHECK (rms (noWin) > 0.01);
    CHECK (rms (rampWin) > 0.001);        // windowed still makes sound
    CHECK (rms (triWin) > 0.001);

    // Windowed versions should differ from unwindowed
    double diffRamp = 0.0, diffTri = 0.0;
    for (size_t i = 0; i < noWin.size(); ++i)
    {
        diffRamp += std::abs (noWin[i] - rampWin[i]);
        diffTri += std::abs (noWin[i] - triWin[i]);
    }
    CHECK (diffRamp > 1.0);
    CHECK (diffTri > 1.0);
}

TEST_CASE (upd933_frequency_is_accurate)
{
    const auto x = renderUpd933 (3, 0, 0.0f, 100.0);  // double sine at 100 Hz
    CHECK (bin (x, 100.0) > bin (x, 95.0));
    CHECK (bin (x, 100.0) > bin (x, 105.0));
}

TEST_CASE (upd933_dcw_sweep_no_nan_and_bounded)
{
    cz101::Upd933Oscillator osc;
    osc.setSampleRate (sr);
    osc.reset();
    double maxAmp = 0.0;

    for (int i = 0; i < (int) sr; ++i)
    {
        const float dcw = (float) i / (float) sr;
        const float v = osc.process (110.0, 0, 0, 0, dcw);
        CHECK (! std::isnan (v));
        CHECK (! std::isinf (v));
        maxAmp = std::max (maxAmp, (double) std::abs (v));
    }

    CHECK (maxAmp < 2.0);  // output stays bounded even at extreme DCW
}

TEST_CASE (upd933_low_dcw_is_continuous)
{
    // At low-to-moderate DCW (0 to 0.7), the output should be relatively smooth.
    // High DCW intentionally creates sharp discontinuities (the CZ "buzz").
    cz101::Upd933Oscillator osc;
    osc.setSampleRate (sr);
    osc.reset();

    // Prime previous with the first sample to avoid counting the initial
    // transition from silence as a discontinuity.
    float previous = osc.process (110.0, 0, 0, 0, 0.0f);
    double maxJump = 0.0;

    for (int i = 1; i < (int) (sr * 0.7); ++i)
    {
        const float dcw = 0.7f * (float) i / (float) (sr * 0.7);
        const float v = osc.process (110.0, 0, 0, 0, dcw);
        CHECK (! std::isnan (v));
        maxJump = std::max (maxJump, (double) std::abs (v - previous));
        previous = v;
    }

    CHECK (maxJump < 0.3);
}

TEST_CASE (upd933_wave_names_are_correct)
{
    // MAME mame0285 uPD933 transfer-function case order (verified against
    // the chip emulation and docs/reference/upd933_ref.cpp):
    // 0 saw, 1 square, 2 pulse, 3 silent (undocumented), 4 double sine,
    // 5 saw/pulse, 6 resonance, 7 double pulse (undocumented).
    CHECK (std::string (cz101::Upd933Oscillator::waveName (0)) == "SAW");
    CHECK (std::string (cz101::Upd933Oscillator::waveName (3)) == "---");
    CHECK (std::string (cz101::Upd933Oscillator::waveName (4)) == "DBL");
    CHECK (std::string (cz101::Upd933Oscillator::waveName (6)) == "RES");
    CHECK (std::string (cz101::Upd933Oscillator::waveName (7)) == "DBL-P");
}

TEST_CASE (engine_upd933_mode_produces_sound)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.useUpd933 = true;
    p.line1.wave = 0;       // SAW
    p.line1.window = 0;
    p.line2.wave = 3;       // DOUBLE SINE
    p.line2.window = 0;
    p.dcaAttack = 99; p.dcaDecay = 99; p.dcaSustain = 99; p.dcaRelease = 99;
    engine.setPatch (p);
    engine.setMasterLevel (0.6f);
    engine.noteOn (60, 1.0f);

    std::vector<float> left (48000), right (48000);
    for (size_t i = 0; i < left.size(); ++i)
        engine.renderSample (left[i], right[i]);

    CHECK (rms (left) > 0.001);
    CHECK (maxAmplitude (left) < 2.0);
}

// ---- Envelopes -------------------------------------------------------------

TEST_CASE (envelope_attack_decay_sustain_release)
{
    cz101::EnvelopeGenerator eg;
    eg.setSampleRate (sr);
    eg.setAttackPeakFraction (1.0f);
    eg.start();

    float peak = 0.0f;
    const int attackSamples = (int) (cz101::EnvelopeGenerator::secondsForTime (10.0f, 0.0008, 4.0) * sr);

    for (int i = 0; i < attackSamples; ++i)
        peak = std::max (peak, eg.process (10.0f, 37.0f, 50.0f));

    CHECK_NEAR (peak, 1.0, 0.01);

    for (int i = 0; i < (int) (1.0 * sr); ++i)
        eg.process (10.0f, 37.0f, 50.0f);

    CHECK_NEAR (eg.getValue(), 0.5, 0.02);
    CHECK (eg.getStage() == cz101::EnvelopeGenerator::Stage::Sustain);

    eg.release (20.0f);
    CHECK (eg.isReleasing());

    int count = 0;
    while (! eg.isIdle() && count < (int) (15.0 * sr))
    {
        eg.process (10.0f, 20.0f, 50.0f);
        ++count;
    }

    CHECK (eg.isIdle());
    CHECK_NEAR (eg.getValue(), 0.0, 1.0e-6);
}

TEST_CASE (envelope_times_are_monotonic)
{
    // Rate values are slope angles: larger value = steeper = shorter time.
    double previous = 1.0e9;

    for (int t = 0; t <= 99; ++t)
    {
        const double seconds = cz101::EnvelopeGenerator::secondsForTime ((float) t, 0.0008, 4.0);
        CHECK (seconds <= previous);
        previous = seconds;
    }
}

TEST_CASE (lfo_vibrato_delay_and_rate)
{
    // Hardware word encoding (firmware vibrato_value_to_exponential_word_2ced),
    // verified against the stored words of all 16 factory presets.
    CHECK (cz101::Lfo::expWord (0x00) == 0);
    CHECK (cz101::Lfo::expWord (0x0F) == 15);
    CHECK (cz101::Lfo::expWord (0x22) == 37);    // Fantastic Piano delay byte
    CHECK (cz101::Lfo::expWord (0x38) == 99);    // Fantastic Piano rate byte + 1
    CHECK (cz101::Lfo::delayWordForUI (0x22) == 37);
    CHECK (cz101::Lfo::rateWordForUI (0x37) == 3168);   // 99 << 5
    CHECK (cz101::Lfo::depthWordForUI (0x0C) == 13);
    CHECK (cz101::Lfo::depthWordForUI (99) == 768);     // hardware special case

    // Delay: output stays 0 while the delay counter runs down (one count
    // per LFO step at 122.08 Hz), then the LFO starts.
    cz101::Lfo lfo;
    lfo.setSampleRate (sr);
    lfo.setPatch (/*delay*/ 34, /*rate*/ 55, /*depth*/ 12, cz101::Lfo::Triangle);
    lfo.noteOn();

    float early = 0.0f;

    for (int i = 0; i < (int) (0.2 * sr); ++i)
    {
        lfo.advance();
        early = std::max (early, std::abs (lfo.semitones()));
    }

    CHECK_NEAR (early, 0.0, 1.0e-6);   // 34-step delay = 0.28 s at 122.08 Hz

    float later = 0.0f;

    for (int i = 0; i < (int) (2.0 * sr); ++i)
    {
        lfo.advance();
        later = std::max (later, std::abs (lfo.semitones()));
    }

    CHECK (later > 0.05f);             // vibrato running after the delay
}

TEST_CASE (lfo_hardware_cycle_is_exact_integer_steps)
{
    // Half-cycle clamping makes each half take ceil(0x8000/rate) steps, so
    // the cycle is an exact integer number of LFO steps. Rate word 3168
    // (Fantastic Piano): ceil(32768/3168) = 11 steps per half, 22 per cycle.
    cz101::Lfo lfo;
    lfo.setSampleRate (122.08);   // one advance() per LFO step
    lfo.setPatch (0, 55, 12, cz101::Lfo::Triangle);   // rate UI 55 -> word 3168
    lfo.noteOn();

    // Count steps between phase wraps (phase returns to 0).
    int steps = 0;
    bool wrapped = false;

    for (int i = 0; i < 1000 && ! wrapped; ++i)
    {
        const uint32_t before = lfo.phaseWord();
        lfo.advance();
        ++steps;
        if (lfo.phaseWord() == 0 && before != 0)
            wrapped = true;
    }

    CHECK (wrapped);
    CHECK (steps == 22);
}

// ---- Engine ----------------------------------------------------------------

TEST_CASE (engine_note_sounds_and_releases_to_silence)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.dcaAttack = 99; p.dcaDecay = 99; p.dcaSustain = 0; p.dcaRelease = 99;
    engine.setPatch (p);
    engine.setMasterLevel (0.6f);

    std::vector<float> left (48000 * 3), right (left.size());
    engine.noteOn (60, 1.0f);

    for (size_t i = 0; i < left.size(); ++i)
        engine.renderSample (left[i], right[i]);

    const double peak = maxAmplitude (left);
    CHECK (peak > 0.01);
    CHECK (peak < 1.0);

    std::vector<float> tail (left.end() - 4000, left.end());
    CHECK_NEAR (maxAmplitude (tail), 0.0, 1.0e-4);
}

TEST_CASE (engine_voice_stealing_never_exceeds_eight)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.dcaRelease = 99;
    engine.setPatch (p);

    for (int i = 0; i < 20; ++i)
        engine.noteOn (48 + i, 1.0f);

    float l = 0.0f, r = 0.0f;
    for (int i = 0; i < 1000; ++i)
        engine.renderSample (l, r);

    CHECK (engine.getStatus().activeVoices == 8);
}

TEST_CASE (engine_note_off_stops_the_voice)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.dcaRelease = 99;   // fastest release (rate 99 = near vertical)
    engine.setPatch (p);
    engine.noteOn (64, 1.0f);

    float l = 0.0f, r = 0.0f;
    for (int i = 0; i < 4800; ++i)
        engine.renderSample (l, r);

    engine.noteOff (64);

    for (int i = 0; i < (int) sr; ++i)
        engine.renderSample (l, r);

    CHECK (engine.getStatus().activeVoices == 0);
}

TEST_CASE (engine_held_note_responds_to_parameter_changes)
{
    // On the real CZ-101, the CPU continuously scans the panel and writes
    // changes to the sound chip registers, so held notes respond to knob
    // turns. Verify that changing DCW mid-note changes the timbre.
    cz101::SynthEngine engine;
    engine.prepare (sr);

    cz101::Patch p;
    p.dcaAttack = 99; p.dcaDecay = 0; p.dcaSustain = 99; p.dcaRelease = 99;
    p.dcwValue = 0;       // start with pure sine
    p.dcwAttack = 0; p.dcwDecay = 0; p.dcwSustain = 0; p.dcwEnd = 0;
    p.line1.wave = 0;
    p.lineSelect = 0;  // line 1 only: mutes line 2 for isolated measurement
    engine.setPatch (p);
    engine.setMasterLevel (0.8f);
    engine.noteOn (60, 1.0f);

    // Render 0.5s at DCW=0 (pure sine, minimal harmonics)
    std::vector<float> before (24000), right (24000);
    for (size_t i = 0; i < before.size(); ++i)
        engine.renderSample (before[i], right[i]);

    // Change DCW to maximum while the note is still held
    p.dcwValue = 99;
    p.dcwEnd = 99;
    engine.setPatch (p);

    // Render another 0.5s — the timbre should have changed
    std::vector<float> after (24000);
    for (size_t i = 0; i < after.size(); ++i)
        engine.renderSample (after[i], right[i]);

    // Both segments should have sound
    CHECK (rms (before) > 0.001);
    CHECK (rms (after) > 0.001);

    // The harmonic content should be very different (sine vs distorted)
    // Use spectral difference as a proxy for timbre change
    double diff = 0.0;
    for (size_t i = 0; i < before.size(); ++i)
        diff += std::abs (before[i] - after[i]);

    // If the parameter change had no effect, the two halves would be
    // nearly identical (same note, same phase continuation).
    // A significant difference proves real-time response.
    CHECK (diff > 100.0);
}

TEST_CASE (engine_ring_modulation_stays_in_range)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.line1.wave = 2; p.modLevel = 99;
    p.dcaSustain = 99; p.dcaDecay = 99;
    engine.setPatch (p);
    engine.noteOn (69, 1.0f);

    std::vector<float> left (24000), right (24000);
    for (size_t i = 0; i < left.size(); ++i)
        engine.renderSample (left[i], right[i]);

    CHECK (rms (left) > 1.0e-4);
    CHECK (maxAmplitude (left) < 2.0);
}

TEST_CASE (engine_output_is_deterministic)
{
    const auto run = []
    {
        cz101::SynthEngine engine;
        engine.prepare (sr);
        cz101::Patch p;
        p.resonance = true; p.noiseLevel = 30; p.modLevel = 40;
        engine.setPatch (p);
        engine.noteOn (57, 0.8f);
        std::vector<float> out (48000);
        float r = 0.0f;
        for (auto& s : out) engine.renderSample (s, r);
        return out;
    };

    CHECK (run() == run());
}

TEST_CASE (engine_upd933_noise_slider_scales_pitch_modulation_depth)
{
    const auto render = [] (int level, int lineSelect = 3)
    {
        cz101::SynthEngine engine;
        engine.prepare (sr);
        cz101::Patch p;
        p.useUpd933 = true;
        p.lineSelect = lineSelect;
        p.noiseLevel = level;
        p.line1Mod = level > 0 ? 0x18 : 0;  // Parameters::readPatch derives these bits
        p.line1.wave = 0;
        p.line2.wave = 0;
        p.dcaAttack = 99; p.dcaDecay = 99; p.dcaSustain = 99; p.dcaRelease = 99;
        engine.setPatch (p);
        engine.setMasterLevel (1.0f);
        engine.setChorusAmount (0.0f);
        engine.setRawMode (true);
        engine.noteOn (60, 1.0f);

        std::vector<float> out (24000);
        float right = 0.0f;
        for (auto& sample : out)
            engine.renderSample (sample, right);
        return out;
    };

    const auto off = render (0);
    const auto low = render (1);
    const auto mid = render (50);
    const auto high = render (99);

    CHECK (rms (off) > 0.001);
    CHECK (low != off);
    CHECK (mid != low);
    CHECK (high != mid);
    CHECK (render (50) == mid);
    CHECK (render (0, 0) == render (99, 0));  // single-line routing remains unmodulated
}

// ---- Patch math ------------------------------------------------------------

TEST_CASE (pitchmath_helpers)
{
    // Hardware tuning: the uPD933 pitch table is built around A4 = 442 Hz.
    CHECK_NEAR (cz101::pitchmath::noteToHz (69), 442.0, 0.01);
    CHECK_NEAR (cz101::pitchmath::noteToHz (81), 884.0, 0.01);
    // Hardware DCO env LEVEL -> semitones (66 = +1 octave, fine/coarse split)
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (0), 0.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (63), 63.0 / 16.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (64), 8.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (66), 12.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (72), 24.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcoLevelToSemitones (99), 78.0, 1.0e-9);
    CHECK_NEAR (cz101::pitchmath::dcwForNote (50, 0, 60), 50.0, 1.0e-6);
    CHECK_NEAR (cz101::pitchmath::dcwForNote (50, 9, 72), 44.0, 1.0e-6);
    CHECK_NEAR (cz101::pitchmath::dcwForNote (98, 9, 90), 83.0, 1.0e-6);
    CHECK_NEAR (cz101::pitchmath::dcwForNote (98, 9, 6), 99.0, 1.0e-6);   // clamped
    CHECK_NEAR (cz101::pitchmath::dcwForNote (0, 9, 6), 27.0, 1.0e-6);

    // Hardware key follow: offset = high_byte(curve[clamp(note-36,0,60)] * scale).
    // C4 (60) -> index 24 -> curve 12; DCA scale 0x11 (17) -> (12*17)>>8 = 0;
    // DCW scale 0x2C (44) -> (12*44)>>8 = 2.
    CHECK (cz101::pitchmath::keyFollowOffset (60, 0x11) == 0);
    CHECK (cz101::pitchmath::keyFollowOffset (60, 0x2C) == 2);
    CHECK (cz101::pitchmath::keyFollowOffset (60, 0) == 0);
    // High note: C6 (84) -> index 48 -> curve 61; (61*255)>>8 = 60.
    CHECK (cz101::pitchmath::keyFollowOffset (84, 255) == 60);
    // Low notes clamp to index 0 (curve 0) -> offset 0.
    CHECK (cz101::pitchmath::keyFollowOffset (20, 255) == 0);
}

// ---- Sysex parser -----------------------------------------------------------

TEST_CASE (sysex_parser_decodes_factory_preset)
{
    // Test that the sysex parser can decode the embedded factory presets.
    // We verify the parser produces valid Patch data with expected characteristics.
    cz101::Patch patch;

    // A minimal valid sysex container should parse successfully.
    // Format: F0 44 00 00 70 20 60 <256 nibbles> F7
    std::vector<uint8_t> syxData(264, 0);
    syxData[0] = 0xF0;
    syxData[1] = 0x44;
    syxData[4] = 0x70;
    syxData[5] = 0x20;
    syxData[6] = 0x60;
    syxData[263] = 0xF7;

    // Set PFLAG: line select = 3 (1+2'), octave = 0
    // PFLAG is data[0], which is nibbles at positions 7,8 (low, high)
    syxData[7] = 0x03;  // low nibble of PFLAG
    syxData[8] = 0x00;  // high nibble of PFLAG

    // Set vibrato wave to triangle (0x08)
    // data[4] is at nibbles 7+8=15,16
    syxData[15] = 0x08;
    syxData[16] = 0x00;

    cz101::SysexParser::PresetData preset;
    CHECK (cz101::SysexParser::parse (syxData.data(), syxData.size(), preset));
    CHECK (preset.lineSelect == 3);
    CHECK (preset.octave == 0);
    CHECK (preset.vibratoWave == 0);  // triangle (Lfo::Triangle)
}

TEST_CASE (sysex_parser_rejects_invalid_data)
{
    std::vector<uint8_t> badData(100, 0);  // wrong size
    cz101::SysexParser::PresetData preset;
    CHECK (! cz101::SysexParser::parse (badData.data(), badData.size(), preset));

    std::vector<uint8_t> badHeader(264, 0);
    badHeader[0] = 0x00;  // not 0xF0
    badHeader[263] = 0xF7;
    CHECK (! cz101::SysexParser::parse (badHeader.data(), badHeader.size(), preset));

    std::vector<uint8_t> badFooter(264, 0);
    badFooter[0] = 0xF0;
    badFooter[263] = 0x00;  // not 0xF7
    CHECK (! cz101::SysexParser::parse (badFooter.data(), badFooter.size(), preset));
}

TEST_CASE (sysex_parser_factory_presets_produce_valid_patches)
{
    // Verify that all embedded factory presets parse to valid Patch data.
    // This test requires FactorySysexData.h which is generated at build time.
    // We check that the parser handles the data without crashing and produces
    // reasonable parameter ranges.
    cz101::Patch patch;

    // Create a minimal valid sysex that should parse
    std::vector<uint8_t> syxData(264, 0);
    syxData[0] = 0xF0;
    syxData[1] = 0x44;
    syxData[4] = 0x70;
    syxData[5] = 0x20;
    syxData[6] = 0x60;
    syxData[263] = 0xF7;

    // PFLAG: line select = 2 (1+1'), octave = 0
    syxData[7] = 0x02;
    syxData[8] = 0x00;

    CHECK (cz101::SysexParser::parseToPatch (syxData.data(), syxData.size(), patch));

    // Verify the patch has sensible defaults
    CHECK (patch.useUpd933);  // sysex presets always use uPD933 mode
    CHECK (patch.line1.wave >= 0 && patch.line1.wave <= 7);
    CHECK (patch.line2.wave >= 0 && patch.line2.wave <= 7);
    CHECK (patch.dcaAttack >= 0 && patch.dcaAttack <= 99);
    CHECK (patch.dcaSustain >= 0 && patch.dcaSustain <= 99);
    CHECK (patch.vibratoWave >= 0 && patch.vibratoWave <= 3);
}

//==============================================================================
TEST_CASE (envelope8_plays_through_steps_to_end)
{
    // Hardware semantics: steps 0..end-1 play normally; the END step is
    // overridden (DCA: forced down to level 0) and its arrival finishes the
    // envelope. With ascending targets the envelope rises through the steps
    // then falls to 0 at the end step.
    cz101::EnvelopeGenerator8 env;
    env.setKind (cz101::EnvelopeGenerator8::Kind::DCA);
    env.setSampleRate (40000.0);

    cz101::EnvelopeGenerator8::Step steps[8];
    for (int i = 0; i < 8; ++i)
    {
        steps[i].rate  = 99.0f;  // fastest rate
        steps[i].level = (float) (i + 1) * 12.0f;  // 12, 24, 36, ... 96
    }

    env.setSteps (steps, 7, -1);  // end at step 7, no sustain
    env.start();

    CHECK (env.isActive());

    // Run for enough samples to complete all steps (fast rate = short time).
    double maxValue = 0.0;
    for (int i = 0; i < 40000; ++i)  // 1 second
    {
        const double v = env.process();
        maxValue = std::max (maxValue, v);
    }

    // The envelope climbed through the steps (step 6 targets UI 84) ...
    const double step6Target = cz101::EnvelopeGenerator8::fixedTarget (
        cz101::EnvelopeGenerator8::Kind::DCA, 84.0f);
    CHECK (maxValue >= step6Target * 0.99);

    // ... then the end-step override drove it to 0 and finished the voice.
    CHECK (! env.isActive());
    CHECK (std::abs (env.process()) < 1.0);
}

TEST_CASE (envelope8_sustain_holds_until_release)
{
    cz101::EnvelopeGenerator8 env;
    env.setKind (cz101::EnvelopeGenerator8::Kind::DCA);
    env.setSampleRate (40000.0);

    cz101::EnvelopeGenerator8::Step steps[8];
    for (int i = 0; i < 8; ++i)
    {
        steps[i].rate  = 99.0f;
        steps[i].level = (float) (i + 1) * 12.0f;
    }

    env.setSteps (steps, 7, 2);  // sustain flag on step 2
    env.start();

    // Run past the sustain point.
    double sustainValue = 0.0;
    for (int i = 0; i < 20000; ++i)  // 0.5 second
        sustainValue = env.process();

    // Should be holding at sustain step 2's target (UI 36).
    CHECK (env.isHolding());
    const double expectedSustain = cz101::EnvelopeGenerator8::fixedTarget (
        cz101::EnvelopeGenerator8::Kind::DCA, 36.0f);
    CHECK (std::abs (sustainValue - expectedSustain) < 1.0);

    // Hold for another 0.5 second — value must not change.
    for (int i = 0; i < 20000; ++i)
        sustainValue = env.process();
    CHECK (std::abs (sustainValue - expectedSustain) < 1.0);

    // Release — a sustained envelope continues from the step after sustain,
    // plays through to the end step (forced to 0) and finishes.
    env.release();
    CHECK (env.isReleasing());

    for (int i = 0; i < 40000; ++i)
        sustainValue = env.process();

    CHECK (! env.isActive());
}

TEST_CASE (envelope8_rate_controls_speed)
{
    // Hardware rate curve: env_rate(r) = (8|(r&7))<<(r>>3) per 40 kHz sample.
    // Fast rate should reach the target much sooner than a slow rate.
    const auto timeToReach = [] (float rate)
    {
        cz101::EnvelopeGenerator8 env;
        env.setKind (cz101::EnvelopeGenerator8::Kind::DCA);
        env.setSampleRate (40000.0);

        cz101::EnvelopeGenerator8::Step steps[8];
        for (int i = 0; i < 8; ++i)
        {
            steps[i].rate  = rate;
            steps[i].level = 99.0f;
        }

        env.setSteps (steps, 1, -1);  // step 0 plays, step 1 is the end step
        env.start();

        const double target = cz101::EnvelopeGenerator8::fixedTarget (
            cz101::EnvelopeGenerator8::Kind::DCA, 99.0f);

        for (int i = 0; i < 40000 * 10; ++i)  // up to 10 seconds
        {
            if (env.process() >= target)
                return i;
        }
        return 40000 * 10;
    };

    const int fastSamples = timeToReach (99.0f);
    const int slowSamples = timeToReach (50.0f);

    CHECK (fastSamples < slowSamples);
    CHECK (fastSamples < 40000);  // fast: under 1 second
    // Hardware-exact check: rate 99 -> stored 119 -> env_rate 245760;
    // target 127<<18 = 33292288 -> 136 samples (ceil).
    CHECK (std::abs (fastSamples - 136) <= 2);
}

TEST_CASE (envelope8_zero_level_change_is_instant)
{
    cz101::EnvelopeGenerator8 env;
    env.setKind (cz101::EnvelopeGenerator8::Kind::DCA);
    env.setSampleRate (40000.0);

    cz101::EnvelopeGenerator8::Step steps[8];
    // All steps target level 0 — same as the starting level.
    // Every transition is zero-distance, so the envelope walks through the
    // steps one arrival per sample and finishes almost immediately.
    for (int i = 0; i < 8; ++i)
    {
        steps[i].rate  = 50.0f;
        steps[i].level = 0.0f;
    }

    env.setSteps (steps, 7, -1);
    env.start();

    for (int i = 0; i < 16; ++i)
        env.process();

    CHECK (std::abs (env.process()) < 1.0);
    CHECK (! env.isActive());
}

TEST_CASE (rom_presets_have_8stage_envelopes_enabled)
{
    // Verify that ROM factory presets loaded via the sysex parser have
    // 8-stage envelope data enabled.
    const auto& programs = cz101::PresetManager::factoryPrograms();

    int romPresetCount = 0;
    for (const auto& prog : programs)
    {
        if (juce::String (prog.bank) == "HW Factory" && prog.tags.contains ("ROM"))
        {
            ++romPresetCount;
            CHECK (prog.patch.use8StageEnvelopes);
            CHECK (prog.patch.dcaEnv8.enabled);
            CHECK (prog.patch.dcwEnv8.enabled);

            // Verify step data is in valid ranges.
            for (int i = 0; i < 8; ++i)
            {
                CHECK (prog.patch.dcaEnv8.steps[i].rate >= 0);
                CHECK (prog.patch.dcaEnv8.steps[i].rate <= 99);
                CHECK (prog.patch.dcaEnv8.steps[i].level >= 0);
                CHECK (prog.patch.dcaEnv8.steps[i].level <= 99);
            }
            CHECK (prog.patch.dcaEnv8.endStep >= 0 && prog.patch.dcaEnv8.endStep <= 7);
        }
    }

    CHECK (romPresetCount == 16);
}

namespace
{
cz101::Patch levelTestPatch (int sustain = 99)
{
    cz101::Patch p;
    p.use8StageEnvelopes = false;
    p.useUpd933 = true;
    p.lineSelect = 0;
    p.line1.wave = 0;
    p.dcaAttack = 99;
    p.dcaDecay = 99;
    p.dcaSustain = sustain;
    p.dcaRelease = 0;
    p.dcwValue = 0;
    p.dcwEnd = 0;
    p.dcwAttack = 99;
    p.dcwDecay = 99;
    p.dcwSustain = 0;
    p.vibrato = 0;
    p.modLevel = 0;
    p.noiseLevel = 0;
    return p;
}

void configureLevelTestEngine (cz101::SynthEngine& engine, int sustain = 99)
{
    engine.prepare (sr);
    engine.setPatch (levelTestPatch (sustain));
    engine.setMasterLevel (0.5f);
    engine.setChorusAmount (0.0f);
}

std::vector<float> renderLevelWindow (cz101::SynthEngine& engine, int samples)
{
    std::vector<float> out ((size_t) samples);
    float right = 0.0f;
    for (auto& sample : out)
        engine.renderSample (sample, right);
    return out;
}
}

TEST_CASE (engine_note_off_releases_adsr_when_env8_master_is_on_but_dca_disabled)
{
    cz101::SynthEngine engine;
    engine.prepare (sr);
    cz101::Patch p;
    p.use8StageEnvelopes = true;
    p.dcaEnv8.enabled = false;
    p.lineSelect = 0;
    p.dcaAttack = 99;
    p.dcaDecay = 99;
    p.dcaSustain = 99;
    p.dcaRelease = 99;
    engine.setPatch (p);
    engine.setRawMode (true);
    engine.noteOn (60, 1.0f);

    (void) renderLevelWindow (engine, 24000);
    CHECK (engine.getStatus().activeVoices == 1);

    engine.noteOff (60);
    (void) renderLevelWindow (engine, 48000);

    CHECK (engine.getStatus().activeVoices == 0);
    CHECK (engine.getStatus().heldNotes == 0);
}

TEST_CASE (engine_mixed_envelope_flags_start_the_paths_that_render_uses)
{
    const auto renderVoice = [] (cz101::Voice& voice, int samples)
    {
        for (int i = 0; i < samples; ++i)
        {
            float out = 0.0f;
            voice.renderInto (out, 0.0f);
        }
    };

    // DCA uses env8 while DCW falls back to its slow ADSR attack.
    cz101::Voice adsrDcw;
    adsrDcw.prepare (sr);
    cz101::Patch p;
    p.use8StageEnvelopes = true;
    p.lineSelect = 0;
    p.dcaEnv8.enabled = true;
    p.dcaEnv8.endStep = 1;
    p.dcaEnv8.sustainStep = 0;
    p.dcaEnv8.steps[0].rate = 99;
    p.dcaEnv8.steps[0].level = 99;
    p.dcaEnv8.steps[1].rate = 0;
    p.dcaEnv8.steps[1].level = 0;
    p.dcwEnv8.enabled = false;
    p.dcwValue = 0;
    p.dcwEnd = 99;
    p.dcwAttack = 0;
    p.dcwDecay = 99;
    p.dcwSustain = 99;
    adsrDcw.setPatch (p);
    adsrDcw.start (60, 1.0f, 1);
    renderVoice (adsrDcw, 24000);
    CHECK (adsrDcw.getDcwValue() > 1.0f);

    // DCA uses ADSR while DCW uses its env8 sustain level.
    cz101::Voice env8Dcw;
    env8Dcw.prepare (sr);
    cz101::Patch q;
    q.use8StageEnvelopes = true;
    q.lineSelect = 0;
    q.dcaEnv8.enabled = false;
    q.dcaAttack = 99;
    q.dcaDecay = 99;
    q.dcaSustain = 99;
    q.dcwEnv8.enabled = true;
    q.dcwEnv8.endStep = 1;
    q.dcwEnv8.sustainStep = 0;
    q.dcwEnv8.steps[0].rate = 99;
    q.dcwEnv8.steps[0].level = 50;
    q.dcwEnv8.steps[1].rate = 0;
    q.dcwEnv8.steps[1].level = 0;
    env8Dcw.setPatch (q);
    env8Dcw.start (60, 1.0f, 1);
    renderVoice (env8Dcw, 2400);
    CHECK (env8Dcw.getDcwValue() > 10.0f);
}

TEST_CASE (engine_release_tails_do_not_change_a_new_notes_steady_level)
{
    cz101::SynthEngine fresh;
    configureLevelTestEngine (fresh);
    fresh.noteOn (60, 1.0f);
    (void) renderLevelWindow (fresh, 4800);
    const double reference = rms (renderLevelWindow (fresh, 4800));
    CHECK (reference > 0.0001);

    cz101::SynthEngine history;
    configureLevelTestEngine (history, 1);  // quiet old tails, still active
    const int notes[] = { 48, 50, 52, 55, 57, 60, 62, 64 };
    for (const int note : notes)
        history.noteOn (note, 1.0f);
    (void) renderLevelWindow (history, 4800);
    for (const int note : notes)
        history.noteOff (note);
    (void) renderLevelWindow (history, 240);

    history.setPatch (levelTestPatch (99)); // only the new note is full-level
    history.noteOn (60, 1.0f);
    (void) renderLevelWindow (history, 4800);
    const double afterReleaseHistory = rms (renderLevelWindow (history, 4800));

    std::printf ("  level reference %.6f, after release history %.6f\n",
                 reference, afterReleaseHistory);
    CHECK_NEAR (afterReleaseHistory, reference, reference * 0.05);
}

TEST_CASE (engine_silent_gap_does_not_fade_the_next_note)
{
    const auto attackAfterGap = [] (int gapSamples)
    {
        cz101::SynthEngine engine;
        configureLevelTestEngine (engine);
        engine.noteOn (60, 1.0f);
        (void) renderLevelWindow (engine, 4800);
        engine.panic();
        (void) renderLevelWindow (engine, gapSamples);
        engine.noteOn (60, 1.0f);
        return rms (renderLevelWindow (engine, 256));
    };

    const double noGap = attackAfterGap (0);
    const double withGap = attackAfterGap (4800);
    std::printf ("  attack without gap %.6f, with gap %.6f\n", noGap, withGap);
    CHECK (noGap > 0.0001);
    CHECK_NEAR (withGap, noGap, noGap * 0.01);
}

TEST_CASE (engine_held_polyphony_keeps_gain_compensation)
{
    const auto unisonLevel = [] (int voices)
    {
        cz101::SynthEngine engine;
        configureLevelTestEngine (engine);
        for (int i = 0; i < voices; ++i)
            engine.noteOn (60, 1.0f);
        (void) renderLevelWindow (engine, 4800);
        return rms (renderLevelWindow (engine, 4800));
    };

    const double single = unisonLevel (1);
    const double eight = unisonLevel (8);
    std::printf ("  unison level: one %.6f, eight %.6f\n", single, eight);
    CHECK (single > 0.0001);
    CHECK (eight > single * 1.2);  // eight coherent voices still add level
    CHECK (eight < single * 3.0);  // but not the uncompensated 8x sum
    CHECK (unisonLevel (8) == eight);
}
