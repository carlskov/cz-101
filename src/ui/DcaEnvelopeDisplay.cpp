#include "DcaEnvelopeDisplay.h"

#include "Envelope8Renderer.h"
#include "LookAndFeel.h"
#include "Parameters.h"
#include "dsp/EnvelopeGenerator.h"

namespace cz101
{
DcaEnvelopeDisplay::DcaEnvelopeDisplay (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (true, false);
    envelopePoints.resize (numPoints);
    renderEnvelope();
    startTimerHz (15);
}

Envelope8Renderer::Options DcaEnvelopeDisplay::renderOptions() const noexcept
{
    const double sampleRate = proc.getSampleRate();
    return Envelope8Renderer::Options (proc.getEngineStatus().lastNote, false,
                                       sampleRate > 0.0 ? sampleRate : 40000.0);
}

void DcaEnvelopeDisplay::mouseDown (const juce::MouseEvent& e)
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    if (! (patch.use8StageEnvelopes && patch.dcaEnv8.enabled))
        return;

    auto area = getLocalBounds().reduced (6);
    area.removeFromTop (12);  // label area

    if (e.mods.isRightButtonDown())
    {
        // Right-click: toggle sustain point at the clicked step.
        const int step = Envelope8Renderer::hitTest (e.position, area, patch.dcaEnv8, renderOptions());
        if (step >= 0)
        {
            auto env8 = proc.parameters().state.getChildWithName ("env8");
            if (env8.isValid())
            {
                auto node = env8.getChildWithName ("dca");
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
        // Shift+click: set end step to the clicked step.
        const int step = Envelope8Renderer::hitTest (e.position, area, patch.dcaEnv8, renderOptions());
        if (step >= 0)
        {
            auto env8 = proc.parameters().state.getChildWithName ("env8");
            if (env8.isValid())
            {
                auto node = env8.getChildWithName ("dca");
                if (node.isValid())
                {
                    node.setProperty ("endStep", step, nullptr);
                    // If sustain was beyond the new end step, clear it.
                    const int sustain = (int) node.getProperty ("sustainStep", -1);
                    if (sustain > step)
                        node.setProperty ("sustainStep", -1, nullptr);
                    // Re-enable if disabled.
                    if (! (bool) node.getProperty ("enabled", false))
                        node.setProperty ("enabled", true, nullptr);
                    repaint();
                }
            }
        }
        return;
    }

    // Left-click: select step and begin drag.
    const int step = Envelope8Renderer::hitTest (e.position, area, patch.dcaEnv8, renderOptions());
    if (step >= 0)
    {
        selectedStep = step;
        isDragging = true;
        dragStartPos = e.position;
        dragStartRate = patch.dcaEnv8.steps[step].rate;
        dragStartLevel = patch.dcaEnv8.steps[step].level;
        repaint();
    }
}

void DcaEnvelopeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (! isDragging || selectedStep < 0)
        return;

    auto env8 = proc.parameters().state.getChildWithName ("env8");
    if (! env8.isValid())
        return;

    auto node = env8.getChildWithName ("dca");
    if (! node.isValid())
        return;

    const float deltaX = e.position.x - dragStartPos.x;
    const float deltaY = e.position.y - dragStartPos.y;

    // Horizontal drag → RATE (0-99). 200px = full range.
    // Vertical drag → LEVEL (0-99). 100px = full range (up = increase).
    const int newRate = std::clamp (dragStartRate + (int) (deltaX / 2.0f), 0, 99);
    const int newLevel = std::clamp (dragStartLevel - (int) (deltaY), 0, 99);

    node.setProperty ("rate" + juce::String (selectedStep), newRate, nullptr);
    node.setProperty ("level" + juce::String (selectedStep), newLevel, nullptr);

    // Ensure the envelope is enabled (re-activate if it was disabled).
    if (! (bool) node.getProperty ("enabled", false))
        node.setProperty ("enabled", true, nullptr);

    repaint();
}

void DcaEnvelopeDisplay::mouseUp (const juce::MouseEvent&)
{
    isDragging = false;
}

void DcaEnvelopeDisplay::mouseWheelMove (const juce::MouseEvent& e,
                                          const juce::MouseWheelDetails& wheel)
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    if (! (patch.use8StageEnvelopes && patch.dcaEnv8.enabled))
        return;

    auto area = getLocalBounds().reduced (6);
    area.removeFromTop (12);

    const int step = Envelope8Renderer::hitTest (e.position, area, patch.dcaEnv8, renderOptions());
    if (step < 0)
        return;

    auto env8 = proc.parameters().state.getChildWithName ("env8");
    if (! env8.isValid())
        return;

    auto node = env8.getChildWithName ("dca");
    if (! node.isValid())
        return;

    const int currentRate = (int) node.getProperty ("rate" + juce::String (step),
                                                      patch.dcaEnv8.steps[step].rate);
    const int delta = wheel.deltaY > 0 ? 1 : -1;
    const int newRate = std::clamp (currentRate + delta, 0, 99);
    node.setProperty ("rate" + juce::String (step), newRate, nullptr);

    if (! (bool) node.getProperty ("enabled", false))
        node.setProperty ("enabled", true, nullptr);

    repaint();
}

void DcaEnvelopeDisplay::timerCallback()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Check if 8-stage data changed (compare a hash of the env8 data).
    const bool env8Active = patch.use8StageEnvelopes && patch.dcaEnv8.enabled;
    int env8Hash = 0;
    if (env8Active)
    {
        env8Hash = patch.dcaEnv8.endStep * 31 + patch.dcaEnv8.sustainStep * 17
                 + patch.dcaEnv8.keyFollowScale * 11
                 + proc.getEngineStatus().lastNote
                 + (int) proc.getSampleRate()
                 + (patch.dcaEnv8.enabled ? 1 : 0);
        for (int i = 0; i < 8; ++i)
            env8Hash = env8Hash * 31 + patch.dcaEnv8.steps[i].rate * 7
                     + patch.dcaEnv8.steps[i].level * 13
                     + (patch.dcaEnv8.steps[i].directionDown ? 1 : 0);
    }

    if (patch.dcaAttack != lastAttack
        || patch.dcaDecay != lastDecay
        || patch.dcaSustain != lastSustain
        || patch.dcaRelease != lastRelease
        || env8Hash != lastEnv8Hash
        || env8Active != lastEnv8Active)
    {
        lastAttack = patch.dcaAttack;
        lastDecay = patch.dcaDecay;
        lastSustain = patch.dcaSustain;
        lastRelease = patch.dcaRelease;
        lastEnv8Hash = env8Hash;
        lastEnv8Active = env8Active;

        // Clear selection if 8-stage mode was deactivated.
        if (! env8Active)
            selectedStep = -1;

        renderEnvelope();
        repaint();
    }
}

void DcaEnvelopeDisplay::renderEnvelope()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    const double attackSec = EnvelopeGenerator::secondsForTime ((float) patch.dcaAttack, 0.004, 1.2);
    const double decaySec = EnvelopeGenerator::secondsForTime ((float) patch.dcaDecay, 0.004, 1.2);
    const double releaseSec = EnvelopeGenerator::secondsForTime ((float) patch.dcaRelease, 0.004, 1.2);
    const float sustainLevel = (float) patch.dcaSustain / 99.0f;

    const double sustainHoldSec = 0.5;
    double totalSec = attackSec + decaySec + sustainHoldSec + releaseSec;
    if (totalSec <= 0.0) totalSec = 1.0;

    for (int i = 0; i < numPoints; ++i)
    {
        const double t = (double) i / (double) (numPoints - 1) * totalSec;
        float envValue = 0.0f;

        if (t < attackSec)
            envValue = attackSec > 0.0 ? (float) (t / attackSec) : 1.0f;
        else if (t < attackSec + decaySec)
        {
            const double dt = decaySec > 0.0 ? (t - attackSec) / decaySec : 1.0;
            envValue = 1.0f + ((float) dt) * (sustainLevel - 1.0f);
        }
        else if (t < attackSec + decaySec + sustainHoldSec)
            envValue = sustainLevel;
        else
        {
            const double rt = releaseSec > 0.0 ? (t - attackSec - decaySec - sustainHoldSec) / releaseSec : 1.0;
            envValue = sustainLevel * (1.0f - (float) rt);
        }

        envelopePoints[(size_t) i] = std::clamp (envValue, 0.0f, 1.0f);
    }
}

void DcaEnvelopeDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto area = getLocalBounds().reduced (6);
    auto labelArea = area.removeFromTop (12);

    const Patch patch = Parameters::readPatch (proc.parameters());
    const bool use8Stage = patch.use8StageEnvelopes && patch.dcaEnv8.enabled;

    // Baseline
    g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
    g.drawHorizontalLine (area.getBottom() - 2, (float) area.getX(), (float) area.getRight());

    if (use8Stage)
    {
        // Render the actual 8-stage Rate/Level envelope with selection highlight.
        Envelope8Renderer::draw (g, area, patch.dcaEnv8,
                                 colours::lcdTrace.withMultipliedAlpha (0.8f),
                                 colours::lcdTrace.withMultipliedAlpha (0.15f),
                                 colours::accent, selectedStep, renderOptions());

        g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
        g.setFont (printedFont (8.0f, true));

        juce::String labelText = "DCA " + Envelope8Renderer::label (patch.dcaEnv8,
                                                                    renderOptions());
        if (selectedStep >= 0 && selectedStep < 8)
        {
            labelText += "  [" + juce::String (selectedStep + 1) + ": R"
                       + juce::String (patch.dcaEnv8.steps[selectedStep].rate)
                       + " L" + juce::String (patch.dcaEnv8.steps[selectedStep].level) + "]";
        }
        g.drawText (labelText, labelArea, juce::Justification::centredLeft, false);
    }
    else
    {
        // Render ADSR approximation.
        if (! envelopePoints.empty())
        {
            juce::Path path;
            const float w = (float) area.getWidth();
            const float h = (float) area.getHeight();

            for (int i = 0; i < (int) envelopePoints.size(); ++i)
            {
                const float x = (float) area.getX() + w * (float) i / (float) (envelopePoints.size() - 1);
                const float y = (float) area.getBottom() - envelopePoints[(size_t) i] * h * 0.9f - 2.0f;

                if (i == 0)
                    path.startNewSubPath (x, y);
                else
                    path.lineTo (x, y);
            }

            juce::Path fillPath = path;
            fillPath.lineTo ((float) area.getRight(), (float) area.getBottom());
            fillPath.lineTo ((float) area.getX(), (float) area.getBottom());
            fillPath.closeSubPath();
            g.setColour (colours::lcdTrace.withMultipliedAlpha (0.15f));
            g.fillPath (fillPath);

            g.setColour (colours::lcdTrace.withMultipliedAlpha (0.8f));
            g.strokePath (path, juce::PathStrokeType (1.2f));
        }

        g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
        g.setFont (printedFont (8.0f, true));
        g.drawText ("DCA  A" + juce::String (patch.dcaAttack)
                  + " D" + juce::String (patch.dcaDecay)
                  + " S" + juce::String (patch.dcaSustain)
                  + " R" + juce::String (patch.dcaRelease),
                  labelArea, juce::Justification::centredLeft, false);
    }
}

} // namespace cz101
