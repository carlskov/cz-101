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
        int wave = 0;    // mathematical: 0-2 (saw/sqr/pls); uPD933: 0-7 (chip case, identity with patch code)
        int dcw = 0;     // 0..99 phase distortion
        int window = 0;  // 0..7 window function (uPD933 mode only)
        int wave2 = 0;   // second waveform for cycle alternation (uPD933 mode)
        bool wave2Present = false; // true = alternate wave/wave2 each cycle (hardware bit)
    };

    Line line1 { 0, 0, 0 };
    Line line2 { 1, 0, 0 };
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
    int pitchEnv = 0;       // 0..99 DCO env LEVEL in hardware units (0 = off):
                            // <64 fine = level/16 st, >=64 coarse = (level-60)*2 st
                            // (66 = +1 octave); see pitchmath::dcoLevelToSemitones
    int pitchEnvDir = 0;    // 0 = down, 1 = up (extension: hardware derives the
                            // direction from the step sequence)
    int pitchEnvRate = 0;   // 0..99 DCO env RATE: sweep speed, 0 = slow, 99 = fast

    // Mix / misc
    int modLevel = 0;       // 0 = off, else ring modulation depth
    int noiseLevel = 0;     // 0 = off, else noise level
    int detuneCoarse = 0;   // signed integer semitones (hardware byte 3:
                            // octave*12 + note, UI range 0-47, polarity sign)
    float detuneFineSemis = 0.0f; // signed fine detune in semitones
                            // (hardware byte 2 / 256, 8.8 fixed point)
    int line1Mod = 0;       // line-1 modulation bits (byte 15 & 0x3C):
                            // ring 0x20, pitch-mod enable 0x10,
                            // pitch-mod noise source 0x08, mute 0x04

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
            bool directionDown = false; // hardware direction bit (rate byte bit 7)
        };

        Step steps[8];
        int endStep = 7;      // 0-7: last active step
        int sustainStep = -1; // -1 = none, 0-7 = hold here until note-off
        int keyFollowScale = 0; // raw patch KF scale byte (drives hardware KF offsets)
        int kind = 0;         // 0=DCA, 1=DCW, 2=DCO (drives stored-value conversions)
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
    /** Hardware tuning: the uPD933 pitch table is built around A4 = 442 Hz
        (MAME upd933.cpp: "A4 is note 62, 442 Hz"; firmware note = MIDI - 7). */
    inline double noteToHz (int note) noexcept
    {
        return 442.0 * std::pow (2.0, (double) (note - 69) / 12.0);
    }

    /** Hardware DCO envelope LEVEL (UI 0-99) to pitch offset in semitones.
        Below 64 the level is in fine units (level/16 st, 6.25 cents per
        unit); from 64 it is in coarse units ((level-60)*2 st), so 66 = +1
        octave and 72 = +2. Matches the firmware storedLevel conversion
        (u<64 ? u : u+4, stored bit 6 = coarse-units flag) and the chip
        target shifts in EnvelopeGenerator8::fixedTarget. */
    inline double dcoLevelToSemitones (int level) noexcept
    {
        const int l = std::clamp (level, 0, 99);
        return l < 64 ? (double) l / 16.0 : (double) (l - 60) * 2.0;
    }

    /** DCW value after the key follow has been applied. Hardware KEY FOLLOW
        is an unsigned amount 0-9 and always moves the waveform toward a pure
        sine as the notes rise (the manual's fixed direction). */
    inline float dcwForNote (int dcw, int keyFollow, int note) noexcept
    {
        const float perSemitone = -0.5f * (float) keyFollow / 9.0f;
        return std::clamp ((float) dcw + perSemitone * (float) (note - 60), 0.0f, 99.0f);
    }

    /** Hardware key-follow scaling curve (firmware key_follow_scaling_curve_03c1,
        61 entries). Index = clamp(firmwareNote - 29, 0, 60) where
        firmwareNote = midiNote - 7. */
    inline int keyFollowCurve (int index) noexcept
    {
        static const unsigned char curve[61] = {
            0, 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8,
            9, 10, 11, 11, 12, 13, 14, 15, 17, 18, 19, 20, 22, 23, 25, 27,
            29, 31, 33, 35, 37, 40, 42, 45, 48, 51, 54, 58, 61, 65, 69, 74,
            78, 83, 89, 94, 100, 106, 113, 120, 127
        };
        return curve[std::clamp (index, 0, 60)];
    }

    /** Hardware key-follow offset for a note and a patch KF scale byte:
        high_byte(curve[index] * scale) — firmware _calc_key_follow_717b.
        Used for the DCA rate offset (+) and DCW level offset (-). */
    inline int keyFollowOffset (int midiNote, int scale) noexcept
    {
        const int index = std::clamp (midiNote - 36, 0, 60); // (midiNote - 7) - 29
        return (keyFollowCurve (index) * std::max (scale, 0)) >> 8;
    }
}

} // namespace cz101
