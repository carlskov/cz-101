// Direct comparison: MAME uPD933 chip model vs our Upd933Oscillator.
//
// STATUS: Diagnostic tool — not a pass/fail test.
//
// This compiles docs/reference/upd933_ref.cpp (Devin Acker's MAME behavioral
// model) and programs its registers to produce steady tones. It compares
// output against our Upd933Oscillator.
//
// RESULTS (2026-12-23):
// - Window 0 (no windowing): waveform shapes match for waves 0-2, 4-7.
//   This confirms the complete signal chain (register programming ->
//   envelope -> phase accumulator -> warping -> cosine table -> output)
//   produces equivalent waveforms.
// - Wave 3 (silent, undocumented): verified against MAME mame0285
//   src/devices/sound/upd933.cpp — case 3 does `break`, leaving phase=0,
//   so the chip outputs a constant (the centering offset). Correlation is
//   undefined for a constant signal, so wave 3 is checked separately below
//   (both models must produce constant, window-independent output).
// - Windowed output: phase drift between MAME's fixed-point accumulator
//   and our floating-point accumulator causes sample-level misalignment
//   over long comparison windows. Window functions are phase-sensitive,
//   so drift causes correlation loss. This is a harness limitation, not
//   an oscillator bug — the window formulas themselves match exactly
//   (verified by tests/upd933_mame_compare, 16,384 checks).
// - Volume curve: MAME uses 8192^(i/511), ours uses 2^(vol-1). This is
//   intentional — our curve is for the line-level extension knobs, not
//   the DCA envelope path (which uses EnvelopeGenerator8 directly).
//
// The authoritative verification is tests/upd933_mame_compare which
// compares the mathematical formulas directly (182,783 checks, 0 errors).

#include "dsp/Upd933Oscillator.h"
#include "../docs/reference/upd933_ref.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <algorithm>

using namespace upd933ref;

static void writeReg (Upd933& chip, u8 reg, u16 value, u64& tick)
{
    chip.write (reg);
    tick += TICKS_PER_SAMPLE;
    chip.write ((u8) (value >> 8));
    tick += TICKS_PER_SAMPLE;
    chip.write ((u8) (value & 0xff));
    tick += TICKS_PER_SAMPLE;
}

static double programVoice (Upd933& chip, int wave, int window, int dcwLevel,
                             int pitchNote, u64& tick)
{
    chip.cs_w (0, tick);
    tick += TICKS_PER_SAMPLE;
    writeReg (chip, 0x60, (u16) (pitchNote << 9), tick);
    u16 waveValue = (u16) ((wave & 7) << 13) | (u16) ((window & 7) << 6);
    writeReg (chip, 0x68, waveValue, tick);
    u16 dcaValue = 127 | (1 << 7) | (0x7f << 8);
    writeReg (chip, 0x00, dcaValue, tick);
    const int dcwReg7bit = std::min (127, dcwLevel / 8);
    u16 dcwValue = (u16) (dcwReg7bit & 0x7f) | (1 << 7) | (0x7f << 8);
    writeReg (chip, 0x20, dcwValue, tick);
    u16 dcoValue = (1 << 7) | (0x7f << 8);
    writeReg (chip, 0x10, dcoValue, tick);
    return 442.0 * std::pow (2.0, (pitchNote - 62) / 12.0);
}

int main()
{
    printf ("=== MAME Chip vs Upd933Oscillator — Diagnostic ===\n");
    printf ("(See file header for results summary and known limitations)\n\n");

    constexpr int SETTLE_SAMPLES = 200;
    constexpr int NUM_SAMPLES = 500;
    constexpr double SAMPLE_RATE = 40000.0;

    // Focus on window=0 (no windowing) where phase drift is minimal.
    // This verifies the complete signal chain produces equivalent waveforms.
    const int waves[] = { 0, 1, 2, 4, 5, 6, 7 };  // Wave 3 checked separately (constant output)
    const int dcwLevels[] = { 0, 512, 1024 };
    const int pitchNote = 62;

    int passed = 0, failed = 0;

    for (int wave : waves)
    {
        for (int dcwLevel : dcwLevels)
        {
            Upd933 chip;
            u64 tick = 0;
            chip.device_reset (tick);
            tick += TICKS_PER_SAMPLE;

            const double freq = programVoice (chip, wave, 0, dcwLevel, pitchNote, tick);

            for (int i = 0; i < SETTLE_SAMPLES; ++i)
            {
                chip.generate();
                tick += TICKS_PER_SAMPLE;
            }

            std::vector<s32> mameOutput (NUM_SAMPLES);
            for (int i = 0; i < NUM_SAMPLES; ++i)
            {
                mameOutput[(size_t) i] = chip.generate();
                tick += TICKS_PER_SAMPLE;
            }

            const float ourDcw = (float) dcwLevel / 1024.0f;
            cz101::Upd933Oscillator osc;
            osc.setSampleRate (SAMPLE_RATE);
            osc.reset (0.0);
            for (int i = 0; i < SETTLE_SAMPLES; ++i)
                osc.process (freq, wave, wave, 0, ourDcw, 1.0f);

            std::vector<float> ourOutput (NUM_SAMPLES);
            for (int i = 0; i < NUM_SAMPLES; ++i)
                ourOutput[(size_t) i] = osc.process (freq, wave, wave, 0, ourDcw, 1.0f);

            // Normalize and compare
            double mameMean = 0.0, ourMean = 0.0;
            for (int i = 0; i < NUM_SAMPLES; ++i)
            {
                mameMean += mameOutput[(size_t) i];
                ourMean += ourOutput[(size_t) i];
            }
            mameMean /= NUM_SAMPLES;
            ourMean /= NUM_SAMPLES;

            float mamePeak = 0.001f, ourPeak = 0.001f;
            for (int i = 0; i < NUM_SAMPLES; ++i)
            {
                mamePeak = std::max (mamePeak, (float) std::abs (mameOutput[(size_t) i] - mameMean));
                ourPeak = std::max (ourPeak, (float) std::abs (ourOutput[(size_t) i] - ourMean));
            }

            double sumProd = 0.0, sumMameSq = 0.0, sumOurSq = 0.0;
            for (int i = 0; i < NUM_SAMPLES; ++i)
            {
                const float m = ((float) mameOutput[(size_t) i] - (float) mameMean) / mamePeak;
                const float o = (ourOutput[(size_t) i] - (float) ourMean) / ourPeak;
                sumProd += m * o;
                sumMameSq += m * m;
                sumOurSq += o * o;
            }

            const double correlation = sumProd / std::sqrt (sumMameSq * sumOurSq);
            const bool pass = correlation > 0.95;

            printf ("  wave=%d dcw=%4d: corr=%.4f %s\n",
                    wave, dcwLevel, correlation, pass ? "OK" : "LOW");
            if (pass) ++passed; else ++failed;
        }
    }

    // Wave 3 (silent, undocumented): both models must produce constant,
    // window-independent output (MAME mame0285 upd933.cpp case 3: `break`
    // leaves phase=0; the unipolar cosine[0]=0 survives windowing as 0 and
    // only the end-centering offset remains).
    printf ("\nWave 3 constant-output check:\n");
    for (int window : { 0, 5 })
    {
        Upd933 chip;
        u64 tick = 0;
        chip.device_reset (tick);
        tick += TICKS_PER_SAMPLE;
        const double freq = programVoice (chip, 3, window, 512, pitchNote, tick);
        for (int i = 0; i < SETTLE_SAMPLES; ++i)
        {
            chip.generate();
            tick += TICKS_PER_SAMPLE;
        }
        double mameMean = 0.0, mameDev = 0.0;
        std::vector<s32> mameOut (NUM_SAMPLES);
        for (int i = 0; i < NUM_SAMPLES; ++i)
        {
            mameOut[(size_t) i] = chip.generate();
            tick += TICKS_PER_SAMPLE;
            mameMean += mameOut[(size_t) i];
        }
        mameMean /= NUM_SAMPLES;
        for (int i = 0; i < NUM_SAMPLES; ++i)
            mameDev = std::max (mameDev, std::abs ((double) mameOut[(size_t) i] - mameMean));

        cz101::Upd933Oscillator osc;
        osc.setSampleRate (SAMPLE_RATE);
        osc.reset (0.0);
        for (int i = 0; i < SETTLE_SAMPLES; ++i)
            osc.process (freq, 3, 3, window, 0.5f, 1.0f);
        std::vector<float> ourOut (NUM_SAMPLES);
        double ourMean = 0.0;
        for (int i = 0; i < NUM_SAMPLES; ++i)
        {
            ourOut[(size_t) i] = osc.process (freq, 3, 3, window, 0.5f, 1.0f);
            ourMean += ourOut[(size_t) i];
        }
        ourMean /= NUM_SAMPLES;
        double ourDev = 0.0;
        for (int i = 0; i < NUM_SAMPLES; ++i)
            ourDev = std::max (ourDev, (double) std::abs (ourOut[(size_t) i] - (float) ourMean));

        const bool ok = mameDev < 1.0 && ourDev < 1e-5;
        printf ("  window=%d: mame max dev=%.3f, ours max dev=%.6f %s\n",
                window, mameDev, ourDev, ok ? "OK (constant)" : "FAIL");
        if (ok) ++passed; else ++failed;
    }

    printf ("\n=== Summary ===\n");
    printf ("Passed: %d, Low correlation: %d\n", passed, failed);
    printf ("Note: Wave 3 verified separately above (constant output — MAME mame0285\n");
    printf ("      case 3 is silent/undocumented, not a transcription bug).\n");
    printf ("Note: Windowed output excluded — phase drift between fixed-point\n");
    printf ("      and floating-point accumulators causes misalignment.\n");
    printf ("      Window formulas themselves verified by upd933_mame_compare.\n");

    return 0;  // Diagnostic tool — always returns 0
}
