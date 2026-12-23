#include "WaveformDisplay.h"

#include "Envelope8Renderer.h"
#include "LookAndFeel.h"
#include "Parameters.h"
#include "dsp/EnvelopeGenerator.h"
#include "dsp/PhaseDistortionOscillator.h"
#include "dsp/Upd933Oscillator.h"

namespace cz101
{
WaveformDisplay::WaveformDisplay (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (true, false);
    points.resize (numPoints);
    envelopePoints.resize (numEnvPoints);
    renderWaveform();
    renderEnvelope();
    startTimerHz (15);
}

juce::Rectangle<int> WaveformDisplay::getEnvelopeArea() const
{
    auto area = getLocalBounds().reduced (6);
    area.removeFromTop (12);  // label area
    const int splitX = area.getX() + (int) ((float) area.getWidth() * 0.45f);
    return area.withRight (splitX - 2);
}

void WaveformDisplay::mouseDown (const juce::MouseEvent& e)
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    if (! (patch.use8StageEnvelopes && patch.dcwEnv8.enabled))
        return;

    const auto envArea = getEnvelopeArea();
    if (! envArea.contains (e.position.toInt()))
        return;  // Click was in the waveform pane, not the envelope pane.

    if (e.mods.isRightButtonDown())
    {
        // Right-click: toggle sustain point.
        const int step = Envelope8Renderer::hitTest (e.position, envArea, patch.dcwEnv8);
        if (step >= 0)
        {
            auto env8 = proc.parameters().state.getChildWithName ("env8");
            if (env8.isValid())
            {
                auto node = env8.getChildWithName ("dcw");
                if (node.isValid())
                {
                    const int currentSustain = (int) node.getProperty ("sustainStep", -1);
                    node.setProperty ("sustainStep", currentSustain == step ? -1 : step, nullptr);
                    repaint();
                }
            }
        }
        return;
    }

    if (e.mods.isShiftDown())
    {
        // Shift+click: set end step.
        const int step = Envelope8Renderer::hitTest (e.position, envArea, patch.dcwEnv8);
        if (step >= 0)
        {
            auto env8 = proc.parameters().state.getChildWithName ("env8");
            if (env8.isValid())
            {
                auto node = env8.getChildWithName ("dcw");
                if (node.isValid())
                {
                    node.setProperty ("endStep", step, nullptr);
                    const int sustain = (int) node.getProperty ("sustainStep", -1);
                    if (sustain > step)
                        node.setProperty ("sustainStep", -1, nullptr);
                    if (! (bool) node.getProperty ("enabled", false))
                        node.setProperty ("enabled", true, nullptr);
                    repaint();
                }
            }
        }
        return;
    }

    // Left-click: select step and begin drag.
    const int step = Envelope8Renderer::hitTest (e.position, envArea, patch.dcwEnv8);
    if (step >= 0)
    {
        selectedStep = step;
        isDragging = true;
        dragStartPos = e.position;
        dragStartRate = patch.dcwEnv8.steps[step].rate;
        dragStartLevel = patch.dcwEnv8.steps[step].level;
        repaint();
    }
}

void WaveformDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (! isDragging || selectedStep < 0)
        return;

    auto env8 = proc.parameters().state.getChildWithName ("env8");
    if (! env8.isValid())
        return;

    auto node = env8.getChildWithName ("dcw");
    if (! node.isValid())
        return;

    const float deltaX = e.position.x - dragStartPos.x;
    const float deltaY = e.position.y - dragStartPos.y;

    const int newRate = std::clamp (dragStartRate + (int) (deltaX / 2.0f), 0, 99);
    const int newLevel = std::clamp (dragStartLevel - (int) (deltaY), 0, 99);

    node.setProperty ("rate" + juce::String (selectedStep), newRate, nullptr);
    node.setProperty ("level" + juce::String (selectedStep), newLevel, nullptr);

    if (! (bool) node.getProperty ("enabled", false))
        node.setProperty ("enabled", true, nullptr);

    repaint();
}

void WaveformDisplay::mouseUp (const juce::MouseEvent&)
{
    isDragging = false;
}

void WaveformDisplay::mouseWheelMove (const juce::MouseEvent& e,
                                       const juce::MouseWheelDetails& wheel)
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    if (! (patch.use8StageEnvelopes && patch.dcwEnv8.enabled))
        return;

    const auto envArea = getEnvelopeArea();
    if (! envArea.contains (e.position.toInt()))
        return;

    const int step = Envelope8Renderer::hitTest (e.position, envArea, patch.dcwEnv8);
    if (step < 0)
        return;

    auto env8 = proc.parameters().state.getChildWithName ("env8");
    if (! env8.isValid())
        return;

    auto node = env8.getChildWithName ("dcw");
    if (! node.isValid())
        return;

    const int currentRate = (int) node.getProperty ("rate" + juce::String (step),
                                                      patch.dcwEnv8.steps[step].rate);
    const int delta = wheel.deltaY > 0 ? 1 : -1;
    const int newRate = std::clamp (currentRate + delta, 0, 99);
    node.setProperty ("rate" + juce::String (step), newRate, nullptr);

    if (! (bool) node.getProperty ("enabled", false))
        node.setProperty ("enabled", true, nullptr);

    repaint();
}

void WaveformDisplay::timerCallback()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Check if DCW 8-stage data changed.
    const bool dcwEnv8Active = patch.use8StageEnvelopes && patch.dcwEnv8.enabled;
    int dcwEnv8Hash = 0;
    if (dcwEnv8Active)
    {
        dcwEnv8Hash = patch.dcwEnv8.endStep * 31 + patch.dcwEnv8.sustainStep * 17
                    + (patch.dcwEnv8.enabled ? 1 : 0);
        for (int i = 0; i < 8; ++i)
            dcwEnv8Hash = dcwEnv8Hash * 31 + patch.dcwEnv8.steps[i].rate * 7
                        + patch.dcwEnv8.steps[i].level * 13;
    }

    // Re-render when any DCW-affecting parameter changes
    if (patch.line1.wave != lastWave
        || patch.line2.wave != lastWave2
        || patch.dcwValue != lastDcw
        || patch.dcwAttack != lastDcwAttack
        || patch.dcwDecay != lastDcwDecay
        || patch.dcwSustain != lastDcwSustain
        || patch.dcwRelease != lastDcwRelease
        || patch.dcwEnd != lastDcwEnd
        || patch.dcwKeyFollow != lastDcwKeyFollow
        || patch.line1.window != lastWindow
        || patch.line2.window != lastWindow2
        || (int) patch.useUpd933 != lastMode
        || patch.line1.level != lastLevel
        || patch.line2.level != lastLevel2
        || dcwEnv8Hash != lastDcwEnv8Hash
        || dcwEnv8Active != lastDcwEnv8Active)
    {
        lastWave = patch.line1.wave;
        lastWave2 = patch.line2.wave;
        lastDcw = patch.dcwValue;
        lastDcwAttack = patch.dcwAttack;
        lastDcwDecay = patch.dcwDecay;
        lastDcwSustain = patch.dcwSustain;
        lastDcwRelease = patch.dcwRelease;
        lastDcwEnd = patch.dcwEnd;
        lastDcwKeyFollow = patch.dcwKeyFollow;
        lastWindow = patch.line1.window;
        lastWindow2 = patch.line2.window;
        lastMode = (int) patch.useUpd933;
        lastLevel = patch.line1.level;
        lastLevel2 = patch.line2.level;
        lastDcwEnv8Hash = dcwEnv8Hash;
        lastDcwEnv8Active = dcwEnv8Active;

        // Clear selection if 8-stage DCW was deactivated.
        if (! dcwEnv8Active)
            selectedStep = -1;

        renderWaveform();
        renderEnvelope();
        repaint();
    }
}

void WaveformDisplay::renderEnvelope()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Render the DCW envelope contour matching the DSP exactly.
    // Uses the same timing constants and easing curves as EnvelopeGenerator.
    //
    // X axis: time (attack + decay + sustain hold + release)
    // Y axis: DCW amount (0-99), mapped from envelope value via:
    //   amount = dcwValue + (dcwEnd - dcwValue) * envValue
    //
    // The DCW envelope releases toward dcwEnd (releaseTarget=1.0), not back
    // to dcwValue — matching Voice::prepare() which sets dcw.setReleaseTarget(1.0f).

    const float startDcw = (float) patch.dcwValue;
    const float endDcw = (float) patch.dcwEnd;

    // Timing: same per-stage min/max as EnvelopeGenerator (now public constants).
    const double attackSec  = EnvelopeGenerator::secondsForTime ((float) patch.dcwAttack,
                                                                  EnvelopeGenerator::attackMin,
                                                                  EnvelopeGenerator::attackMax);
    const double decaySec   = EnvelopeGenerator::secondsForTime ((float) patch.dcwDecay,
                                                                  EnvelopeGenerator::decayMin,
                                                                  EnvelopeGenerator::decayMax);
    const double releaseSec = EnvelopeGenerator::secondsForTime ((float) patch.dcwRelease,
                                                                  EnvelopeGenerator::releaseMin,
                                                                  EnvelopeGenerator::releaseMax);
    const float sustainLevel = (float) patch.dcwSustain / 99.0f;
    constexpr float releaseTarget = 1.0f;  // DCW releases toward dcwEnd

    const double sustainHoldSec = 0.5;
    double totalSec = attackSec + decaySec + sustainHoldSec + releaseSec;
    if (totalSec <= 0.0)
        totalSec = 1.0;

    for (int i = 0; i < numEnvPoints; ++i)
    {
        const double t = (double) i / (double) (numEnvPoints - 1) * totalSec;
        float envValue = 0.0f;

        if (t < attackSec)
        {
            // Attack: two-stage smoothStep (matches EnvelopeGenerator with
            // attackPeakFraction=1.0). First half rises 0→1, second half flat.
            const float p = attackSec > 0.0 ? (float) (t / attackSec) : 1.0f;
            envValue = p < 0.5f ? EnvelopeGenerator::smoothStep (p * 2.0f) : 1.0f;
        }
        else if (t < attackSec + decaySec)
        {
            // Decay: easeOut from 1.0 to sustainLevel (matches DSP).
            const float p = decaySec > 0.0 ? (float) ((t - attackSec) / decaySec) : 1.0f;
            envValue = 1.0f + (sustainLevel - 1.0f) * EnvelopeGenerator::easeOut (p);
        }
        else if (t < attackSec + decaySec + sustainHoldSec)
        {
            // Sustain: hold at sustainLevel.
            envValue = sustainLevel;
        }
        else
        {
            // Release: curved tail from sustainLevel toward releaseTarget (1.0).
            // Matches DSP: current = from + (target - from) * pow(p, 0.6).
            const float p = releaseSec > 0.0
                ? (float) ((t - attackSec - decaySec - sustainHoldSec) / releaseSec)
                : 1.0f;
            envValue = sustainLevel + (releaseTarget - sustainLevel) * std::pow (p, 0.6f);
        }

        envValue = std::clamp (envValue, 0.0f, 1.0f);

        const float dcwAmount = startDcw + (endDcw - startDcw) * envValue;
        envelopePoints[(size_t) i] = dcwAmount / 99.0f;
    }
}

void WaveformDisplay::renderWaveform()
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    constexpr double sr = 48000.0;
    const double freq = sr / (double) numPoints;

    // Render at the sustain-level DCW amount so that tweaking parameters
    // visibly changes the waveform. In 8-stage mode, use the sustain step's
    // level (or end step if no sustain). In ADSR mode, use the ADSR sustain.
    float dcw = 0.0f;

    if (patch.use8StageEnvelopes && patch.dcwEnv8.enabled)
    {
        const int sustainStep = patch.dcwEnv8.sustainStep >= 0
            ? patch.dcwEnv8.sustainStep
            : patch.dcwEnv8.endStep;
        dcw = (float) patch.dcwEnv8.steps[std::clamp (sustainStep, 0, 7)].level;
    }
    else
    {
        const float startDcw = (float) patch.dcwValue;
        const float endDcw = (float) patch.dcwEnd;
        const float sustainEnv = (float) patch.dcwSustain / 99.0f;
        dcw = startDcw + (endDcw - startDcw) * sustainEnv;
    }

    if (patch.useUpd933)
    {
        // Mix both lines, matching Voice::renderInto()'s uPD933 path.
        Upd933Oscillator osc1, osc2;
        osc1.setSampleRate (sr);
        osc2.setSampleRate (sr);
        osc1.reset (0.0);
        osc2.reset (0.0);

        const int wave1 = std::clamp (patch.line1.wave, 0, 7);
        const int wave2 = std::clamp (patch.line2.wave, 0, 7);
        const int win1 = std::clamp (patch.line1.window, 0, 7);
        const int win2 = std::clamp (patch.line2.window, 0, 7);
        const float vol1 = std::clamp ((float) patch.line1.level / 99.0f, 0.0f, 1.0f);
        const float vol2 = std::clamp ((float) patch.line2.level / 99.0f, 0.0f, 1.0f);
        const float dcwNorm = std::clamp (dcw / 99.0f, 0.0f, 1.0f);

        for (int i = 0; i < numPoints; ++i)
        {
            const float l1 = osc1.process (freq, wave1, wave1, win1, dcwNorm, vol1);
            const float l2 = osc2.process (freq, wave2, wave2, win2, dcwNorm, vol2);
            points[(size_t) i] = l1 + l2;
        }
    }
    else
    {
        PhaseDistortionOscillator osc;
        osc.setSmoothing (1.0e6, sr);
        osc.primeAmount (dcw);
        osc.reset (0.0);
        const auto wave = static_cast<PhaseDistortionOscillator::Wave> (
            std::clamp (patch.line1.wave, 0, 2));
        const float level = (float) patch.line1.level / 99.0f;

        for (int i = 0; i < numPoints; ++i)
            points[(size_t) i] = osc.process (freq, dcw, wave, level, sr);
    }
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // LCD-style background
    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto area = getLocalBounds().reduced (6);
    auto labelArea = area.removeFromTop (12);

    const Patch patch = Parameters::readPatch (proc.parameters());
    const bool use8StageDcw = patch.use8StageEnvelopes && patch.dcwEnv8.enabled;

    // Split: left 45% = envelope, right 55% = waveform
    const int splitX = area.getX() + (int) ((float) area.getWidth() * 0.45f);
    auto envArea = area.withRight (splitX - 2);
    auto waveArea = area.withLeft (splitX + 2);

    // ---- Left: DCW envelope contour ----
    {
        g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
        g.drawHorizontalLine (envArea.getCentreY(), (float) envArea.getX(), (float) envArea.getRight());
        g.drawVerticalLine (envArea.getX(), (float) envArea.getY(), (float) envArea.getBottom());

        if (use8StageDcw)
        {
            // Render the actual 8-stage Rate/Level envelope with selection.
            Envelope8Renderer::draw (g, envArea, patch.dcwEnv8,
                                     colours::lcdText.withMultipliedAlpha (0.7f),
                                     colours::lcdText.withMultipliedAlpha (0.15f),
                                     colours::accent, selectedStep);

            g.setColour (colours::lcdText.withMultipliedAlpha (0.5f));
            g.setFont (printedFont (7.0f, true));

            juce::String envLabel = "DCW " + Envelope8Renderer::label (patch.dcwEnv8);
            if (selectedStep >= 0 && selectedStep < 8)
            {
                envLabel += " [" + juce::String (selectedStep + 1) + ":R"
                          + juce::String (patch.dcwEnv8.steps[selectedStep].rate)
                          + " L" + juce::String (patch.dcwEnv8.steps[selectedStep].level) + "]";
            }
            g.drawText (envLabel, envArea.removeFromTop (10), juce::Justification::centredLeft, false);
        }
        else
        {
            if (! envelopePoints.empty())
            {
                juce::Path path;
                const float w = (float) envArea.getWidth();
                const float h = (float) envArea.getHeight();

                for (int i = 0; i < (int) envelopePoints.size(); ++i)
                {
                    const float x = (float) envArea.getX() + w * (float) i / (float) (envelopePoints.size() - 1);
                    // DCW 0 at bottom, DCW 99 at top
                    const float y = (float) envArea.getBottom() - envelopePoints[(size_t) i] * h * 0.9f - h * 0.05f;

                    if (i == 0)
                        path.startNewSubPath (x, y);
                    else
                        path.lineTo (x, y);
                }

                // Fill under the envelope curve
                juce::Path fillPath = path;
                fillPath.lineTo ((float) envArea.getRight(), (float) envArea.getBottom());
                fillPath.lineTo ((float) envArea.getX(), (float) envArea.getBottom());
                fillPath.closeSubPath();
                g.setColour (colours::lcdText.withMultipliedAlpha (0.15f));
                g.fillPath (fillPath);

                g.setColour (colours::lcdText.withMultipliedAlpha (0.7f));
                g.strokePath (path, juce::PathStrokeType (1.0f));
            }

            // Label
            g.setColour (colours::lcdText.withMultipliedAlpha (0.5f));
            g.setFont (printedFont (7.0f, true));
            g.drawText ("DCW ENV", envArea.removeFromTop (10), juce::Justification::centredLeft, false);
        }
    }

    // ---- Right: waveform at current DCW ----
    {
        g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
        g.drawHorizontalLine (waveArea.getCentreY(), (float) waveArea.getX(), (float) waveArea.getRight());

        if (! points.empty())
        {
            juce::Path path;
            const float w = (float) waveArea.getWidth();
            const float h = (float) waveArea.getHeight();
            const float centreY = (float) waveArea.getCentreY();

            float peak = 0.001f;
            for (float p : points)
                peak = std::max (peak, std::abs (p));

            const float scale = 0.45f * h / peak;

            for (int i = 0; i < (int) points.size(); ++i)
            {
                const float x = (float) waveArea.getX() + w * (float) i / (float) (points.size() - 1);
                const float y = centreY - points[(size_t) i] * scale;

                if (i == 0)
                    path.startNewSubPath (x, y);
                else
                    path.lineTo (x, y);
            }

            g.setColour (colours::lcdText);
            g.strokePath (path, juce::PathStrokeType (1.4f));
        }
    }

    // ---- Label ----
    g.setColour (colours::lcdText.withMultipliedAlpha (0.85f));
    g.setFont (printedFont (8.0f, true));

    // Show the sustain-level DCW that the waveform is rendered at.
    float sustainDcw = 0.0f;
    if (use8StageDcw)
    {
        const int ss = patch.dcwEnv8.sustainStep >= 0
            ? patch.dcwEnv8.sustainStep : patch.dcwEnv8.endStep;
        sustainDcw = (float) patch.dcwEnv8.steps[std::clamp (ss, 0, 7)].level;
    }
    else
    {
        sustainDcw = (float) patch.dcwValue
            + ((float) patch.dcwEnd - (float) patch.dcwValue) * ((float) patch.dcwSustain / 99.0f);
    }

    juce::String label;
    if (patch.useUpd933)
    {
        label = juce::String ("uPD933 ")
              + Upd933Oscillator::waveName (patch.line1.wave)
              + " DCW:" + juce::String ((int) std::lround (sustainDcw));
        if (use8StageDcw)
            label += " " + Envelope8Renderer::label (patch.dcwEnv8);
    }
    else
    {
        const char* mathNames[] = { "SAW", "SQR", "PUL" };
        label = juce::String ("MATH ")
              + mathNames[std::clamp (patch.line1.wave, 0, 2)]
              + " DCW:" + juce::String ((int) std::lround (sustainDcw));
    }

    g.drawText (label, labelArea, juce::Justification::centredLeft, false);
}

} // namespace cz101
