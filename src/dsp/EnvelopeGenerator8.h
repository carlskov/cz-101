#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** CZ-101 hardware-faithful 8-stage Rate/Level envelope generator.

    The real CZ-101 has 8-step envelopes (not ADSR). Each step has:
      - RATE  (0-99): slope angle — 0 = flat/slow, 99 = near-vertical/fast
      - LEVEL (0-99): target level for this step

    Plus two global settings:
      - END step (0-7): the last active step; the envelope stops here
      - SUSTAIN point (0-7 or none): a step flagged as sustain — the envelope
        holds at this step's level until note-off, then continues to END

    Six envelopes per patch: DCA/DCW/DCO x line 1/line 2. This class handles
    one envelope. Levels are normalized to 0.0-1.0 internally.

    Rate-to-time mapping uses the same exponential curve as the ADSR
    EnvelopeGenerator: rate 99 = fastest, rate 0 = slowest. Step duration is
    proportional to the level change: a step that moves 0->99 takes the full
    secondsForRate() time; a step that moves 50->52 takes ~2% of it.
*/
class EnvelopeGenerator8
{
public:
    enum class Stage { Idle, Running, Sustaining, Release, Done };

    struct Step
    {
        float rate  = 0.0f;   // 0-99
        float level = 0.0f;   // 0-99 (normalized to 0-1 internally)
    };

    // Timing range for a full 0-99 level traversal.
    static constexpr double minSeconds = 0.0008;
    static constexpr double maxSeconds = 4.0;

    /** Time to traverse the full 0-99 level range at the given rate.
        Same exponential curve as EnvelopeGenerator::secondsForTime. */
    static double secondsForRate (float rate) noexcept
    {
        const double t = std::clamp ((double) rate, 0.0, 99.0) / 99.0;
        return maxSeconds * std::pow (minSeconds / maxSeconds, t);
    }

    void setSampleRate (double sr) noexcept { sampleRate = sr; }
    void setKeyScaling (double scale) noexcept { rateScale = std::clamp (scale, 0.25, 8.0); }

    /** Configure the envelope. Levels are 0-99, rates are 0-99.
        endStep: 0-7, the last active step.
        sustainStep: -1 for no sustain, or 0-7 for the sustain hold point. */
    void setSteps (const Step steps[8], int endStep, int sustainStep) noexcept
    {
        for (int i = 0; i < 8; ++i)
        {
            this->steps[i].rate  = std::clamp (steps[i].rate, 0.0f, 99.0f);
            this->steps[i].level = std::clamp (steps[i].level, 0.0f, 99.0f) / 99.0f;
        }
        this->endStep = std::clamp (endStep, 0, 7);
        this->sustainStep = (sustainStep >= 0 && sustainStep <= this->endStep)
                            ? sustainStep : -1;
    }

    void start() noexcept
    {
        currentStep = 0;
        currentLevel = 0.0f;
        stepProgress = 0.0;
        stage = Stage::Running;
        noteOffReceived = false;
        // Begin moving from 0 toward step 0's level.
        beginStep (0);
    }

    void release() noexcept
    {
        if (stage == Stage::Idle || stage == Stage::Done || stage == Stage::Release)
            return;

        noteOffReceived = true;

        // If we're holding at the sustain point, continue to the next step.
        if (stage == Stage::Sustaining)
        {
            stage = Stage::Release;
            if (currentStep < endStep)
                beginStep (currentStep + 1);
            else
                stage = Stage::Done;
        }
        else if (stage == Stage::Running)
        {
            // Continue from current position through remaining steps.
            stage = Stage::Release;
        }
    }

    void reset() noexcept
    {
        currentLevel = 0.0f;
        currentStep = 0;
        stepProgress = 0.0;
        stage = Stage::Idle;
        noteOffReceived = false;
    }

    bool isIdle() const noexcept { return stage == Stage::Idle || stage == Stage::Done; }
    bool isReleasing() const noexcept { return stage == Stage::Release || noteOffReceived; }
    bool isSustaining() const noexcept { return stage == Stage::Sustaining; }
    Stage getStage() const noexcept { return stage; }
    float getValue() const noexcept { return currentLevel; }
    int getCurrentStep() const noexcept { return currentStep; }

    /** Advances one sample. Returns the current level (0.0-1.0). */
    float process() noexcept
    {
        switch (stage)
        {
            case Stage::Idle:
            case Stage::Done:
                return currentLevel;

            case Stage::Sustaining:
                return currentLevel;

            case Stage::Running:
            case Stage::Release:
            {
                // Loop through instant (zero-duration) transitions.
                while (stepDuration <= 0.0
                       && stage != Stage::Done
                       && stage != Stage::Sustaining
                       && stage != Stage::Idle)
                {
                    currentLevel = stepTargetLevel;
                    advanceStep();
                }

                if (stage == Stage::Done || stage == Stage::Sustaining || stage == Stage::Idle)
                    return currentLevel;

                stepProgress += 1.0 / (stepDuration * sampleRate);
                const float p = (float) std::min (stepProgress, 1.0);

                // Linear interpolation between step start and target levels.
                // The hardware uses constant slope (linear rate), not curves.
                currentLevel = stepStartLevel + (stepTargetLevel - stepStartLevel) * p;

                if (p >= 1.0)
                    advanceStep();

                return currentLevel;
            }
        }

        return currentLevel;
    }

private:
    void beginStep (int stepIndex) noexcept
    {
        currentStep = std::clamp (stepIndex, 0, 7);
        stepStartLevel = currentLevel;
        stepTargetLevel = steps[currentStep].level;

        const float levelDiff = std::abs (stepTargetLevel - stepStartLevel);
        const double fullRangeTime = secondsForRate (steps[currentStep].rate) * rateScale;

        // Duration proportional to level change: full 0-1 change takes
        // fullRangeTime, smaller changes take proportionally less time.
        stepDuration = levelDiff * fullRangeTime;
        stepProgress = 0.0;

        // Instant transition for zero level change.
        if (levelDiff < 0.001f || stepDuration <= 8.0 / sampleRate)
        {
            currentLevel = stepTargetLevel;
            stepDuration = 0.0;
        }
    }

    void advanceStep() noexcept
    {
        currentLevel = stepTargetLevel;

        // Check for sustain point (only during note-on).
        if (! noteOffReceived && currentStep == sustainStep && stage == Stage::Running)
        {
            stage = Stage::Sustaining;
            return;
        }

        // Move to next step or finish.
        if (currentStep >= endStep)
        {
            stage = Stage::Done;
            return;
        }

        beginStep (currentStep + 1);

        // If we were releasing and hit the end, we're done.
        if (stage == Stage::Release && currentStep > endStep)
            stage = Stage::Done;
    }

    Step steps[8];
    int endStep = 7;
    int sustainStep = -1;

    double sampleRate = 48000.0;
    double rateScale = 1.0;

    Stage stage = Stage::Idle;
    int currentStep = 0;
    float currentLevel = 0.0f;
    float stepStartLevel = 0.0f;
    float stepTargetLevel = 0.0f;
    double stepDuration = 0.0;
    double stepProgress = 0.0;
    bool noteOffReceived = false;
};

} // namespace cz101
