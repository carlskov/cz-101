#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** Hardware-faithful CZ-101 vibrato LFO, ported from the firmware
    (_apply_vibrato_7c01 in the ajxs disassembly, LFO state at 0x8600).

    The hardware runs one LFO per channel (all voices share channel 0's in
    poly mode), stepped once per "full routine" of the E1 timer interrupt.
    Every note-on restarts the LFO: delay counter = delay word, phase = 0,
    output = 0.

    Per step:
      1. If the delay counter is non-zero it decrements and the output
         stays 0 (no phase advance).
      2. The 16-bit phase advances by the rate word with half-cycle
         clamping: crossing 0x8000 clamps to exactly 0x8000, wrapping past
         0xFFFF clamps to exactly 0. Each half-cycle therefore takes
         ceil(0x8000 / rate) steps, so the cycle length is an exact
         integer number of steps.
      3. The wave shape produces an 8-bit value C and a sign; the output
         is ((C * depthWord) >> 8) << 2 in internal pitch-word units
         (256 units = 1 semitone), added or subtracted from the pitch.

    The delay/rate/depth words derive from the 0-99 UI values with the
    firmware's companding formula (vibrato_value_to_exponential_word_2ced);
    the same words are stored in the patch sysex bytes 6-7, 9-10, 12-13. */
class Lfo
{
public:
    enum Shape { Triangle = 0, Square = 1, SawUp = 2, SawDown = 3 };

    /** Firmware vibrato_value_to_exponential_word_2ced: hi=(b>>4)&7,
        lo=b&0xF; hi==0 -> lo; else ((16+lo)<<(hi-1)) | ((1<<(hi-1))-1).
        Verified against the stored words of all 16 factory presets. */
    static int expWord (int byte) noexcept
    {
        const int b = std::clamp (byte, 0, 255);
        const int hi = (b >> 4) & 7;
        const int lo = b & 0xF;

        if (hi == 0)
            return lo;

        const int k = hi - 1;
        return ((16 + lo) << k) | ((1 << k) - 1);
    }

    static int delayWordForUI (int ui) noexcept { return expWord (std::clamp (ui, 0, 99)); }
    static int rateWordForUI (int ui) noexcept { return expWord (std::clamp (ui, 0, 99) + 1) << 5; }

    static int depthWordForUI (int ui) noexcept
    {
        const int v = std::clamp (ui, 0, 99);
        return v == 99 ? 768 : expWord (v + 1);
    }

    /** LFO step rate in Hz. The E1 timer (ETM1 = 0x0d55) interrupts at
        10 MHz / 3 / 4 / 3413 = 244.16 Hz and the firmware's full routine
        (which steps the LFO) runs every second interrupt.
        Empirically validated against MAME mame0285 audio: Fantastic Piano
        (rate word 3168 -> 22 steps/cycle) vibratos at 5.59 Hz, matching
        122.08 / 22 = 5.55 Hz within measurement error. */
    static constexpr double stepRateHz = 122.08;

    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    /** UI values are the patch's 0-99 vibrato delay/rate/depth knobs and
        the wave shape (0 triangle, 1 square, 2 saw up, 3 saw down). */
    void setPatch (int delayUI, int rateUI, int depthUI, int waveShape) noexcept
    {
        delayWord = delayWordForUI (delayUI);
        rateWord = rateWordForUI (rateUI);
        depthWord = depthWordForUI (depthUI);
        wave = std::clamp (waveShape, 0, 3);
    }

    /** Hardware note-on restart: delay counter, phase and output reset. */
    void noteOn() noexcept
    {
        delayCounter = delayWord;
        phase = 0;
        output = 0;
        negative = false;
        stepAccum = 0.0;
    }

    void reset() noexcept { noteOn(); }

    /** Advance one audio sample, stepping the LFO at stepRateHz. */
    void advance() noexcept
    {
        stepAccum += stepRateHz / sampleRate;

        while (stepAccum >= 1.0)
        {
            stepAccum -= 1.0;
            step();
        }
    }

    /** Current pitch offset in semitones (output word / 256, signed). */
    float semitones() const noexcept
    {
        const float st = (float) output / 256.0f;
        return negative ? -st : st;
    }

    /** Current raw output word (diagnostics/tests). */
    int outputWord() const noexcept { return output; }
    uint32_t phaseWord() const noexcept { return phase; }
    int delayCounterWord() const noexcept { return delayCounter; }

private:
    void step() noexcept
    {
        if (delayCounter > 0)
        {
            --delayCounter;
            output = 0;
            return;
        }

        // Phase advance with half-cycle clamping.
        if (phase < 0x8000)
        {
            phase += (uint32_t) rateWord;
            if (phase >= 0x8000)
                phase = 0x8000;
        }
        else
        {
            phase += (uint32_t) rateWord;
            if (phase >= 0x10000)
                phase = 0;
        }

        negative = phase >= 0x8000;

        const int p2 = (int) ((phase * 2) & 0xFFFF);
        int c = p2 >> 8;

        switch (wave)
        {
            case Square:
                // Unipolar: 0 in the first half, full scale in the second,
                // sign always positive (only ever raises the pitch).
                if (negative)
                {
                    c = 0xFF;
                    negative = false;
                }
                else
                {
                    c = 0;
                }
                break;

            case SawUp:
                if (negative)
                    c = (~c) & 0xFF;
                break;

            case SawDown:
                if (! negative)
                    c = (~c) & 0xFF;
                break;

            default: // Triangle
                if (p2 & 0x8000)
                    c = (int) (((2 * (0xFFFF - p2)) & 0xFFFF) >> 8);
                else
                    c = (int) (((2 * p2) & 0xFFFF) >> 8);
                break;
        }

        output = ((c * depthWord) >> 8) << 2;
    }

    double sampleRate = 48000.0;
    double stepAccum = 0.0;
    int delayWord = 0;
    int rateWord = 32;
    int depthWord = 0;
    int wave = Triangle;
    uint32_t phase = 0;
    int delayCounter = 0;
    int output = 0;
    bool negative = false;
};

} // namespace cz101
