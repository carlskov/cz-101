#include "EnvelopeGenerator.h"

namespace cz101
{
float EnvelopeGenerator::process (float attackTime, float decayTime, float sustain, float releaseTime) noexcept
{
    const double attackSeconds = secondsForTime (attackTime, attackMin, attackMax) * rateScale;
    const double decaySeconds = secondsForTime (decayTime, decayMin, decayMax) * rateScale;

    // Live release time: recompute duration when the parameter changes mid-release.
    if (releaseTime >= 0.0f && stage == Stage::Release && releaseTime != lastReleaseTime)
    {
        releaseDuration = secondsForTime (releaseTime, releaseMin, releaseMax) * rateScale;
        lastReleaseTime = releaseTime;
    }

    switch (stage)
    {
        case Stage::Idle:
            break;

        case Stage::Attack:
            if (attackSeconds <= 8.0 / sampleRate)
            {
                current = decayTarget;
                decayFrom = current;
                progress = 0.0;
                stage = Stage::Decay;
                break;
            }

            progress += 1.0 / (attackSeconds * sampleRate);
            {
                const float p = (float) std::min (progress, 1.0);

                if (p < 0.5f)
                    current = startLevel + (1.0f - startLevel) * smoothStep (p * 2.0f);   // to peak
                else
                    current = 1.0f - (1.0f - decayTarget) * smoothStep ((p - 0.5f) * 2.0f); // to break-point

                if (p >= 1.0f)
                {
                    current = decayTarget;
                    decayFrom = current;
                    progress = 0.0;
                    stage = Stage::Decay;
                }
            }
            break;

        case Stage::Decay:
        {
            const float sustainLevel = std::clamp (sustain, 0.0f, 99.0f) * (1.0f / 99.0f);

            if (decaySeconds <= 8.0 / sampleRate)
            {
                current = sustainLevel;
                stage = Stage::Sustain;
                break;
            }

            progress += 1.0 / (decaySeconds * sampleRate);
            const float p = (float) std::min (progress, 1.0);
            current = decayFrom + (sustainLevel - decayFrom) * easeOut (p);

            if (p >= 1.0f)
            {
                current = sustainLevel;
                stage = Stage::Sustain;
            }
            break;
        }

        case Stage::Sustain:
            break;

        case Stage::Release:
            if (releaseDuration <= 8.0 / sampleRate)
            {
                current = releaseTarget;
                stage = Stage::Idle;
                break;
            }

            progress += 1.0 / (releaseDuration * sampleRate);
            {
                const float p = (float) std::min (progress, 1.0);
                // Curved tail from releaseFrom toward releaseTarget. For DCA
                // (target 0) this is the classic exponential-ish fade. For DCW
                // (target 1.0) the timbre continues toward dcwEnd instead of
                // snapping back to the initial value.
                current = releaseFrom + (releaseTarget - releaseFrom) * std::pow (p, 0.6f);

                if (p >= 1.0f)
                {
                    current = releaseTarget;
                    stage = Stage::Idle;
                }
            }
            break;
    }

    return current;
}

} // namespace cz101
