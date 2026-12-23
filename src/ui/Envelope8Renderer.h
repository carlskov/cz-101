#pragma once

#include "LookAndFeel.h"
#include "dsp/EnvelopeGenerator8.h"
#include "dsp/Patch.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
/** Shared renderer for 8-stage Rate/Level envelope visualization.

    Draws the hardware-faithful 8-step envelope as connected line segments,
    with visual markers for the sustain point and end step. Each segment's
    horizontal length is proportional to its duration (level change x rate
    time), matching EnvelopeGenerator8's timing model exactly.
*/
class Envelope8Renderer
{
public:
    /** Compute the polyline points for an 8-stage envelope.

        Returns normalized points (x: 0-1 across total time, y: 0-1 level).
        Also outputs step boundary positions and sustain/end markers. */
    struct RenderData
    {
        std::vector<juce::Point<float>> points;   // polyline vertices
        std::vector<float> stepBoundaries;         // x positions (0-1) of step transitions
        float sustainX = -1.0f;                    // x position of sustain point (-1 = none)
        float sustainY = 0.0f;                     // y level at sustain point
        float endX = 1.0f;                         // x position of end step
        float endY = 0.0f;                         // y level at end step
        int numActiveSteps = 0;                    // steps 0..endStep
        bool hasSustain = false;
    };

    static RenderData compute (const Patch::Envelope8Data& env) noexcept
    {
        RenderData data;

        const int endStep = std::clamp (env.endStep, 0, 7);
        const int sustainStep = (env.sustainStep >= 0 && env.sustainStep <= endStep)
                                ? env.sustainStep : -1;
        data.numActiveSteps = endStep + 1;
        data.hasSustain = sustainStep >= 0;

        const auto kind = env.kind == 1 ? EnvelopeGenerator8::Kind::DCW
                        : env.kind == 2 ? EnvelopeGenerator8::Kind::DCO
                        :                 EnvelopeGenerator8::Kind::DCA;

        // Hardware timing model: each step moves the fixed-point current
        // toward its target by env_rate(storedRate) per 40 kHz sample, so a
        // step's duration is proportional to |target - current| / rate.
        // The end step is drawn with the hardware's end-step override (all
        // three envelope kinds are forced down to level 0 at the end step).
        // Y stays in the UI 0-99 domain for editing intuitiveness.
        double cumulativeTime[9] = {};  // [0] = start, [i+1] = end of step i
        float levels[9] = {};           // UI-domain level at each boundary
        levels[0] = 0.0f;

        double currentFixed = 0.0;
        for (int i = 0; i <= endStep; ++i)
        {
            const bool isEnd = (i == endStep);
            const double targetFixed = isEnd ? 0.0
                : EnvelopeGenerator8::fixedTarget (kind, (float) env.steps[i].level);
            const double rate = EnvelopeGenerator8::ratePerSample (kind, (float) env.steps[i].rate);
            const double stepDuration = rate > 0.0
                ? std::abs (targetFixed - currentFixed) / rate : 0.0;

            cumulativeTime[i + 1] = cumulativeTime[i] + stepDuration;
            levels[i + 1] = isEnd ? 0.0f : (float) env.steps[i].level / 99.0f;
            currentFixed = targetFixed;
        }

        const double totalTime = cumulativeTime[endStep + 1];
        if (totalTime <= 0.0)
        {
            // All instant transitions — spread evenly for visibility.
            for (int i = 0; i <= endStep + 1; ++i)
                cumulativeTime[i] = (double) i / (double) (endStep + 1);
        }
        else
        {
            // Normalize to 0-1.
            for (int i = 0; i <= endStep + 1; ++i)
                cumulativeTime[i] /= totalTime;
        }

        // Build polyline: start at (0, 0), then one point per step boundary.
        data.points.push_back ({ 0.0f, 0.0f });

        for (int i = 0; i <= endStep; ++i)
        {
            const float x = (float) cumulativeTime[i + 1];
            const float y = levels[i + 1];
            data.points.push_back ({ x, y });
            data.stepBoundaries.push_back (x);
        }

        // Sustain marker.
        if (sustainStep >= 0)
        {
            data.sustainX = (float) cumulativeTime[sustainStep + 1];
            data.sustainY = levels[sustainStep + 1];
        }

        // End marker.
        data.endX = (float) cumulativeTime[endStep + 1];
        data.endY = levels[endStep + 1];

        return data;
    }

    /** Hit-test: find which step segment contains the given screen position.

        Returns the step index (0-7), or -1 if outside any step segment.
        `area` is the display bounds used for rendering. */
    static int hitTest (juce::Point<float> screenPos, juce::Rectangle<int> area,
                        const Patch::Envelope8Data& env) noexcept
    {
        const auto data = compute (env);
        if (data.points.empty() || data.stepBoundaries.empty())
            return -1;

        const float w = (float) area.getWidth();
        const float x0 = (float) area.getX();

        // Convert to normalized x (0-1).
        const float nx = (screenPos.x - x0) / w;
        if (nx < 0.0f || nx > 1.0f)
            return -1;

        // Find which step segment this x falls into.
        // Step i spans from stepBoundaries[i-1] to stepBoundaries[i].
        float prevBoundary = 0.0f;
        for (int i = 0; i < (int) data.stepBoundaries.size(); ++i)
        {
            const float boundary = data.stepBoundaries[(size_t) i];
            if (nx >= prevBoundary && nx <= boundary)
                return i;
            prevBoundary = boundary;
        }

        return -1;
    }

    /** Draw the 8-stage envelope into the given area. */
    static void draw (juce::Graphics& g, juce::Rectangle<int> area,
                      const Patch::Envelope8Data& env,
                      juce::Colour lineColour, juce::Colour fillColour,
                      juce::Colour markerColour, int selectedStep = -1) noexcept
    {
        const auto data = compute (env);
        if (data.points.empty())
            return;

        const float w = (float) area.getWidth();
        const float h = (float) area.getHeight();
        const float x0 = (float) area.getX();
        const float y0 = (float) area.getBottom();

        auto toScreen = [&] (juce::Point<float> p) -> juce::Point<float>
        {
            return { x0 + p.x * w, y0 - p.y * h * 0.9f - h * 0.05f };
        };

        // Build the path.
        juce::Path path;
        bool first = true;
        for (const auto& p : data.points)
        {
            const auto sp = toScreen (p);
            if (first) { path.startNewSubPath (sp); first = false; }
            else         path.lineTo (sp);
        }

        // Fill under the curve.
        juce::Path fillPath = path;
        fillPath.lineTo ((float) area.getRight(), (float) area.getBottom());
        fillPath.lineTo ((float) area.getX(), (float) area.getBottom());
        fillPath.closeSubPath();
        g.setColour (fillColour);
        g.fillPath (fillPath);

        // Draw the envelope line.
        g.setColour (lineColour);
        g.strokePath (path, juce::PathStrokeType (1.2f));

        // Highlight the selected step segment.
        if (selectedStep >= 0 && selectedStep < (int) data.stepBoundaries.size())
        {
            const float segStart = selectedStep == 0 ? 0.0f
                : data.stepBoundaries[(size_t) selectedStep - 1];
            const float segEnd = data.stepBoundaries[(size_t) selectedStep];
            const float sx1 = x0 + segStart * w;
            const float sx2 = x0 + segEnd * w;

            // Draw a highlighted overlay on the selected segment.
            g.setColour (markerColour.withMultipliedAlpha (0.25f));
            g.fillRect (juce::Rectangle<float> (sx1, (float) area.getY(),
                                                 sx2 - sx1, (float) area.getHeight()));

            // Draw the segment line thicker.
            if (selectedStep + 1 < (int) data.points.size())
            {
                const auto p1 = toScreen (data.points[(size_t) selectedStep]);
                const auto p2 = toScreen (data.points[(size_t) selectedStep + 1]);
                g.setColour (markerColour);
                g.drawLine (p1.x, p1.y, p2.x, p2.y, 2.5f);

                // Draw a handle circle at the target point.
                g.fillEllipse (p2.x - 4.0f, p2.y - 4.0f, 8.0f, 8.0f);
                g.setColour (colours::lcd);
                g.fillEllipse (p2.x - 2.0f, p2.y - 2.0f, 4.0f, 4.0f);
            }
        }

        // Draw step boundary tick marks.
        g.setColour (markerColour.withMultipliedAlpha (0.3f));
        for (float bx : data.stepBoundaries)
        {
            const float sx = x0 + bx * w;
            g.drawVerticalLine ((int) sx, (float) area.getY(), (float) area.getBottom());
        }

        // Draw sustain marker (filled circle + "S" label).
        if (data.hasSustain)
        {
            const auto sp = toScreen ({ data.sustainX, data.sustainY });
            g.setColour (markerColour);
            g.fillEllipse (sp.x - 3.0f, sp.y - 3.0f, 6.0f, 6.0f);
            g.setColour (colours::lcd);
            g.fillEllipse (sp.x - 1.5f, sp.y - 1.5f, 3.0f, 3.0f);
        }

        // Draw end marker (vertical bar).
        {
            const auto ep = toScreen ({ data.endX, data.endY });
            g.setColour (markerColour.withMultipliedAlpha (0.6f));
            g.drawVerticalLine ((int) ep.x, (float) area.getY() + 2.0f, (float) area.getBottom() - 2.0f);
        }

        // Draw step numbers below the x-axis.
        g.setColour (markerColour.withMultipliedAlpha (0.5f));
        g.setFont (printedFont (6.0f, true));
        for (int i = 0; i < data.numActiveSteps; ++i)
        {
            const float bx = i == 0 ? 0.0f : data.stepBoundaries[(size_t) i - 1];
            const float sx = x0 + bx * w;
            const float nextX = i < (int) data.stepBoundaries.size()
                              ? x0 + data.stepBoundaries[(size_t) i] * w
                              : (float) area.getRight();
            const int midX = (int) ((sx + nextX) * 0.5f);
            g.drawText (juce::String (i + 1), midX - 8, area.getBottom() - 8, 16, 8,
                        juce::Justification::centred, false);
        }
    }

    /** Generate a compact text label for the 8-stage envelope. */
    static juce::String label (const Patch::Envelope8Data& env) noexcept
    {
        juce::String s = "8ST";
        s += " E" + juce::String (env.endStep + 1);
        if (env.sustainStep >= 0)
            s += " S" + juce::String (env.sustainStep + 1);
        else
            s += " S-";
        return s;
    }
};

} // namespace cz101
