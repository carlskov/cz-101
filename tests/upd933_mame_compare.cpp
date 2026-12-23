#include "dsp/Upd933Oscillator.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

// MAME reference formulas extracted from docs/reference/upd933_ref.cpp
// These are the authoritative hardware behavior (Devin Acker's MAME model).

namespace mame_ref
{
    constexpr int TABLE_SIZE = 0x800;
    constexpr int PIVOT_CENTER = 0x400;

    // MAME: cosine[i] = 0xfff * (1 - cos(2*pi*i/0x7ff)) / 2  (0..4095)
    int cosine (int i)
    {
        return (int) (4095.0 * (1.0 - std::cos (2.0 * M_PI * i / 2047.0)) / 2.0);
    }

    // MAME phase warping from update() — matches upd933_ref.cpp and verified
    // byte-for-byte against MAME mame0285 src/devices/sound/upd933.cpp.
    // Case 3 is "silent (undocumented)": `break` leaves phase = 0, so the
    // chip outputs a constant (the centering offset), not a double sine.
    int warpPhase (int pos, int wave, int pivot, int dcw)
    {
        int phase = 0;
        switch (wave & 7)
        {
            case 0:
                if (pos < pivot)
                    phase = pos * 0x400 / pivot;
                else
                    phase = 0x400 + (pos - pivot) * 0x400 / (0x800 - pivot);
                break;
            case 1:
                if ((pos & 0x3ff) < pivot)
                    phase = (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x3ff;
                phase |= (pos & 0x400);
                break;
            case 2:
                if (pos < pivot * 2)
                    phase = pos * 0x800 / (pivot * 2);
                else
                    phase = 0x7ff;
                break;
            case 3:
                // Silent (undocumented) — verified in MAME mame0285
                // upd933.cpp: case 3 does `break`, phase stays 0.
                break;
            case 4:
                if (pos < pivot)
                    phase = pos * 0x800 / pivot;
                else
                    phase = (pos - pivot) * 0x800 / (0x800 - pivot);
                break;
            case 5:
                if (pos < 0x400)
                    phase = pos;
                else if (pos < (pivot + 0x400))
                    phase = 0x400 + (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x7ff;
                break;
            case 6:
                phase = pos + ((pos * dcw) >> 6);
                phase &= 0x7ff;
                break;
            case 7:
                if ((pos & 0x3ff) < pivot)
                    phase = (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x7ff;
                break;
        }
        return phase & 0x7ff;
    }

    // MAME window function from update() — verbatim from upd933_ref.cpp lines 347-370.
    int computeWindow (int pos, int window)
    {
        switch (window & 7)
        {
            case 0: return 0;
            case 1: return pos;
            case 2:
            {
                int w = (pos & 0x3ff) * 2;
                if (pos < 0x400)
                    w ^= 0x7fe;
                return w;
            }
            case 3:
                if (pos >= 0x400)
                    return (pos & 0x3ff) * 2;
                return 0;
            case 4:
                if (pos < 0x400)
                    return pos * 2;
                return 0x7ff;
            default:
                return (0x3ff ^ (pos & 0x3ff)) * 2;
        }
    }
}

int main()
{
    int errors = 0;
    int total = 0;

    printf ("=== uPD933 MAME Reference Comparison ===\n\n");

    // ---- 1. Cosine table comparison ----
    printf ("1. Cosine table (2048 entries)...\n");
    {
        int mismatches = 0;
        const auto& ourTable = cz101::Upd933Oscillator::cosineTable();

        for (int i = 0; i < mame_ref::TABLE_SIZE; ++i)
        {
            const int mameVal = mame_ref::cosine (i);  // 0..4095
            // Ours is normalized to -1..+1. Scale back: (norm + 1) * 2048 = 0..4096
            const int ourVal = (int) std::lround ((ourTable[(size_t) i] + 1.0f) * 2048.0f);

            if (std::abs (mameVal - ourVal) > 1)
            {
                if (mismatches < 5)
                    printf ("  MISMATCH i=%d: mame=%d ours=%d diff=%d\n",
                            i, mameVal, ourVal, mameVal - ourVal);
                ++mismatches;
            }
            ++total;
        }
        if (mismatches == 0)
            printf ("  OK — all 2048 entries match (±1 rounding)\n");
        else
        {
            printf ("  FAIL — %d/%d mismatches\n", mismatches, mame_ref::TABLE_SIZE);
            errors += mismatches;
        }
    }

    // ---- 2. Phase warping comparison ----
    printf ("\n2. Phase warping (8 waves x 10 pivots x 2048 positions = 163,840 checks)...\n");
    {
        int mismatches = 0;
        const int pivots[] = { 1, 64, 128, 256, 384, 512, 640, 768, 896, 1024 };
        constexpr int numPivots = sizeof (pivots) / sizeof (pivots[0]);

        for (int wave = 0; wave < 8; ++wave)
        {
            int waveMismatches = 0;
            for (int p = 0; p < numPivots; ++p)
            {
                const int pivot = pivots[p];
                const int dcw = mame_ref::PIVOT_CENTER - pivot;

                for (int pos = 0; pos < mame_ref::TABLE_SIZE; ++pos)
                {
                    const int mamePhase = mame_ref::warpPhase (pos, wave, pivot, dcw);
                    const int ourPhase = cz101::Upd933Oscillator::warpPhase (pos, wave, pivot, dcw);

                    if (mamePhase != ourPhase)
                    {
                        if (waveMismatches < 3)
                            printf ("  Wave %d pivot=%d pos=%d: mame=%d ours=%d\n",
                                    wave, pivot, pos, mamePhase, ourPhase);
                        ++waveMismatches;
                    }
                    ++total;
                }
            }
            if (waveMismatches > 0)
            {
                printf ("  Wave %d (%s): %d mismatches\n",
                        wave, cz101::Upd933Oscillator::waveName (wave), waveMismatches);
                mismatches += waveMismatches;
            }
            else
            {
                printf ("  Wave %d (%s): OK\n",
                        wave, cz101::Upd933Oscillator::waveName (wave));
            }
        }
        if (mismatches > 0)
            errors += mismatches;
    }

    // ---- 3. Window function comparison ----
    printf ("\n3. Window functions (8 windows x 2048 positions = 16,384 checks)...\n");
    {
        int mismatches = 0;

        for (int window = 0; window < 8; ++window)
        {
            int winMismatches = 0;
            for (int pos = 0; pos < mame_ref::TABLE_SIZE; ++pos)
            {
                const int mameWin = mame_ref::computeWindow (pos, window);
                const int ourWin = cz101::Upd933Oscillator::computeWindow (pos, window);

                if (mameWin != ourWin)
                {
                    if (winMismatches < 3)
                        printf ("  Win %d pos=%d: mame=%d ours=%d\n",
                                window, pos, mameWin, ourWin);
                    ++winMismatches;
                }
                ++total;
            }
            if (winMismatches > 0)
            {
                printf ("  Window %d (%s): %d mismatches\n",
                        window, cz101::Upd933Oscillator::windowName (window), winMismatches);
                mismatches += winMismatches;
            }
            else
            {
                printf ("  Window %d (%s): OK\n",
                        window, cz101::Upd933Oscillator::windowName (window));
            }
        }
        if (mismatches > 0)
            errors += mismatches;
    }

    // ---- 4. Volume curve comparison ----
    printf ("\n4. Volume curve (512 steps)...\n");
    {
        // MAME: volume[i] = 4096 * 2^(i/511) for i in 1..511, volume[0] = 0
        // Used as: sample = (sample * volume[i]) >> 12, then sample -= volume[i] / 2
        // Effective AC gain: volume[i] / 4096 = 2^(i/511)
        //
        // Ours: volumeCurve(vol) = 2^(vol - 1) for vol in 0..1
        // At vol = i/511: 2^(i/511 - 1) = 2^(i/511) / 2
        //
        // These differ by a factor of 2. MAME's gain at max is 2.0 (2^(511/511)).
        // Ours at max is 1.0 (2^(1-1)).
        // This is an intentional normalization difference — ours maps 0..1 to 0..1,
        // MAME maps 0..511 to 0..2 (with DC centering subtracted separately).

        int mismatches = 0;
        for (int i = 1; i < 512; ++i)
        {
            const double mameGain = std::pow (2.0, (double) i / 511.0);  // 2^(i/511)
            const float ourVol = (float) i / 511.0f;
            const float ourGain = cz101::Upd933Oscillator::volumeCurve (ourVol);

            // Our gain should be mameGain / 2 (different normalization)
            const double expectedOur = mameGain / 2.0;
            if (std::abs ((double) ourGain - expectedOur) > 0.001)
            {
                if (mismatches < 5)
                    printf ("  i=%d: mame_gain=%.4f ours=%.4f expected=%.4f\n",
                            i, mameGain, ourGain, expectedOur);
                ++mismatches;
            }
            ++total;
        }
        if (mismatches == 0)
            printf ("  OK — matches MAME with 2x normalization difference (intentional)\n");
        else
        {
            printf ("  FAIL — %d mismatches\n", mismatches);
            errors += mismatches;
        }
    }

    // ---- Summary ----
    printf ("\n=== Summary ===\n");
    printf ("Total checks: %d\n", total);
    printf ("Errors: %d\n", errors);

    if (errors == 0)
        printf ("\nPASS — core math matches MAME reference\n");
    else
        printf ("\nFAIL — %d discrepancies\n", errors);

    return errors > 0 ? 1 : 0;
}
