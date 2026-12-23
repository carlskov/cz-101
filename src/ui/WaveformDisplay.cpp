#include "WaveformDisplay.h"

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
    setInterceptsMouseClicks (false, false);
    points.resize (numPoints);
    envelopePoints.resize (numEnvPoints);
    renderWaveform();
    renderEnvelope();
    startTimerHz (15);
}

void WaveformDisplay::timerCallback()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Re-render when any DCW-affecting parameter changes
    if (patch.line1.wave != lastWave
        || patch.dcwValue != lastDcw
        || patch.dcwAttack != lastDcwAttack
        || patch.dcwDecay != lastDcwDecay
        || patch.dcwSustain != lastDcwSustain
        || patch.dcwRelease != lastDcwRelease
        || patch.dcwEnd != lastDcwEnd
        || patch.dcwKeyFollow != lastDcwKeyFollow
        || patch.line1.window != lastWindow
        || (int) patch.useUpd933 != lastMode
        || patch.line1.level != lastLevel)
    {
        lastWave = patch.line1.wave;
        lastDcw = patch.dcwValue;
        lastDcwAttack = patch.dcwAttack;
        lastDcwDecay = patch.dcwDecay;
        lastDcwSustain = patch.dcwSustain;
        lastDcwRelease = patch.dcwRelease;
        lastDcwEnd = patch.dcwEnd;
        lastDcwKeyFollow = patch.dcwKeyFollow;
        lastWindow = patch.line1.window;
        lastMode = (int) patch.useUpd933;
        lastLevel = patch.line1.level;
        renderWaveform();
        renderEnvelope();
        repaint();
    }
}

void WaveformDisplay::renderEnvelope()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Render the DCW envelope contour: how the phase distortion amount
    // evolves from dcwValue through the envelope to dcwEnd.
    //
    // X axis: time (normalized 0-1 across attack+decay+sustain+release)
    // Y axis: DCW amount (0-99)
    //
    // We compute the envelope shape using the same timing model as the
    // EnvelopeGenerator, then map DCW amount = dcwValue + (dcwEnd - dcwValue) * env.

    const float startDcw = (float) patch.dcwValue;
    const float endDcw = (float) patch.dcwEnd;

    // Get envelope timing (same model as Voice::renderInto)
    const double attackSec = EnvelopeGenerator::secondsForTime ((float) patch.dcwAttack, 0.004, 1.2);
    const double decaySec = EnvelopeGenerator::secondsForTime ((float) patch.dcwDecay, 0.004, 1.2);
    const double releaseSec = EnvelopeGenerator::secondsForTime ((float) patch.dcwRelease, 0.004, 1.2);
    const float sustainLevel = (float) patch.dcwSustain / 99.0f;

    // Total time for normalization (attack + decay + sustain hold + release)
    const double sustainHoldSec = 0.5;  // fixed sustain display time
    double totalSec = attackSec + decaySec + sustainHoldSec + releaseSec;

    if (totalSec <= 0.0)
        totalSec = 1.0;

    for (int i = 0; i < numEnvPoints; ++i)
    {
        const double t = (double) i / (double) (numEnvPoints - 1) * totalSec;
        float envValue = 0.0f;

        if (t < attackSec)
        {
            // Attack: 0 -> 1.0
            envValue = attackSec > 0.0 ? (float) (t / attackSec) : 1.0f;
        }
        else if (t < attackSec + decaySec)
        {
            // Decay: 1.0 -> sustainLevel
            const double dt = decaySec > 0.0 ? (t - attackSec) / decaySec : 1.0;
            envValue = 1.0f + ((float) dt) * (sustainLevel - 1.0f);
        }
        else if (t < attackSec + decaySec + sustainHoldSec)
        {
            // Sustain: hold at sustainLevel
            envValue = sustainLevel;
        }
        else
        {
            // Release: sustainLevel -> 0
            const double rt = releaseSec > 0.0 ? (t - attackSec - decaySec - sustainHoldSec) / releaseSec : 1.0;
            envValue = sustainLevel * (1.0f - (float) rt);
        }

        envValue = std::clamp (envValue, 0.0f, 1.0f);

        // Map envelope value to DCW amount: startDcw + (endDcw - startDcw) * env
        const float dcwAmount = startDcw + (endDcw - startDcw) * envValue;
        envelopePoints[(size_t) i] = dcwAmount / 99.0f;  // normalize to 0-1
    }
}

void WaveformDisplay::renderWaveform()
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    constexpr double sr = 48000.0;
    const double freq = sr / (double) numPoints;
    const float dcw = (float) patch.dcwValue;
    const float level = (float) patch.line1.level / 99.0f;

    if (patch.useUpd933)
    {
        Upd933Oscillator osc;
        osc.setSampleRate (sr);
        osc.reset (0.0);
        const int wave = std::clamp (patch.line1.wave, 0, 7);
        const int window = std::clamp (patch.line1.window, 0, 7);
        const float dcwNorm = std::clamp (dcw / 99.0f, 0.0f, 1.0f);

        for (int i = 0; i < numPoints; ++i)
            points[(size_t) i] = osc.process (freq, wave, wave, window, dcwNorm, level);
    }
    else
    {
        PhaseDistortionOscillator osc;
        osc.setSmoothing (1.0e6, sr);
        osc.primeAmount (dcw);
        osc.reset (0.0);
        const auto wave = static_cast<PhaseDistortionOscillator::Wave> (
            std::clamp (patch.line1.wave, 0, 2));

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

    // Split: left 45% = envelope, right 55% = waveform
    const int splitX = area.getX() + (int) ((float) area.getWidth() * 0.45f);
    auto envArea = area.withRight (splitX - 2);
    auto waveArea = area.withLeft (splitX + 2);

    // ---- Left: DCW envelope contour ----
    {
        g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
        g.drawHorizontalLine (envArea.getCentreY(), (float) envArea.getX(), (float) envArea.getRight());
        g.drawVerticalLine (envArea.getX(), (float) envArea.getY(), (float) envArea.getBottom());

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
    const Patch patch = Parameters::readPatch (proc.parameters());
    g.setColour (colours::lcdText.withMultipliedAlpha (0.85f));
    g.setFont (printedFont (8.0f, true));

    juce::String label;
    if (patch.useUpd933)
    {
        label = juce::String ("uPD933 ")
              + Upd933Oscillator::waveName (patch.line1.wave)
              + " DCW " + juce::String (patch.dcwValue)
              + "->" + juce::String (patch.dcwEnd);
    }
    else
    {
        const char* mathNames[] = { "SAW", "SQR", "PUL" };
        label = juce::String ("MATH ")
              + mathNames[std::clamp (patch.line1.wave, 0, 2)]
              + " DCW " + juce::String (patch.dcwValue);
    }

    g.drawText (label, labelArea, juce::Justification::centredLeft, false);
}

} // namespace cz101
