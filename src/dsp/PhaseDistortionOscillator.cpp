#include "PhaseDistortionOscillator.h"

namespace cz101
{
namespace
{
// Sum of 1/h^2 for h = 1, 3, ..., 15: normalises the truncated triangle series.
constexpr double triangleSum = 1.0 + 1.0 / 9.0 + 1.0 / 25.0 + 1.0 / 49.0
                             + 1.0 / 81.0 + 1.0 / 121.0 + 1.0 / 169.0 + 1.0 / 225.0;
constexpr double twoPi = 6.283185307179586;
} // namespace

void PhaseDistortionOscillator::buildTable (Table& table) noexcept
{
    // One period of a band-limited triangle: its 1/n^2 Fourier series. Cutting
    // the series after eight harmonics rounds the triangle's corners slightly,
    // which is what keeps the table free of the buzz a hard corner would give
    // when it is read with linear interpolation.
    const double normaliser = 0.5 / triangleSum;

    for (int i = 0; i < tableSize; ++i)
    {
        const double ph = (double) i / (double) tableSize;
        double value = 0.0;

        for (int h = 1; h <= 15; h += 2)
        {
            const double sign = ((h / 2) % 2 == 0) ? 1.0 : -1.0;
            value += sign * std::sin ((double) h * twoPi * ph) / ((double) h * (double) h);
        }

        table[(size_t) i] = (float) (value * normaliser);
    }

    table[(size_t) tableSize] = table[0];   // seamless interpolation wrap
}

const PhaseDistortionOscillator::Table& PhaseDistortionOscillator::sharedTable()
{
    static const Table table = []
    {
        Table t {};
        buildTable (t);

        // DCW 0 must give a sine with the same RMS as a peak-0.5 sine; the
        // truncated triangle's RMS is a little lower, so scale it up.
        constexpr float sineRms = 0.35355339f;      // 0.5 / sqrt(2)
        constexpr float triangleRms = 0.28867513f;  // 0.5 / sqrt(3)
        const float scale = sineRms / triangleRms;

        for (auto& s : t)
            s *= scale;

        return t;
    }();

    return table;
}

} // namespace cz101
