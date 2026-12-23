#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** Hardware-accurate model of one NEC uPD933 "Phase Distortion" voice.

    Based on MAME's behavioural model (src/devices/sound/upd933.cpp by Devin
    Acker), extracted in synthcores/cores/cz101/ref/upd933_ref.cpp.

    The uPD933 has a single 2048-entry raised-cosine table. All eight CZ
    waveforms are derived from it by piecewise-linear phase warping around a
    pivot point set by the DCW (phase distortion) amount. Eight window
    functions shape the result further. This is fundamentally different from
    the mathematical phi^(1+4c^2) approximation used in PhaseDistortionOscillator.

    Key hardware constants:
      - Phase accumulator: 32-bit, pos = bits[20..30] (11 bits, 0..0x7ff)
      - Wave select: bit 31 (alternates wave[0]/wave[1] each cycle)
      - DCW: 11-bit value, pivot = 0x400 - dcw
      - Sample rate: 40 kHz (112 clocks at 4.48 MHz)
*/
class Upd933Oscillator
{
public:
    static constexpr int tableSize = 0x800;          // 2048 entries
    static constexpr int phaseBits = 11;
    static constexpr int phaseMask = 0x7ff;
    static constexpr int pivotCenter = 0x400;

    enum class Wave : int
    {
        Saw        = 0,
        Square     = 1,
        Pulse      = 2,
        Silent     = 3,   // undocumented: phase stays 0 (MAME mame0285)
        DoubleSine = 4,
        SawPulse   = 5,
        Resonance  = 6,
        DoublePulse = 7   // undocumented
    };

    enum class Window : int
    {
        None        = 0,
        Ramp        = 1,
        Triangle    = 2,
        SecondHalf  = 3,
        FirstHalf   = 4,
        InvTriangle = 5,
        InvTriangle2 = 6,
        InvTriangle3 = 7
    };

    Upd933Oscillator() = default;

    static void initialise();

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase - std::floor (startPhase);
    }

    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    /** One sample output.

        @param freqHz     Frequency in Hz
        @param wave0      Waveform for even cycles (0-7)
        @param wave1      Waveform for odd cycles (0-7), set equal to wave0 for steady
        @param window     Window function (0-7)
        @param dcw        Phase distortion amount, 0.0 (sine) to 1.0 (hardware max 1016)
        @param volume     Volume, 0.0 to 1.0 (exponential curve applied internally)
        @returns          Bipolar sample, nominally -1.0 to +1.0
    */
    inline float process (double freqHz, int wave0, int wave1, int window,
                          float dcw, float volume) noexcept
    {
        // Phase accumulator: 0.0 to 2.0 (two cycles, wave alternates each cycle)
        const int cyclePos = (int) (phase * (double) tableSize) & phaseMask;
        const int waveSel = ((int) phase) & 1;
        const int wave = (waveSel == 0 ? wave0 : wave1) & 7;

        // Hardware dcw_limit: higher notes get less distortion to prevent
        // aliasing. The chip always runs at 40 kHz internally:
        //   dcw_limit = 0x400 - min(0x400, step >> 18)
        //   step = 2^20 * freq * 0x800 / 40000  =>  step >> 18 = freq * 8192/40000
        // (independent of the output sample rate — this is the chip's own
        // anti-aliasing limit, so we use the hardware's fixed 40 kHz formula).
        const double stepShifted = freqHz * (8192.0 / 40000.0);
        const int dcwLimit = pivotCenter - (int) std::min ((double) pivotCenter, stepShifted);

        // DCW: 0.0-1.0 maps to the hardware envelope range 0-1016
        // (level7 << 3 at target), limited by frequency. pivot = 0x400 - dcw
        // stays >= 8 because dcw <= 1016.
        const int dcwHw = std::min ((int) (dcw * 1016.0f), dcwLimit);
        const int pivot = std::max (8, pivotCenter - dcwHw);

        // Waveform phase warping (hardware algorithm)
        const int warpedPhase = warpPhase (cyclePos, wave, pivot, dcwHw);

        // Read cosine table (normalized to -1..+1)
        float sample = cosineTable()[(size_t) warpedPhase];

        // Window function. Wave 3 (silent, undocumented) skips windowing:
        // on the hardware the window multiplies the unipolar cosine value,
        // which is 0 at phase 0, so case 3 outputs only the constant
        // centering offset regardless of window (MAME mame0285 upd933.cpp).
        if (wave != 3)
        {
            const int win = computeWindow (cyclePos, window & 7);
            if (win != 0)
                sample *= (float) (tableSize - win) / (float) tableSize;
        }

        // Volume (exponential curve from hardware)
        sample *= volumeCurve (volume);

        // Advance phase (2.0 = two full cycles before wrap)
        phase += freqHz / sampleRate;
        if (phase >= 2.0)
            phase -= 2.0;

        return sample;
    }

    double getPhase() const noexcept { return phase; }
    void setPhase (double p) noexcept
    {
        phase = p - std::floor (p / 2.0) * 2.0;
        if (phase < 0.0) phase += 2.0;
    }

    /** Hardware waveform names for display. */
    static const char* waveName (int wave) noexcept
    {
        static const char* names[] = {
            "SAW", "SQR", "PLS", "---", "DBL", "S/P", "RES", "DBL-P"
        };
        return names[wave & 7];
    }

    /** Hardware window names for display. */
    static const char* windowName (int window) noexcept
    {
        static const char* names[] = {
            "---", "RAMP", "TRI", "2ND", "1ST", "ITRI", "ITR2", "ITR3"
        };
        return names[window & 7];
    }

    /** Piecewise-linear phase warping — the heart of CZ phase distortion.

        All eight algorithms are direct ports from upd933_ref.cpp update().
        pos is 0..0x7ff, pivot is 0..0x400, dcwHw is 0..0x400.
        Returns warped phase 0..0x7ff for cosine table lookup.

        Public for testing against the MAME reference model.
    */
    static int warpPhase (int pos, int wave, int pivot, int dcwHw) noexcept
    {
        int phase = 0;

        switch (wave)
        {
            case 0: // SAW
                if (pos < pivot)
                    phase = pos * 0x400 / pivot;
                else
                    phase = 0x400 + (pos - pivot) * 0x400 / (0x800 - pivot);
                break;

            case 1: // SQUARE
                if ((pos & 0x3ff) < pivot)
                    phase = (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x3ff;
                phase |= (pos & 0x400);
                break;

            case 2: // PULSE
                if (pos < pivot * 2)
                    phase = pos * 0x800 / (pivot * 2);
                else
                    phase = 0x7ff;
                break;

            case 3: // SILENT (undocumented) — phase stays 0 (MAME mame0285)
                phase = 0;
                break;

            case 4: // DOUBLE SINE
                if (pos < pivot)
                    phase = pos * 0x800 / pivot;
                else
                    phase = (pos - pivot) * 0x800 / (0x800 - pivot);
                break;

            case 5: // SAW/PULSE
                if (pos < 0x400)
                    phase = pos;
                else if (pos < (pivot + 0x400))
                    phase = 0x400 + (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x7ff;
                break;

            case 6: // RESONANCE (frequency multiplier by DCW, hardsync)
                phase = (pos + ((pos * dcwHw) >> 6)) & 0x7ff;
                break;

            case 7: // DOUBLE PULSE (undocumented)
                if ((pos & 0x3ff) < pivot)
                    phase = (pos & 0x3ff) * 0x400 / pivot;
                else
                    phase = 0x7ff;
                break;
        }

        return phase & 0x7ff;
    }

    /** Window function computation. Returns 0..0x7ff (0 = no windowing).
        Public for testing against the MAME reference model. */
    static int computeWindow (int pos, int window) noexcept
    {
        switch (window)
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

    /** Exponential volume curve matching the hardware's volume table.

        Hardware: volume[i] = 2^(12 + i/0x1ff) for i in 1..0x1ff, volume[0] = 0
        Normalized: 2^(i/0x1ff - 1) maps 0.0->0.0, 1.0->1.0
        Public for testing against the MAME reference model.
    */
    static float volumeCurve (float vol) noexcept
    {
        if (vol <= 0.0f) return 0.0f;
        if (vol >= 1.0f) return 1.0f;
        // Hardware uses 9-bit volume index (0..0x1ff)
        const float idx = vol * 511.0f;
        return std::pow (2.0f, idx / 511.0f - 1.0f);
    }

    /** The raised cosine table, normalized to -1.0..+1.0.

        Hardware: cosine[i] = 0xfff * (1 - cos(2π*i/0x7ff)) / 2  (0..0xfff)
        Normalized: (cosine[i] - 0x800) / 0x800  (-1.0..+1.0)
        Public for testing against the MAME reference model.
    */
    static const std::array<float, tableSize>& cosineTable()
    {
        static const auto table = []
        {
            std::array<float, tableSize> t {};
            constexpr double twoPi = 6.283185307179586;
            for (int i = 0; i < tableSize; ++i)
            {
                // Hardware formula: 0xfff * (1 - cos(2π*i/0x7ff)) / 2
                const double hw = 4095.0 * (1.0 - std::cos (twoPi * (double) i / 2047.0)) / 2.0;
                // Normalize: center at 0x800 (2048), scale to -1..+1
                t[(size_t) i] = (float) ((hw - 2048.0) / 2048.0);
            }
            return t;
        }();
        return table;
    }

    double phase = 0.0;       // 0.0 to 2.0 (two cycles, wave alternates)
    double sampleRate = 48000.0;
};

} // namespace cz101
