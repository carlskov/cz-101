#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** The vibrato LFO: a free-running triangle, square or saw wave whose depth
    fades in after a per-note delay. */
class Lfo
{
public:
    enum class Shape { Triangle = 0, Square = 1, SawUp = 2, SawDown = 3 };

    static double rateHz (int vibrato) noexcept
    {
        const double t = std::clamp ((double) vibrato, 0.0, 99.0) / 99.0;
        return 0.9 * std::pow (15.0 / 0.9, t);
    }

    static double delaySeconds (int vibratoDelay) noexcept
    {
        const double t = std::clamp ((double) vibratoDelay, 0.0, 99.0) / 99.0;
        return 4.0 * t * t;
    }

    void setSampleRate (double sr) noexcept { sampleRate = sr; }
    void setRate (int vibrato) noexcept { rate = rateHz (vibrato); }
    void setWave (int shape) noexcept { waveShape = (Shape) std::clamp (shape, 0, 3); }
    void reset() noexcept { phase = 0.0; delayCounter = 0; }
    void noteOn() noexcept { delayCounter = 0; }

    float next (int vibratoDelay) noexcept;

private:
    double sampleRate = 48000.0;
    double rate = 5.0;
    double phase = 0.0;
    Shape waveShape = Shape::Triangle;
    int64_t delayCounter = 0;
};

} // namespace cz101
