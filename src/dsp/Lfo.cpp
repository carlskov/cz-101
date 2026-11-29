#include "Lfo.h"

namespace cz101
{
float Lfo::next (int vibratoDelay) noexcept
{
    phase += rate / sampleRate;

    while (phase >= 1.0)
        phase -= 1.0;

    float fade = 1.0f;

    if (vibratoDelay > 0)
    {
        const double delaySamples = delaySeconds (vibratoDelay) * sampleRate;
        const double fadeSamples = std::max (1.0, delaySamples * 0.5);
        fade = (float) std::clamp (((double) delayCounter - delaySamples) / fadeSamples, 0.0, 1.0);
        fade = fade * fade * (3.0f - 2.0f * fade);
    }

    ++delayCounter;

    const double tri = phase < 0.5 ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase);
    const double shape = squareWave ? (phase < 0.5 ? 1.0 : -1.0) : tri;
    return (float) shape * fade;
}

} // namespace cz101
