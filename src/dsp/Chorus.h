#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace cz101
{
/** Detuned stereo chorus with the CZ's characteristic shimmer: two quadrature
    LFOs and a short base delay. The output is wet only, so the engine can
    spread the two sides hard left/right. */
class Chorus
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept
    {
        buffer.fill (0.0f);
        writePos = 0;
        lfoPhase = 0.0;
    }

    void setAmount (float newAmount) noexcept { amount = std::clamp (newAmount, 0.0f, 1.0f); }

    void process (float in, float& outL, float& outR) noexcept
    {
        lfoPhase += 0.55 / sampleRate;

        if (lfoPhase >= 1.0)
            lfoPhase -= 1.0;

        buffer[(size_t) writePos] = in;

        const double centre = 0.008 * sampleRate;    // 8 ms base delay
        const double depth = 0.0035 * sampleRate;    // +/- 3.5 ms
        const double twoPi = 6.283185307179586;
        const double lfoL = std::sin (twoPi * lfoPhase);
        const double lfoR = std::sin (twoPi * (lfoPhase + 0.25));

        outL = read (centre + depth * lfoL) * amount;
        outR = read (centre + depth * lfoR) * amount;

        writePos = (writePos + 1) % maxDelaySamples;
    }

private:
    float read (double delaySamples) const noexcept
    {
        double readPos = (double) writePos - delaySamples;

        while (readPos < 0.0)
            readPos += (double) maxDelaySamples;

        const int i0 = (int) readPos;
        const int i1 = (i0 + 1) % maxDelaySamples;
        const float f = (float) (readPos - (double) i0);
        return buffer[(size_t) i0] + f * (buffer[(size_t) i1] - buffer[(size_t) i0]);
    }

    static constexpr int maxDelaySamples = 4096;
    std::array<float, maxDelaySamples> buffer {};
    int writePos = 0;
    double sampleRate = 48000.0;
    double lfoPhase = 0.0;
    float amount = 0.35f;
};

} // namespace cz101
