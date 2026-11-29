#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** The single oscillator core behind every CZ waveform.

    A CZ waveform is a band-limited triangle read with a *distorted* phase:
    `index = phi^(1 + 4c^2)`, with `c = amount / 99`. At c = 0 the read is a
    sine; as c increases the sine is bent towards a saw/square (the "wave
    level"); at c = 1 the mapping is phi^5, the classic CZ shape. The square
    and pulse shapes are made by adding phase-shifted copies, as on the
    instrument.

    Because the distortion only moves the read pointer inside one cycle, every
    partial remains a whole multiple of the fundamental - the output is
    band-limited at any distortion amount, with no oversampling.
*/
class PhaseDistortionOscillator
{
public:
    static constexpr int tableSize = 4096;
    using Table = std::array<float, tableSize + 1>;

    enum class Wave { Saw = 0, Square = 1, Pulse = 2 };

    /** Relative loudness of the three shapes at the same wave level. */
    static constexpr float waveGain (Wave wave) noexcept
    {
        return wave == Wave::Saw ? 0.5f : (wave == Wave::Square ? 0.354f : 0.177f);
    }

    /** Fills a table with one period of the band-limited triangle. */
    static void buildTable (Table& table) noexcept;

    /** Builds and normalises the shared table (call once before rendering). */
    static void initialise() { (void) sharedTable(); }

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase - std::floor (startPhase);
    }

    void setSmoothing (double cutoffHz, double sampleRate) noexcept
    {
        smoothingCoeff = (float) (1.0 - std::exp (-6.283185307179586 * cutoffHz / sampleRate));
    }

    void primeAmount (float amount) noexcept
    {
        smoothedAmount = std::clamp (amount, 0.0f, 99.0f);
    }

    static float exponentForAmount (float amount) noexcept
    {
        const float c = amount * (1.0f / 99.0f);
        return 1.0f + 4.0f * c * c;
    }

    /** One sample of a line, with its own phase distortion and level. */
    inline float process (double frequencyHz, float amount, Wave wave, float gain, double sampleRate) noexcept
    {
        smoothedAmount += smoothingCoeff * (amount - smoothedAmount);
        const auto* table = sharedTable().data();
        const float exponent = exponentForAmount (smoothedAmount);

        const float sawValue = readSine (table, phase, exponent);
        float value = sawValue;

        if (wave == Wave::Square)
            value = 0.5f * (sawValue + readSine (table, wrap (phase + 0.5), exponent));
        else if (wave == Wave::Pulse)
            value = 0.5f * (sawValue + readSine (table, wrap (phase + 0.5), exponent))
                  + 0.25f * readSine (table, wrap (phase + 0.25), exponent);

        advance (frequencyHz, sampleRate);
        return value * gain;
    }

    /** One sample of a line which does not distort itself but is read at the
        phase of the shared carrier, so the carrier's distortion shapes it. */
    inline float processAtCarrierPhase (float gain, double frequencyHz, double sampleRate) noexcept
    {
        const float value = gain * readSine (sharedTable().data(), phase,
                                             exponentForAmount (smoothedAmount));
        advance (frequencyHz, sampleRate);
        return value;
    }

    void setAmount (float amount) noexcept
    {
        smoothedAmount = std::clamp (amount, 0.0f, 99.0f);
    }

    void advance (double frequencyHz, double sampleRate) noexcept
    {
        phase += frequencyHz / sampleRate;

        if (phase >= 1.0)
            phase -= std::floor (phase);
    }

    double getPhase() const noexcept { return phase; }
    void setPhase (double p) noexcept { phase = p - std::floor (p); }

private:
    static double wrap (double p) noexcept { return p >= 1.0 ? p - 1.0 : p; }

    static inline float lookup (const float* table, double position) noexcept
    {
        const int i0 = (int) position;
        const int i1 = i0 >= tableSize ? tableSize : i0 + 1;
        const float f = (float) (position - (double) i0);
        return table[i0] + f * (table[i1] - table[i0]);
    }

    static inline float readSine (const float* table, double ph, float exponent) noexcept
    {
        const int64_t index = (int64_t) (std::pow (ph, (double) exponent) * (double) tableSize);
        return lookup (table, index > tableSize ? (double) tableSize : (double) index);
    }

    static const Table& sharedTable();

    double phase = 0.0;
    float smoothedAmount = 0.0f;

    float smoothingCoeff = 0.2f;
};

} // namespace cz101
