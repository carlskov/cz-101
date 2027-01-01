#pragma once

#include "Patch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace cz101
{
/** Hardware-faithful model of one CZ-101 envelope (DCA / DCW / DCO).

    The real hardware splits envelope work between the uPD933 chip and the
    uPD7811 firmware:

    - The firmware writes one 16-bit step register per envelope step:
        bit 15     direction (0 = up, 1 = down)
        bits 14-8  rate (7 bits)
        bit 7      sustain flag
        bits 6-0   level (DCA/DCW: 7 bits; DCO: bit 6 = coarse-units flag,
                   bits 5-0 = level)
      Register targets: DCA target = level << 18, DCW = level << 19,
      DCO = level6 << 16 (<< 21 when coarse).
    - The chip moves m_current toward m_target by env_rate(rate) every
      40 kHz sample: env_rate(r) = (8 | (r & 7)) << (r >> 3). On arrival it
      raises an IRQ unless the sustain bit is set (then it holds silently).
    - The firmware's IRQ handler advances to the next step, or — when the
      arriving step carried the sustain flag — marks the envelope sustained
      and rewrites the same step with the sustain bit set so the chip holds.
    - Note-off (firmware voice_release_envelopes_73d4): an envelope holding
      at its sustain step advances to the following step; one that has not
      reached sustain jumps straight to its END step.
    - End-step overrides (firmware write routines): when the current step
      reaches the end step, DCA is forced to direction-down, rate clamped at
      0x66, level 0 (arrival finishes the voice); DCW is forced down to 0
      (7 for resonance waves) and holds; DCO is forced down to 0 and holds.

    This class models both sides with the same fixed-point arithmetic as the
    chip. Rates are scaled by 40000/sampleRate so the real-time trajectory
    matches the hardware at any output sample rate (exact at 40 kHz).

    Step rates/levels are given in the CZ-101 UI domain (0-99) and converted
    to the hardware "stored" domain with the firmware's own formulas
    (ui_env_convert_*_0_99_range routines in casio_cz101_v2.asm).
*/
class EnvelopeGenerator8
{
public:
    enum class Kind { DCA, DCW, DCO };

    struct Step
    {
        float rate  = 0.0f;   // UI 0-99
        float level = 0.0f;   // UI 0-99
        bool directionDown = false;
    };

    /** One finite segment in the same fixed-point domain as process().
        startLevel/targetLevel are normalized for display after firmware
        quantization, key follow, resonance, and END overrides. */
    struct TimingSegment
    {
        int stepIndex = 0;
        double startFixed = 0.0;
        double targetFixed = 0.0;
        double startLevel = 0.0;
        double targetLevel = 0.0;
        double phaseStartMs = 0.0;
        double durationMs = 0.0;
        double ratePerSample = 0.0;
        int storedRate = 0;
        int storedLevel = 0;
        bool directionDown = false;
        bool sustainHold = false;
        bool endOverride = false;
    };

    /** Note-on stops at an effective sustain before END. Release contains the
        steps that play only after note-off. Without such a sustain, note-on
        contains the complete path through END and release is empty. */
    struct Timing
    {
        std::array<TimingSegment, 8> noteOnSegments {};
        std::array<TimingSegment, 8> releaseSegments {};
        int noteOnCount = 0;
        int releaseCount = 0;
        int markedSustainStep = -1;
        int sustainStep = -1;       // effective indefinite hold; always before END
        int keyFollowOffset = 0;
        double noteOnMs = 0.0;
        double releaseMs = 0.0;
        bool earlyReleaseJumpsToEnd = false;

        double totalMs() const noexcept { return noteOnMs + releaseMs; }
    };

    void setKind (Kind k) noexcept { kind = k; }
    void setSampleRate (double sr) noexcept { sampleRate = sr > 0.0 ? sr : 48000.0; }

    /** Configure the envelope. Rates/levels are UI 0-99.
        endStep: 0-7, the last active step.
        sustainStep: -1 for none, or 0-7 for the step carrying the sustain flag. */
    void setSteps (const Step newSteps[8], int newEndStep, int newSustainStep) noexcept
    {
        for (int i = 0; i < 8; ++i)
        {
            steps[i].rate  = std::clamp (newSteps[i].rate, 0.0f, 99.0f);
            steps[i].level = std::clamp (newSteps[i].level, 0.0f, 99.0f);
            steps[i].directionDown = newSteps[i].directionDown;
        }
        endStep = std::clamp (newEndStep, 0, 7);
        sustainStep = (newSustainStep >= 0 && newSustainStep <= endStep)
                      ? newSustainStep : -1;
    }

    /** Raw patch key-follow scale byte; setKeyFollowNote() turns it into the
        per-note hardware offset (DCA: added to step rates, DCW: subtracted
        from step levels). DCO has no key follow in the firmware. */
    void setKeyFollowScale (int scale) noexcept { kfScale = std::max (scale, 0); }
    void setKeyFollowNote (int midiNote) noexcept
    {
        // Firmware _calc_key_follow_717b: offset = high_byte(curve * scale).
        // DCA adds it to step rates; DCW subtracts it from step levels.
        kfOffset = pitchmath::keyFollowOffset (midiNote, kfScale);
    }

    /** True when the line uses a resonance waveform — the firmware clamps DCW
        step levels to a minimum of 7 for resonance waves. */
    void setResonanceWave (bool r) noexcept { resonanceWave = r; }

    /** Note-on: m_current starts at 0 (the hardware parks all envelopes at 0
        when a voice finishes) and step 0 is written. */
    void start() noexcept
    {
        current = 0.0;
        currentStep = 0;
        sustainPending = false;
        sustained = false;
        noteOffReceived = false;
        active = true;
        holding = false;
        writeStep (0);
    }

    /** Note-off, matching firmware voice_release_envelopes_73d4. */
    void release() noexcept
    {
        if (! active || noteOffReceived)
            return;

        noteOffReceived = true;

        if (sustained)
        {
            sustained = false;
            writeStep (currentStep + 1);
        }
        else
        {
            writeStep (endStep);   // not yet sustained: jump to the end step
        }
    }

    void reset() noexcept
    {
        current = 0.0;
        target = 0.0;
        rate = 0.0;
        currentStep = 0;
        sustainPending = false;
        sustained = false;
        sustainHold = false;
        directionDown = false;
        noteOffReceived = false;
        active = false;
        holding = false;
    }

    /** DCA governs voice lifetime on the hardware; DCW/DCO park and hold. */
    bool isActive() const noexcept { return active; }
    bool isHolding() const noexcept { return holding; }
    bool isReleasing() const noexcept { return noteOffReceived; }
    int getCurrentStep() const noexcept { return currentStep; }

    /** Advances one output sample and returns the hardware fixed-point
        m_current value (DCA/DCW domain: level << 16 scale; DCO: << 11). */
    double process() noexcept
    {
        if (! active)
            return current;

        // Chip envelope update. The hardware increments once per 40 kHz
        // sample; scale so the real-time trajectory is identical at any
        // output rate (exact integer arithmetic when sampleRate == 40000).
        const double increment = rate * (40000.0 / sampleRate);

        if (current != target)
        {
            if (! directionDown)
            {
                if (current > target || target - current <= increment)
                    current = target;
                else
                    current += increment;
            }
            else
            {
                if (current < target || current - target <= increment)
                    current = target;
                else
                    current -= increment;
            }
        }

        // Arrival: the chip raises an IRQ unless the sustain bit holds it.
        // The firmware services the IRQ within the same sample in this model
        // (hardware IRQ latency of a few samples is not modelled yet).
        if (current == target && ! sustainHold)
            onArrival();

        return current;
    }

    // ---- Hardware output mappings (from m_current) -------------------------

    /** DCA volume table index: m_current >> 16, 0..508 at target. */
    int dcaVolumeIndex() const noexcept
    {
        return std::clamp ((int) (current / 65536.0), 0, 508);
    }

    /** DCA gain from the hardware's logarithmic volume table:
        m_volume[i] = 2^(13*i/511) (m_volume[0] = 0), applied as
        sample = cos * m_volume[i] >> 12. Returns the gain relative to a
        full-scale bipolar oscillator output: 2^(13*i/511 - 12), max ~1.9. */
    static double dcaGainForIndex (int index) noexcept
    {
        if (index <= 0) return 0.0;
        return std::pow (2.0, 13.0 * (double) std::min (index, 511) / 511.0 - 12.0);
    }

    double dcaGain() const noexcept { return dcaGainForIndex (dcaVolumeIndex()); }

    /** DCW hardware value: m_current >> 16, 0..1016 at target. The pitch-
        dependent dcw_limit is applied by the oscillator. */
    int dcwHardwareValue() const noexcept
    {
        return std::clamp ((int) (current / 65536.0), 0, 1016);
    }

    /** DCO pitch offset in semitones: (m_current >> 11) / 512 (7.9 fixed). */
    double dcoSemitones() const noexcept
    {
        return current / 1048576.0;   // 2^11 * 2^9
    }

    // ---- Static helpers (visualization, tests) ------------------------------

    /** UI-domain level -> hardware fixed-point target. Applies the firmware's
        UI->stored conversion and the kind's target shift. */
    static double fixedTarget (Kind kind, float uiLevel) noexcept
    {
        return targetForStoredLevel (kind, storedLevel (kind, uiLevel));
    }

    /** UI-domain rate -> hardware per-40kHz-sample increment (env_rate of the
        stored rate). */
    static double ratePerSample (Kind kind, float uiRate) noexcept
    {
        return envRate (storedRate (kind, uiRate));
    }

    /** Convert a chip rate and fixed-point level movement to real time.
        Rate is a slope, so distance and direction are required. This mirrors
        process() exactly: wrong-direction and zero-distance/non-held arrivals
        take one output sample; an already-held target takes zero samples. */
    static double rateToMs (double currentFixed, double targetFixed,
                            double ratePer40kSample, bool directionDown,
                            bool sustainHold, double sampleRate = 40000.0) noexcept
    {
        const double sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        const double oneSampleMs = 1000.0 / sr;
        if (currentFixed == targetFixed && sustainHold)
            return 0.0;

        const double distance = directionDown ? currentFixed - targetFixed
                                              : targetFixed - currentFixed;
        if (distance <= 0.0)
            return oneSampleMs;

        const double increment = ratePer40kSample * (40000.0 / sr);
        if (std::isnan (distance) || std::isnan (increment) || increment <= 0.0
            || std::isinf (distance))
            return std::numeric_limits<double>::infinity();
        if (std::isinf (increment))
            return oneSampleMs;

        const double samples = std::max (1.0, std::ceil (distance / increment));
        return samples * oneSampleMs;
    }

    /** Build the finite note-on and post-sustain release timelines used by the
        UI. Both this function and writeStep() resolve targets/rates through
        resolveStep(), so visualization cannot drift from DSP behavior. */
    static Timing computeTiming (const Patch::Envelope8Data& env,
                                 int midiNote = 60, bool resonanceWave = false,
                                 double sampleRate = 40000.0) noexcept
    {
        Timing timing;
        const auto kind = env.kind == 1 ? Kind::DCW
                        : env.kind == 2 ? Kind::DCO
                        :                 Kind::DCA;
        const int end = std::clamp (env.endStep, 0, 7);
        timing.markedSustainStep = (env.sustainStep >= 0 && env.sustainStep <= end)
                                 ? env.sustainStep : -1;
        timing.sustainStep = (timing.markedSustainStep >= 0
                              && timing.markedSustainStep < end)
                           ? timing.markedSustainStep : -1;
        timing.earlyReleaseJumpsToEnd = end > 0;
        timing.keyFollowOffset = pitchmath::keyFollowOffset (
            midiNote, std::max (env.keyFollowScale, 0));

        const double sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        double current = 0.0;
        double currentLevel = 0.0;
        double elapsed = 0.0;

        const auto runSegment = [&] (bool release, int index, double& elapsedMs)
        {
            Step step;
            step.rate = (float) env.steps[(size_t) index].rate;
            step.level = (float) env.steps[(size_t) index].level;
            step.directionDown = env.steps[(size_t) index].directionDown;

            const bool isEnd = index == end;
            const auto resolved = resolveStep (kind, step, isEnd, timing.keyFollowOffset,
                                               resonanceWave, false);
            TimingSegment segment;
            segment.stepIndex = index;
            segment.startFixed = current;
            segment.targetFixed = resolved.targetFixed;
            segment.startLevel = currentLevel;
            segment.targetLevel = resolved.displayLevel;
            segment.phaseStartMs = elapsedMs;
            segment.durationMs = rateToMs (current, resolved.targetFixed,
                                           resolved.ratePerSample, resolved.directionDown,
                                           resolved.sustainHold, sr);
            segment.ratePerSample = resolved.ratePerSample;
            segment.storedRate = resolved.storedRate;
            segment.storedLevel = resolved.storedLevel;
            segment.directionDown = resolved.directionDown;
            segment.sustainHold = resolved.sustainHold;
            segment.endOverride = isEnd;

            auto& segments = release ? timing.releaseSegments : timing.noteOnSegments;
            auto& count = release ? timing.releaseCount : timing.noteOnCount;
            segments[(size_t) count++] = segment;
            elapsedMs += segment.durationMs;
            current = resolved.targetFixed;
            currentLevel = resolved.displayLevel;
        };

        const int lastNoteOnStep = timing.sustainStep >= 0 ? timing.sustainStep : end;
        for (int i = 0; i <= lastNoteOnStep; ++i)
            runSegment (false, i, elapsed);
        timing.noteOnMs = elapsed;

        if (timing.sustainStep >= 0)
        {
            elapsed = 0.0;
            for (int i = timing.sustainStep + 1; i <= end; ++i)
                runSegment (true, i, elapsed);
            timing.releaseMs = elapsed;
        }

        return timing;
    }

    /** Stored (register-domain) rate/level for a UI value — exposed for tests. */
    static int storedRateForUI (Kind kind, float uiRate) noexcept { return storedRate (kind, uiRate); }
    static int storedLevelForUI (Kind kind, float uiLevel) noexcept { return storedLevel (kind, uiLevel); }

    /** Effective held DCW in UI units for visualization, including the firmware's
        UI->stored quantization, sustain/END override, and resonance clamp. A
        sustain only holds when it is before END; END forces stored level 0 (7 for
        resonance waves). Per-note key follow is intentionally not applied. */
    static float dcwHeldLevelForUI (const Patch::Envelope8Data& env, bool resonanceWave) noexcept
    {
        const int end = std::clamp (env.endStep, 0, 7);
        const int sustain = env.sustainStep;
        const bool holdsBeforeEnd = sustain >= 0 && sustain < end;
        const int stored = holdsBeforeEnd
                         ? storedLevel (Kind::DCW, (float) env.steps[sustain].level)
                         : 0;
        const int effective = resonanceWave ? std::max (stored, 7) : stored;
        return (float) effective * (99.0f / 127.0f);
    }

private:
    struct ResolvedStep
    {
        double targetFixed = 0.0;
        double ratePerSample = 0.0;
        double displayLevel = 0.0;
        int storedRate = 0;
        int storedLevel = 0;
        bool directionDown = false;
        bool sustainHold = false;
    };

    static double targetForStoredLevel (Kind kind, int level7) noexcept
    {
        switch (kind)
        {
            case Kind::DCA: return (double) level7 * 262144.0;   // << 18
            case Kind::DCW: return (double) level7 * 524288.0;   // << 19
            case Kind::DCO:
            {
                double target = (double) (level7 & 0x3F) * 65536.0; // << 16
                if ((level7 & 0x40) != 0) target *= 32.0;           // coarse << 21
                return target;
            }
        }
        return 0.0;
    }

    static double displayLevelForStored (Kind kind, int level7) noexcept
    {
        switch (kind)
        {
            case Kind::DCA:
                return level7 == 0 ? 0.0
                     : (double) std::clamp (level7 - 28, 0, 99) / 99.0;
            case Kind::DCW:
                return (double) std::clamp (level7, 0, 127) / 127.0;
            case Kind::DCO:
            {
                const int ui = level7 < 64 ? level7 : level7 - 4;
                return (double) std::clamp (ui, 0, 99) / 99.0;
            }
        }
        return 0.0;
    }

    /** Single source of truth for register conversion and END overrides. */
    static ResolvedStep resolveStep (Kind kind, const Step& step, bool isEnd,
                                     int keyFollowOffset, bool resonanceWave,
                                     bool sustainBit) noexcept
    {
        int rate7 = storedRate (kind, step.rate);
        int level7 = storedLevel (kind, step.level);
        bool directionDown = step.directionDown;

        switch (kind)
        {
            case Kind::DCA:
                rate7 += keyFollowOffset;
                if (rate7 > 0x7F) rate7 = 0x7F;
                if (isEnd)
                {
                    if (rate7 > 0x66) rate7 = 0x66;
                    directionDown = true;
                    level7 = 0;
                    sustainBit = false;
                }
                break;

            case Kind::DCW:
                level7 -= keyFollowOffset;
                if (level7 < 0) level7 = 0;
                if (level7 < 7 && resonanceWave) level7 = 7;
                if (isEnd)
                {
                    directionDown = true;
                    level7 = resonanceWave ? 7 : 0;
                    sustainBit = true;
                }
                break;

            case Kind::DCO:
                if (isEnd)
                {
                    directionDown = true;
                    level7 = 0;
                    sustainBit = true;
                }
                break;
        }

        ResolvedStep resolved;
        resolved.targetFixed = targetForStoredLevel (kind, level7);
        resolved.ratePerSample = envRate (rate7);
        resolved.displayLevel = displayLevelForStored (kind, level7);
        resolved.storedRate = rate7;
        resolved.storedLevel = level7;
        resolved.directionDown = directionDown;
        resolved.sustainHold = sustainBit;
        return resolved;
    }

    /** Firmware UI->stored conversions (casio_cz101_v2.asm _2d70/_2d8e). */
    static int storedRate (Kind k, float ui) noexcept
    {
        const int u = std::clamp ((int) std::lround (ui), 0, 99);
        switch (k)
        {
            case Kind::DCA: return (u * 119) / 99;
            case Kind::DCW: return (u * 119) / 99 + 8;
            case Kind::DCO: return (u * 127) / 99;
        }
        return 0;
    }

    static int storedLevel (Kind k, float ui) noexcept
    {
        const int u = std::clamp ((int) std::lround (ui), 0, 99);
        switch (k)
        {
            case Kind::DCA: return u == 0 ? 0 : u + 28;
            case Kind::DCW: return (u * 127) / 99;
            case Kind::DCO: return u < 64 ? u : u + 4;
        }
        return 0;
    }

    /** Chip rate table: per-40kHz-sample increment of m_current. */
    static double envRate (int r) noexcept
    {
        return (double) ((8u | ((unsigned) r & 7u)) << (r >> 3));
    }

    /** Firmware step-register write (upd933_write_dca/dcw/dco_env_step). */
    void writeStep (int stepIndex) noexcept
    {
        const int dataIdx = std::clamp (std::min (stepIndex, endStep), 0, 7);
        const Step& s = steps[dataIdx];
        const bool isEnd = stepIndex >= endStep;
        const bool stepHasSustainFlag = (dataIdx == sustainStep);

        bool sustainBit = false;

        // Sustain-flag handling: the register sustain bit is set only once
        // the firmware has marked the envelope sustained; before that the
        // pending flag arms the arrival IRQ.
        if (stepHasSustainFlag)
        {
            if (sustained)
                sustainBit = true;
            else
                sustainPending = true;
        }

        const auto resolved = resolveStep (kind, s, isEnd, kfOffset,
                                           resonanceWave, sustainBit);
        target = resolved.targetFixed;
        currentStep = stepIndex;
        rate = resolved.ratePerSample;
        directionDown = resolved.directionDown;
        sustainHold = resolved.sustainHold;
        holding = false;
    }

    /** Firmware envelope IRQ handler (upd933_check_irq_dca/dcw/dco). */
    void onArrival() noexcept
    {
        if (kind == Kind::DCA && currentStep >= endStep)
        {
            // DCA end step arrived: the voice is finished. The firmware also
            // parks DCW/DCO at 0 here; the Voice handles that via reset on
            // the next note-on (all envelopes start from m_current = 0).
            active = false;
            holding = true;
            return;
        }

        if (sustainPending)
        {
            // Arrived at the sustain step: mark sustained and rewrite the
            // same step — now with the register sustain bit set, so the chip
            // holds at the target silently.
            sustainPending = false;
            sustained = true;
            writeStep (currentStep);
            holding = true;
        }
        else
        {
            writeStep (currentStep + 1);
        }
    }

    Kind kind = Kind::DCA;
    Step steps[8];
    int endStep = 7;
    int sustainStep = -1;
    int kfScale = 0;
    int kfOffset = 0;
    bool resonanceWave = false;

    double sampleRate = 48000.0;
    double current = 0.0;       // chip m_current (fixed-point domain)
    double target = 0.0;        // chip m_target
    double rate = 0.0;          // chip m_rate (per 40 kHz sample)
    bool directionDown = false;
    bool sustainHold = false;   // chip m_sustain (register sustain bit)
    int currentStep = 0;
    bool sustainPending = false; // firmware PENDING flag
    bool sustained = false;      // firmware SUSTAINED flag
    bool noteOffReceived = false;
    bool active = false;
    bool holding = false;
};

} // namespace cz101
