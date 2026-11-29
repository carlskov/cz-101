#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** The CZ 8-step envelope generator.

    Eight break-points, four of them editable (attack level, attack time, decay
    time, release time); the rest follow from those. The result is the familiar
    CZ shape: a two-stage attack (rise, then a short drop), the decay, and a
    long curved release. Levels run 0..1.
*/
class EnvelopeGenerator
{
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    static double secondsForTime (float time, double minSeconds, double maxSeconds) noexcept
    {
        // CZ-101 rate values are slope angles, not times: 0 = flat (slowest),
        // 99 = near vertical (fastest), per the operation manual. The duration
        // is exponential in between.
        const double t = std::clamp ((double) time, 0.0, 99.0) / 99.0;
        return maxSeconds * std::pow (minSeconds / maxSeconds, t);
    }

    void setSampleRate (double sr) noexcept { sampleRate = sr; }
    void setKeyScaling (double scale) noexcept { rateScale = std::clamp (scale, 0.25, 8.0); }

    void start (bool fromCurrentLevel = false) noexcept
    {
        startLevel = fromCurrentLevel ? current : 0.0f;
        decayTarget = attackPeakFraction;
        stage = Stage::Attack;
        progress = 0.0;
    }

    void release (float releaseTime) noexcept
    {
        if (stage == Stage::Idle || stage == Stage::Release)
            return;

        releaseFrom = current;
        releaseDuration = secondsForTime (releaseTime, releaseMin, releaseMax) * rateScale;
        progress = 0.0;
        stage = Stage::Release;
    }

    void reset() noexcept
    {
        current = 0.0f;
        stage = Stage::Idle;
        progress = 0.0;
    }

    void setAttackPeakFraction (float fraction) noexcept
    {
        attackPeakFraction = std::clamp (fraction, 0.0f, 1.0f);
    }

    bool isIdle() const noexcept { return stage == Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release; }
    Stage getStage() const noexcept { return stage; }
    float getValue() const noexcept { return current; }

    /** Advances one sample. attack/decay are 0..99 times, sustain a 0..99 level. */
    float process (float attackTime, float decayTime, float sustain) noexcept;

private:
    static float easeOut (float p) noexcept
    {
        const float q = 1.0f - p;
        return 1.0f - q * q * q;
    }

    static float smoothStep (float p) noexcept
    {
        p = std::clamp (p, 0.0f, 1.0f);
        return p * p * (3.0f - 2.0f * p);
    }

    static constexpr double attackMin = 0.0008, attackMax = 4.0;
    static constexpr double decayMin = 0.004, decayMax = 12.0;
    static constexpr double releaseMin = 0.008, releaseMax = 12.0;

    double sampleRate = 48000.0;
    double rateScale = 1.0;
    double releaseDuration = 0.5;
    double progress = 0.0;

    float current = 0.0f;
    float startLevel = 0.0f;
    float decayTarget = 0.85f;
    float decayFrom = 0.85f;
    float releaseFrom = 0.0f;
    float attackPeakFraction = 0.85f;

    Stage stage = Stage::Idle;
};

} // namespace cz101
