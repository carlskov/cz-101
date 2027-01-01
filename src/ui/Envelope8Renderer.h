#pragma once

#include "LookAndFeel.h"
#include "dsp/EnvelopeGenerator8.h"
#include "dsp/Patch.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace cz101
{
/** Time-based renderer for the hardware 8-stage Rate/Level envelopes.

    EnvelopeGenerator8 owns the timing model. Finite segment widths use one
    shared duration scale (the finite 82% when a hold is shown); an effective
    sustain gets an explicitly non-timed 18% hold gap, followed by post-note-off
    segments. Y remains in the edited UI-level domain, including DCO coarse
    levels, while all horizontal timing uses the fixed-point DSP trajectory. */
class Envelope8Renderer
{
public:
    struct Options
    {
        int midiNote;
        bool resonanceWave;
        double sampleRate;

        explicit Options (int note = 60, bool resonance = false,
                          double sr = 40000.0) noexcept
            : midiNote (note), resonanceWave (resonance), sampleRate (sr) {}
    };

    struct Segment
    {
        int stepIndex = 0;
        double phaseStartMs = 0.0;
        double durationMs = 0.0;
        float x0 = 0.0f;
        float x1 = 0.0f;
        float y0 = 0.0f;
        float y1 = 0.0f;
        bool release = false;
        bool endOverride = false;
    };

    struct RenderData
    {
        std::vector<juce::Point<float>> points;
        std::vector<Segment> segments;
        std::vector<float> stepBoundaries;
        float sustainX = -1.0f;
        float sustainY = 0.0f;
        float holdEndX = -1.0f;
        float endX = 1.0f;
        float endY = 0.0f;
        int numActiveSteps = 0;
        int markedSustainStep = -1;
        int sustainStep = -1;
        int midiNote = 60;
        int keyFollowOffset = 0;
        double noteOnMs = 0.0;
        double releaseMs = 0.0;
        double totalMs = 0.0;
        bool hasSustain = false;
        bool hasRelease = false;
        bool earlyReleaseJumpsToEnd = false;
    };

    static RenderData compute (const Patch::Envelope8Data& env,
                               Options options = Options()) noexcept
    {
        const auto timing = EnvelopeGenerator8::computeTiming (
            env, options.midiNote, options.resonanceWave, options.sampleRate);
        RenderData data;
        data.numActiveSteps = timing.noteOnCount + timing.releaseCount;
        data.markedSustainStep = timing.markedSustainStep;
        data.sustainStep = timing.sustainStep;
        data.midiNote = options.midiNote;
        data.keyFollowOffset = timing.keyFollowOffset;
        data.noteOnMs = timing.noteOnMs;
        data.releaseMs = timing.releaseMs;
        data.totalMs = timing.totalMs();
        data.hasSustain = timing.sustainStep >= 0;
        data.hasRelease = timing.releaseCount > 0;
        data.earlyReleaseJumpsToEnd = timing.earlyReleaseJumpsToEnd;

        const int orderedCount = timing.noteOnCount + timing.releaseCount;

        // The hold is deliberately not assigned a fake duration. Finite
        // segments share the remaining width in exact proportion to time.
        const double holdWidth = data.hasSustain ? 0.18 : 0.0;
        const double finiteWidth = 1.0 - holdWidth;
        const bool useDurations = std::isfinite (data.totalMs) && data.totalMs > 0.0;
        double x = 0.0;

        const auto appendSegment = [&] (const EnvelopeGenerator8::TimingSegment& source,
                                        bool release)
        {
            const double width = useDurations
                               ? source.durationMs / data.totalMs * finiteWidth
                               : finiteWidth / (double) orderedCount;
            Segment segment;
            segment.stepIndex = source.stepIndex;
            segment.phaseStartMs = source.phaseStartMs;
            segment.durationMs = source.durationMs;
            segment.x0 = (float) x;
            x += width;
            segment.x1 = (float) x;
            segment.y0 = (float) source.startLevel;
            segment.y1 = (float) source.targetLevel;
            segment.release = release;
            segment.endOverride = source.endOverride;

            const juce::Point<float> start { segment.x0, segment.y0 };
            const juce::Point<float> end { segment.x1, segment.y1 };
            if (data.points.empty() || data.points.back() != start)
                data.points.push_back (start);
            data.points.push_back (end);
            data.segments.push_back (segment);
            data.stepBoundaries.push_back (segment.x1);
        };

        for (int i = 0; i < timing.noteOnCount; ++i)
            appendSegment (timing.noteOnSegments[(size_t) i], false);

        if (data.hasSustain && timing.noteOnCount > 0)
        {
            data.sustainX = (float) x;
            data.sustainY = (float) timing.noteOnSegments[(size_t) timing.noteOnCount - 1].targetLevel;
            x += holdWidth;
            data.holdEndX = (float) x;
            data.points.push_back ({ data.holdEndX, data.sustainY });
        }

        for (int i = 0; i < timing.releaseCount; ++i)
            appendSegment (timing.releaseSegments[(size_t) i], true);

        if (! data.segments.empty())
        {
            // Remove accumulated floating-point drift at the right edge.
            data.segments.back().x1 = 1.0f;
            data.stepBoundaries.back() = 1.0f;
            data.points.back().x = 1.0f;
            data.endX = 1.0f;
            data.endY = data.segments.back().y1;
        }

        return data;
    }

    static juce::String formatDuration (double milliseconds) noexcept
    {
        if (std::isnan (milliseconds))
            return "--";
        if (std::isinf (milliseconds))
            return "INF";
        if (milliseconds <= 0.0)
            return "0 ms";
        if (milliseconds < 0.1)
            return juce::String (milliseconds, 3) + " ms";
        if (milliseconds < 1000.0)
            return juce::String (milliseconds, milliseconds < 10.0 ? 2 : 1) + " ms";
        return juce::String (milliseconds / 1000.0, milliseconds < 10000.0 ? 2 : 1) + " s";
    }

    /** Shared draw/hit-test plot mapping, including label padding. */
    static juce::Rectangle<float> plotArea (juce::Rectangle<int> area) noexcept
    {
        auto plot = area.toFloat().reduced (2.0f);
        if (plot.getWidth() <= 0.0f || plot.getHeight() <= 0.0f)
            return {};
        plot.removeFromTop (juce::jmin (10.0f, plot.getHeight() * 0.18f));
        plot.removeFromBottom (juce::jmin (12.0f, plot.getHeight() * 0.22f));
        if (plot.getHeight() <= 2.0f)
            plot = area.toFloat().reduced (2.0f);
        return plot;
    }

    /** Hit-test in the same screen space used by draw(). Instant segments get
        a 1.5 px priority radius so a trailing 0 ms END remains clickable. */
    static int hitTest (juce::Point<float> screenPos, juce::Rectangle<int> area,
                        const Patch::Envelope8Data& env, Options options = Options()) noexcept
    {
        const auto plot = plotArea (area);
        if (plot.getWidth() <= 0.0f || screenPos.x < plot.getX()
            || screenPos.x > plot.getRight())
            return -1;

        const auto data = compute (env, options);
        const auto xFor = [&] (float x) { return plot.getX() + x * plot.getWidth(); };
        if (data.hasSustain && screenPos.x >= xFor (data.sustainX)
            && screenPos.x <= xFor (data.holdEndX))
            return data.sustainStep;

        for (const auto& segment : data.segments)
        {
            const float x0 = xFor (segment.x0);
            if (segment.durationMs <= 0.0 && std::abs (screenPos.x - x0) <= 1.5f)
                return segment.stepIndex;
        }

        for (const auto& segment : data.segments)
        {
            const float x0 = xFor (segment.x0);
            const float x1 = xFor (segment.x1);
            if (x1 > x0 && screenPos.x >= x0 && screenPos.x <= x1)
                return segment.stepIndex;
        }
        return -1;
    }

    static void draw (juce::Graphics& g, juce::Rectangle<int> area,
                      const Patch::Envelope8Data& env,
                      juce::Colour lineColour, juce::Colour fillColour,
                      juce::Colour markerColour, int selectedStep = -1,
                      Options options = Options()) noexcept
    {
        const auto data = compute (env, options);
        if (data.points.empty() || area.getWidth() <= 2 || area.getHeight() <= 2)
            return;

        const auto plot = plotArea (area);
        if (plot.getWidth() <= 0.0f || plot.getHeight() <= 0.0f)
            return;

        const auto toScreen = [&] (juce::Point<float> point)
        {
            return juce::Point<float> (plot.getX() + point.x * plot.getWidth(),
                                       plot.getBottom() - point.y * plot.getHeight());
        };
        const auto xFor = [&] (float x) { return plot.getX() + x * plot.getWidth(); };

        juce::Path fillPath;
        bool first = true;
        for (const auto& point : data.points)
        {
            const auto screen = toScreen (point);
            if (first) { fillPath.startNewSubPath (screen); first = false; }
            else       { fillPath.lineTo (screen); }
        }
        fillPath.lineTo (xFor (data.endX), plot.getBottom());
        fillPath.lineTo (xFor (data.points.front().x), plot.getBottom());
        fillPath.closeSubPath();
        g.setColour (fillColour);
        g.fillPath (fillPath);

        if (data.hasSustain)
        {
            const float x0 = xFor (data.sustainX);
            const float x1 = xFor (data.holdEndX);
            g.setColour (markerColour.withMultipliedAlpha (0.08f));
            g.fillRect (juce::Rectangle<float> (x0, plot.getY(), x1 - x0, plot.getHeight()));
        }

        // Selection highlight sits below the contour and remains visible for
        // zero-width segments as a narrow marker rather than inventing width.
        for (const auto& segment : data.segments)
        {
            if (segment.stepIndex != selectedStep)
                continue;
            const float x0 = xFor (segment.x0);
            const float x1 = xFor (segment.x1);
            g.setColour (markerColour.withMultipliedAlpha (0.25f));
            g.fillRect (juce::Rectangle<float> (x0, plot.getY(),
                                                juce::jmax (2.0f, x1 - x0), plot.getHeight()));
        }

        const float dashes[] = { 4.0f, 3.0f };
        for (const auto& segment : data.segments)
        {
            const auto p0 = toScreen ({ segment.x0, segment.y0 });
            const auto p1 = toScreen ({ segment.x1, segment.y1 });
            const bool selected = segment.stepIndex == selectedStep;
            g.setColour (selected ? markerColour
                                  : lineColour.withMultipliedAlpha (segment.release ? 0.62f : 0.9f));
            if (segment.release && ! selected)
                g.drawDashedLine ({ p0, p1 }, dashes, 2, selected ? 2.5f : 1.2f);
            else
                g.drawLine ({ p0, p1 }, selected ? 2.5f : 1.2f);

            if (selected)
            {
                g.fillEllipse (p1.x - 4.0f, p1.y - 4.0f, 8.0f, 8.0f);
                g.setColour (colours::lcd);
                g.fillEllipse (p1.x - 2.0f, p1.y - 2.0f, 4.0f, 4.0f);
            }
        }

        if (data.hasSustain)
        {
            const auto sustain = toScreen ({ data.sustainX, data.sustainY });
            const auto holdEnd = toScreen ({ data.holdEndX, data.sustainY });
            g.setColour (markerColour);
            g.drawDashedLine ({ sustain, holdEnd }, dashes, 2, 1.2f);
            g.fillEllipse (sustain.x - 3.0f, sustain.y - 3.0f, 6.0f, 6.0f);
            g.setColour (colours::lcd);
            g.fillEllipse (sustain.x - 1.5f, sustain.y - 1.5f, 3.0f, 3.0f);
        }

        g.setColour (markerColour.withMultipliedAlpha (0.28f));
        for (const auto& segment : data.segments)
            g.drawVerticalLine ((int) xFor (segment.x0), plot.getY(), plot.getBottom());
        g.setColour (markerColour.withMultipliedAlpha (0.65f));
        g.drawVerticalLine ((int) xFor (data.endX), plot.getY(), plot.getBottom());

        const float fontSize = juce::jlimit (5.5f, 8.0f, area.getHeight() * 0.12f);
        const auto indicatorColour = colours::lcdText;
        g.setFont (printedFont (fontSize, true));
        const int labelY = area.getBottom() - 10;
        for (const auto& segment : data.segments)
        {
            const float x0 = xFor (segment.x0);
            const float x1 = xFor (segment.x1);
            const float width = x1 - x0;
            if (width < 10.0f)
                continue;

            const bool showTime = width >= 42.0f;
            const juce::String text = showTime ? formatDuration (segment.durationMs)
                                               : juce::String (segment.stepIndex + 1);
            const int labelWidth = juce::jlimit (10, 76, (int) width - 2);
            const int centre = (int) ((x0 + x1) * 0.5f);
            const int x = juce::jlimit (area.getX(), area.getRight() - labelWidth,
                                        centre - labelWidth / 2);
            g.setColour (indicatorColour.withMultipliedAlpha (colours::lcdSmallInkAlpha));
            g.drawText (text, x, labelY, labelWidth, 9,
                        juce::Justification::centred, false);
        }

        if (data.hasSustain)
        {
            const int x0 = (int) xFor (data.sustainX);
            const int x1 = (int) xFor (data.holdEndX);
            g.setColour (indicatorColour);
            g.drawText (x1 - x0 > 72 ? "HOLD / NOTE OFF" : "HOLD",
                        x0, labelY, x1 - x0, 9, juce::Justification::centred, false);
        }

        // Dedicated labels keep extreme/sub-pixel segments inspectable.
        g.setFont (printedFont (fontSize, true));
        if (selectedStep >= 0)
        {
            for (const auto& segment : data.segments)
            {
                if (segment.stepIndex != selectedStep)
                    continue;
                g.setColour (indicatorColour);
                g.drawText ("S" + juce::String (segment.stepIndex + 1) + "  "
                            + formatDuration (segment.durationMs),
                            area.getX() + 2, area.getY(), area.getWidth() * 34 / 100, 10,
                            juce::Justification::centredLeft, false);
                break;
            }
        }

        if (data.earlyReleaseJumpsToEnd)
        {
            g.setColour (indicatorColour.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
            g.drawText ("EARLY OFF>END", area.getX() + area.getWidth() * 36 / 100,
                        area.getY(), area.getWidth() * 26 / 100, 10,
                        juce::Justification::centred, false);
        }

        const juce::String totals = data.hasRelease
            ? "ON " + formatDuration (data.noteOnMs) + "  REL " + formatDuration (data.releaseMs)
            : "TOTAL " + formatDuration (data.totalMs);
        g.setColour (indicatorColour.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
        g.drawText (totals, area.getX() + area.getWidth() * 64 / 100, area.getY(),
                    area.getWidth() * 34 / 100, 10,
                    juce::Justification::centredRight, false);
    }

    static juce::String label (const Patch::Envelope8Data& env,
                               Options options = Options()) noexcept
    {
        const auto data = compute (env, options);
        juce::String text = "8ST E" + juce::String (env.endStep + 1);
        if (data.markedSustainStep >= 0)
        {
            text += " S" + juce::String (data.markedSustainStep + 1);
            if (! data.hasSustain)
                text += "(END)";
        }
        else
            text += " S-";

        text += "  " + formatDuration (data.totalMs);
        if (env.keyFollowScale > 0 && env.kind != 2)
        {
            const int note = juce::jlimit (0, 127, options.midiNote);
            text += "  " + juce::MidiMessage::getMidiNoteName (note, true, true, 4)
                  + " KF" + (env.kind == 1 ? "-" : "+")
                  + juce::String (data.keyFollowOffset);
        }
        return text;
    }
};

} // namespace cz101
