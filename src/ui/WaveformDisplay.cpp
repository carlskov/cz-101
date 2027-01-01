#include "WaveformDisplay.h"

#include "LookAndFeel.h"
#include "Parameters.h"
#include "dsp/EnvelopeGenerator8.h"
#include "dsp/PhaseDistortionOscillator.h"
#include "dsp/Upd933Oscillator.h"

#include <algorithm>
#include <cmath>

namespace cz101
{
namespace
{
constexpr double previewSampleRate = 48000.0;

float envelopePreviewDcw (const Patch& patch, const Patch::Envelope8Data& env,
                          bool resonanceWave)
{
    if (patch.use8StageEnvelopes && env.enabled)
        return EnvelopeGenerator8::dcwHeldLevelForUI (env, resonanceWave);

    const float start = (float) patch.dcwValue;
    const float end = (float) patch.dcwEnd;
    return start + (end - start) * ((float) patch.dcwSustain / 99.0f);
}

bool usesResonanceWave (const Patch::Line& line)
{
    return line.wave == 6 || (line.wave2Present && line.wave2 == 6);
}

juce::String previewWaveName (int wave, bool useUpd933, bool mathCarrier = false)
{
    if (mathCarrier)
        return "CORE";

    if (useUpd933)
        return Upd933Oscillator::waveName (wave);

    static const char* names[] = { "SAW", "SQR", "PLS" };
    return names[std::clamp (wave, 0, 2)];
}

juce::String lineSelectName (int lineSelect)
{
    switch (lineSelect)
    {
        case 0:  return "1";
        case 1:  return "2";
        case 2:  return "1+1'";
        case 3:  return "1+2'";
        default: return "?";
    }
}

juce::String dcwText (float dcw)
{
    return juce::String ((int) std::lround (dcw));
}

void configureViewButton (juce::ToggleButton& button)
{
    button.setClickingTogglesState (true);
    button.setRadioGroupId (7401, juce::dontSendNotification);
}
}

WaveformPreviewData renderWaveformPreview (const Patch& patch, WaveformView view,
                                           int numPoints)
{
    const int count = std::max (2, numPoints);
    const double frequency = previewSampleRate / (double) count;
    const int lineSelect = std::clamp (patch.lineSelect, 0, 3);
    const bool shared = lineSelect == 2;
    const auto& line2 = shared ? patch.line1 : patch.line2;

    WaveformPreviewData result;
    result.source = patch;
    result.points.assign ((size_t) count, 0.0f);
    const bool resonance1 = usesResonanceWave (patch.line1);
    const bool resonance2 = usesResonanceWave (line2);
    result.line1Dcw = envelopePreviewDcw (patch, patch.dcwEnv8, resonance1);
    result.line2Dcw = result.line1Dcw;

    if (! shared && patch.use8StageEnvelopes && patch.dcwEnv8Line2.enabled)
        result.line2Dcw = envelopePreviewDcw (patch, patch.dcwEnv8Line2, resonance2);

    result.line1Wave = patch.line1.wave;
    result.line2Wave = patch.useUpd933 ? line2.wave : -1;
    result.line1Muted = lineSelect == 1;
    result.line2Muted = lineSelect == 0;
    result.line2UsesLine1 = shared;

    const bool include1 = view == WaveformView::line1
                       || (view == WaveformView::mix && ! result.line1Muted);
    const bool include2 = view == WaveformView::line2
                       || (view == WaveformView::mix && ! result.line2Muted);
    const float dcw1 = std::clamp (result.line1Dcw / 99.0f, 0.0f, 1.0f);
    const float dcw2 = std::clamp (result.line2Dcw / 99.0f, 0.0f, 1.0f);

    if (patch.useUpd933)
    {
        Upd933Oscillator osc1, osc2;
        osc1.setSampleRate (previewSampleRate);
        osc2.setSampleRate (previewSampleRate);
        osc1.reset (0.0);
        osc2.reset (0.0);

        const int w1a = std::clamp (patch.line1.wave, 0, 7);
        const int w1b = patch.line1.wave2Present ? std::clamp (patch.line1.wave2, 0, 7) : w1a;
        const int w2a = std::clamp (line2.wave, 0, 7);
        const int w2b = line2.wave2Present ? std::clamp (line2.wave2, 0, 7) : w2a;
        const int win1 = std::clamp (patch.line1.window, 0, 7);
        const int win2 = std::clamp (line2.window, 0, 7);

        for (int i = 0; i < count; ++i)
        {
            if (include1)
                result.points[(size_t) i] += osc1.process (frequency, w1a, w1b, win1, dcw1);
            if (include2)
                result.points[(size_t) i] += osc2.process (frequency, w2a, w2b, win2, dcw2);
        }
    }
    else
    {
        PhaseDistortionOscillator osc1, osc2;
        osc1.setSmoothing (1.0e6, previewSampleRate);
        osc2.setSmoothing (1.0e6, previewSampleRate);
        osc1.primeAmount (result.line1Dcw);
        osc2.primeAmount (result.line2Dcw);
        osc1.reset (0.0);
        osc2.reset (0.0);

        const auto wave1 = static_cast<PhaseDistortionOscillator::Wave> (
            std::clamp (patch.line1.wave, 0, 2));
        const float gain1 = PhaseDistortionOscillator::waveGain (wave1)
                          * (patch.resonance ? 1.4f : 1.0f);

        for (int i = 0; i < count; ++i)
        {
            if (include1)
                result.points[(size_t) i] += osc1.process (frequency, result.line1Dcw,
                                                           wave1, gain1, previewSampleRate);
            if (include2)
                result.points[(size_t) i] += osc2.processAtCarrierPhase (1.0f, frequency,
                                                                         previewSampleRate);
        }
    }

    return result;
}

WaveformDisplay::WaveformDisplay (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (false, true);

    const WaveformView views[] = { WaveformView::line1, WaveformView::line2, WaveformView::mix };
    juce::ToggleButton* buttons[] = { &line1Button, &line2Button, &mixButton };

    for (int i = 0; i < 3; ++i)
    {
        const auto selectedView = views[i];
        configureViewButton (*buttons[i]);
        addAndMakeVisible (*buttons[i]);
        buttons[i]->onClick = [this, selectedView] { setView (selectedView); };
    }

    line1Button.setTooltip ("Solo line-1 preview using line-1 DCW; patch mute is shown in the label");
    line2Button.setTooltip ("Solo line-2 preview using its effective DCW; sharing and fallback use line 1");
    mixButton.setTooltip ("Combined preview following the patch's line-select routing");

    setView (WaveformView::mix);
    startTimerHz (15);
}

void WaveformDisplay::setView (WaveformView newView)
{
    view = newView;
    line1Button.setToggleState (view == WaveformView::line1, juce::dontSendNotification);
    line2Button.setToggleState (view == WaveformView::line2, juce::dontSendNotification);
    mixButton.setToggleState (view == WaveformView::mix, juce::dontSendNotification);
    refreshPreview();
    repaint();
}

void WaveformDisplay::refreshPreview()
{
    preview = renderWaveformPreview (Parameters::readPatch (proc.parameters()), view, numPoints);
}

void WaveformDisplay::timerCallback()
{
    if (! isShowing())
        return;

    refreshPreview();
    repaint();
}

void WaveformDisplay::visibilityChanged()
{
    if (isShowing())
    {
        refreshPreview();
        repaint();
    }
}

void WaveformDisplay::resized()
{
    auto area = getLocalBounds().reduced (6);
    auto header = area.removeFromTop (18);
    auto buttons = header.removeFromRight (juce::jmin (124, header.getWidth()));

    mixButton.setBounds (buttons.removeFromRight (juce::jmin (48, buttons.getWidth())).reduced (2, 0));
    line2Button.setBounds (buttons.removeFromRight (juce::jmin (38, buttons.getWidth())).reduced (2, 0));
    line1Button.setBounds (buttons.removeFromRight (juce::jmin (38, buttons.getWidth())).reduced (2, 0));

    labelArea = header;
    waveformArea = area;
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    const Patch& patch = preview.source;
    juce::String label = patch.useUpd933 ? "uPD933 " : "MATH ";

    if (view == WaveformView::mix)
    {
        label += "MIX " + lineSelectName (patch.lineSelect) + "  ";
        bool hasLine = false;

        if (! preview.line1Muted)
        {
            label += "L1 " + previewWaveName (preview.line1Wave, patch.useUpd933)
                  + " DCW:" + dcwText (preview.line1Dcw);
            hasLine = true;
        }

        if (! preview.line2Muted)
        {
            if (hasLine)
                label += "  ";
            label += "L2 " + previewWaveName (preview.line2Wave, patch.useUpd933,
                                              ! patch.useUpd933)
                  + " DCW:" + dcwText (preview.line2Dcw);
            hasLine = true;
        }

        if (! hasLine)
            label += "NO LINES";
    }
    else
    {
        const bool line2 = view == WaveformView::line2;
        const int wave = line2 ? preview.line2Wave : preview.line1Wave;
        const float dcw = line2 ? preview.line2Dcw : preview.line1Dcw;
        const bool muted = line2 ? preview.line2Muted : preview.line1Muted;

        label += line2 ? "L2 " : "L1 ";
        label += previewWaveName (wave, patch.useUpd933, line2 && ! patch.useUpd933)
              + " DCW:" + dcwText (dcw);
        if (line2 && preview.line2UsesLine1)
            label += "  SHARED L1";
        if (muted)
            label += "  MUTED";
    }

    g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
    g.setFont (printedFont (8.0f, true));
    g.drawText (label, labelArea, juce::Justification::centredLeft, false);

    if (waveformArea.getWidth() <= 0 || waveformArea.getHeight() <= 0 || preview.points.empty())
        return;

    g.setColour (colours::lcd.withMultipliedAlpha (0.2f));
    g.drawHorizontalLine (waveformArea.getCentreY(), (float) waveformArea.getX(),
                          (float) waveformArea.getRight());

    float peak = 0.001f;
    for (const float point : preview.points)
        peak = std::max (peak, std::abs (point));

    const float width = (float) waveformArea.getWidth();
    const float height = (float) waveformArea.getHeight();
    const float centreY = (float) waveformArea.getCentreY();
    const float scale = 0.45f * height / peak;
    juce::Path path;

    for (size_t i = 0; i < preview.points.size(); ++i)
    {
        const float x = waveformArea.getX() + width * (float) i / (float) (preview.points.size() - 1);
        const float y = centreY - preview.points[i] * scale;
        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (colours::lcdTrace);
    g.strokePath (path, juce::PathStrokeType (1.4f));
}

} // namespace cz101
