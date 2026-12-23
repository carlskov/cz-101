#pragma once

#include <algorithm>
#include <cmath>

namespace cz101
{
/** A single CZ-101 patch in the units printed on the instrument.

    The tone section is two "lines". Each line's sine is phase distorted by its
    own DCW amount and the lines are summed, which yields the eight CZ
    waveforms: saw, square, pulse, double sine and their "sine"/resonant
    variants. Time and level parameters use the 0-99 printed range.

    When useUpd933 is true, the uPD933-accurate oscillator is used: all 8
    waveforms (0-7) and 8 window functions (0-7) are available, matching the
    real chip's piecewise-linear phase warping. When false, the mathematical
    approximation (3 waveforms, phi^(1+4c^2)) is used.
*/
struct Patch
{
    struct Line
    {
        int wave = 0;    // mathematical: 0-2 (saw/sqr/pls); uPD933: 0-7 (all CZ waves)
        int level = 99;  // 0..99 wave level
        int dcw = 0;     // 0..99 phase distortion
        int window = 0;  // 0..7 window function (uPD933 mode only)
    };

    Line line1 { 0, 99, 0, 0 };
    Line line2 { 1, 99, 0, 0 };
    bool resonance = false;
    bool useUpd933 = true;   // true = uPD933 chip model (default), false = mathematical approximation

    // DCA (volume) envelope. Rate values are CZ slope angles: 99 = fastest.
    int dcaAttack = 99, dcaDecay = 69, dcaSustain = 60, dcaRelease = 59;
    int dcaKeyFollow = 0;   // 0..9, shortens the envelope as notes rise
    int dcaVelocity = 1;    // 0..3

    // DCW (timbre) envelope. Rate values are CZ slope angles: 99 = fastest.
    int dcwValue = 99;      // initial phase distortion
    int dcwAttack = 99, dcwDecay = 39, dcwSustain = 20, dcwRelease = 59;
    int dcwKeyFollow = 0;   // 0..9, high notes move toward a pure sine
    int dcwEnd = 0;         // 0..99 level the DCW envelope settles on

    // Pitch modulation
    int vibrato = 0;        // 0..99 depth (0 = off)
    int vibratoRate = 60;   // 0..99 LFO speed, exponential 0.9..15 Hz
    int vibratoDelay = 30;  // 0..99
    int vibratoWave = 0;    // 0 = triangle, 1 = square, 2 = saw up, 3 = saw down
    int pitchEnv = 0;       // 0..99 one-shot pitch sweep speed (0 = off)
    int pitchEnvDir = 0;    // 0 = down, 1 = up

    // Mix / misc
    int modLevel = 0;       // 0 = off, else ring modulation depth
    int noiseLevel = 0;     // 0 = off, else noise level
    int detune = 50;        // 0..99, 50 = in tune

    // Hardware performance/patch controls
    int octaveRange = 0;    // -1, 0, +1: octave transpose (hw OCTAVE RANGE)
    int lineSelect = 3;     // 0=line1, 1=line2, 2=1+1', 3=1+2' (hw LINE SELECT)

    // ---- 8-stage hardware envelopes ---------------------------------------
    // The real CZ-101 uses 8-step Rate/Level envelopes, not ADSR. When
    // use8StageEnvelopes is true, these take priority over the ADSR fields
    // above. ROM factory presets populate these from the sysex data.
    struct Envelope8Data
    {
        struct Step
        {
            int rate  = 0;   // 0-99 slope angle (99 = fastest)
            int level = 0;   // 0-99 target level
        };

        Step steps[8];
        int endStep = 7;      // 0-7: last active step
        int sustainStep = -1; // -1 = none, 0-7 = hold here until note-off
        bool enabled = false; // true = use 8-stage, false = use ADSR fallback
    };

    Envelope8Data dcaEnv8;   // DCA (amplitude) envelope, line 1
    Envelope8Data dcwEnv8;   // DCW (timbre) envelope, line 1
    Envelope8Data dcoEnv8;   // DCO (pitch) envelope, line 1

    // Line 2 envelopes — the hardware has independent DCA/DCW/DCO per line.
    Envelope8Data dcaEnv8Line2;
    Envelope8Data dcwEnv8Line2;
    Envelope8Data dcoEnv8Line2;

    bool use8StageEnvelopes = false;  // master switch: true = use Envelope8Data
};

namespace pitchmath
{
    inline double noteToHz (int note) noexcept
    {
        return 440.0 * std::pow (2.0, (double) (note - 69) / 12.0);
    }

    /** Detune knob to cents (about +/- 100 cents at the extremes). */
    inline double detuneCents (int detune) noexcept
    {
        const double n = ((double) detune - 50.0) / 50.0;
        return 70.0 * n + 30.0 * n * n * n;
    }

    /** DCW value after the key follow has been applied. Hardware KEY FOLLOW
        is an unsigned amount 0-9 and always moves the waveform toward a pure
        sine as the notes rise (the manual's fixed direction). */
    inline float dcwForNote (int dcw, int keyFollow, int note) noexcept
    {
        const float perSemitone = -0.5f * (float) keyFollow / 9.0f;
        return std::clamp ((float) dcw + perSemitone * (float) (note - 60), 0.0f, 99.0f);
    }
}

} // namespace cz101
