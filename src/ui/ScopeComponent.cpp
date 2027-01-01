#include "ScopeComponent.h"

#include "LookAndFeel.h"

namespace cz101
{
ScopeComponent::ScopeComponent (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void ScopeComponent::timerCallback()
{
    peak = proc.getEngineStatus().peakLevel;
    activeVoices = proc.getEngineStatus().activeVoices;
    repaint();
}

void ScopeComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (colours::lcd);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (colours::panelDark);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto area = getLocalBounds().reduced (6);
    auto textArea = area.removeFromRight (72);

    // The waveform is the most recent 50 ms of audio, triggered on a rising
    // zero crossing so a steady note draws a steady shape.
    const auto& fifo = proc.scope();
    const int writePos = fifo.writePos.load (std::memory_order_relaxed);
    const int samples = juce::jmin (2500, ScopeFifo::size);
    const auto at = [&fifo, writePos, samples] (int i)
    {
        return fifo.samples[(size_t) ((writePos - samples + i + ScopeFifo::size * 4) % ScopeFifo::size)];
    };

    int trigger = 0;

    for (int i = 1; i < samples; ++i)
    {
        if (at (i - 1) < 0.0f && at (i) >= 0.0f)
        {
            trigger = i;
            break;
        }
    }

    const int width = area.getWidth();
    juce::Path path;

    for (int x = 0; x < width; ++x)
    {
        const int span = juce::jmax (1, samples - trigger);
        const int index = trigger + (x * span) / juce::jmax (1, width);
        const float sample = juce::jlimit (-1.0f, 1.0f, at (index) * 2.2f);
        const float y = (float) area.getCentreY() - sample * (float) area.getHeight() * 0.45f;

        if (x == 0)
            path.startNewSubPath ((float) area.getX(), y);
        else
            path.lineTo ((float) area.getX() + (float) x, y);
    }

    g.setColour (colours::lcd.withMultipliedAlpha (0.45f));

    for (int i = 1; i < 4; ++i)
    {
        const int y = area.getY() + area.getHeight() * i / 4;
        g.drawHorizontalLine (y, (float) area.getX(), (float) area.getRight());
    }

    g.setColour (colours::lcdTrace);
    g.strokePath (path, juce::PathStrokeType (1.4f));

    g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
    g.setFont (printedFont (10.0f, true));
    g.drawText ("VOICES " + juce::String (activeVoices) + "/8", textArea.removeFromTop (16),
                juce::Justification::centredRight, false);
    g.drawText ("DCW " + juce::String (juce::roundToInt (proc.getEngineStatus().lastDcw)), textArea,
                juce::Justification::centredRight, false);
    juce::ignoreUnused (peak);
}

} // namespace cz101
