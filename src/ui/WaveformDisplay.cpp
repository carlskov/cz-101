#include "WaveformDisplay.h"

#include "LookAndFeel.h"
#include "Parameters.h"
#include "dsp/PhaseDistortionOscillator.h"
#include "dsp/Upd933Oscillator.h"

namespace cz101
{
WaveformDisplay::WaveformDisplay (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (false, false);
    points.resize (numPoints);
    renderWaveform();
    startTimerHz (15);
}

void WaveformDisplay::timerCallback()
{
    const Patch patch = Parameters::readPatch (proc.parameters());

    // Re-render only when a waveform-affecting parameter changed
    if (patch.line1.wave != lastWave
        || patch.dcwValue != lastDcw
        || patch.line1.window != lastWindow
        || (int) patch.useUpd933 != lastMode
        || patch.line1.level != lastLevel)
    {
        lastWave = patch.line1.wave;
        lastDcw = patch.dcwValue;
        lastWindow = patch.line1.window;
        lastMode = (int) patch.useUpd933;
        lastLevel = patch.line1.level;
        renderWaveform();
        repaint();
    }
}

void WaveformDisplay::renderWaveform()
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    constexpr double sr = 48000.0;
    // One cycle in numPoints samples: freq = sr / numPoints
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
        osc.setSmoothing (1.0e6, sr);   // instant — no smoothing for preview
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

    // LCD-style background matching the scope
    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto area = getLocalBounds().reduced (6);
    auto labelArea = area.removeFromTop (14);

    // Center line
    g.setColour (colours::lcd.withMultipliedAlpha (0.3f));
    g.drawHorizontalLine (area.getCentreY(), (float) area.getX(), (float) area.getRight());

    // Draw the waveform
    if (! points.empty())
    {
        juce::Path path;
        const float w = (float) area.getWidth();
        const float h = (float) area.getHeight();
        const float centreY = (float) area.getCentreY();

        // Find peak for normalization
        float peak = 0.001f;
        for (float p : points)
            peak = std::max (peak, std::abs (p));

        const float scale = 0.45f * h / peak;

        for (int i = 0; i < (int) points.size(); ++i)
        {
            const float x = (float) area.getX() + w * (float) i / (float) (points.size() - 1);
            const float y = centreY - points[(size_t) i] * scale;

            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }

        g.setColour (colours::lcdText);
        g.strokePath (path, juce::PathStrokeType (1.4f));
    }

    // Label showing current settings
    const Patch patch = Parameters::readPatch (proc.parameters());
    g.setColour (colours::lcdText.withMultipliedAlpha (0.85f));
    g.setFont (printedFont (9.0f, true));

    juce::String label;
    if (patch.useUpd933)
    {
        label = juce::String ("uPD933 ")
              + Upd933Oscillator::waveName (patch.line1.wave)
              + " W" + juce::String (patch.line1.window)
              + " DCW " + juce::String (patch.dcwValue);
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
