#include "DcaEnvelopeDisplay.h"

#include "LookAndFeel.h"
#include "Parameters.h"
#include "dsp/EnvelopeGenerator.h"

namespace cz101
{
DcaEnvelopeDisplay::DcaEnvelopeDisplay (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (false, false);
    envelopePoints.resize (numPoints);
    renderEnvelope();
    startTimerHz (15);
}

void DcaEnvelopeDisplay::timerCallback()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    if (patch.dcaAttack != lastAttack
        || patch.dcaDecay != lastDecay
        || patch.dcaSustain != lastSustain
        || patch.dcaRelease != lastRelease)
    {
        lastAttack = patch.dcaAttack;
        lastDecay = patch.dcaDecay;
        lastSustain = patch.dcaSustain;
        lastRelease = patch.dcaRelease;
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

    // Baseline
    g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
    g.drawHorizontalLine (area.getBottom() - 2, (float) area.getX(), (float) area.getRight());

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

        // Fill under the curve
        juce::Path fillPath = path;
        fillPath.lineTo ((float) area.getRight(), (float) area.getBottom());
        fillPath.lineTo ((float) area.getX(), (float) area.getBottom());
        fillPath.closeSubPath();
        g.setColour (colours::lcdText.withMultipliedAlpha (0.15f));
        g.fillPath (fillPath);

        g.setColour (colours::lcdText.withMultipliedAlpha (0.8f));
        g.strokePath (path, juce::PathStrokeType (1.2f));
    }

    // Label
    const Patch patch = Parameters::readPatch (proc.parameters());
    g.setColour (colours::lcdText.withMultipliedAlpha (0.7f));
    g.setFont (printedFont (8.0f, true));
    g.drawText ("DCA  A" + juce::String (patch.dcaAttack)
              + " D" + juce::String (patch.dcaDecay)
              + " S" + juce::String (patch.dcaSustain)
              + " R" + juce::String (patch.dcaRelease),
              labelArea, juce::Justification::centredLeft, false);
}

} // namespace cz101
