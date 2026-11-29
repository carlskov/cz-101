#include "PluginEditor.h"

#include "PresetManager.h"



namespace cz101
{
CZ101Editor::CZ101Editor (CZ101Processor& processor)
    : AudioProcessorEditor (&processor),
      proc (processor),
      keyboard (processor.keyboard(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    programSelector = std::make_unique<ProgramSelector> (
        [this] { return proc.presets().getCurrentIndex(); },
        [this] (int index) { proc.presets().loadProgram (index); });
    programSelector->setBounds (188, 16, 330, 32);
    addAndMakeVisible (*programSelector);

    scope = std::make_unique<ScopeComponent> (proc);
    scope->setBounds (840, 14, 330, 36);
    addAndMakeVisible (*scope);

    addAndMakeVisible (panelTone);
    addAndMakeVisible (panelEnvelope);
    addAndMakeVisible (panelMod);

    const std::array<int, 12> toneIds { pid::line1Wave, pid::line1Level, pid::line2Wave,
                                        pid::line2Level, pid::resonance, pid::dcwValue,
                                        pid::dcwAttack, pid::dcwDecay, pid::dcwSustain,
                                        pid::dcwRelease, pid::dcwEnd, pid::dcwKeyFollow };

    for (size_t i = 0; i < toneStrips.size(); ++i)
    {
        toneStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), toneIds[i]);
        panelTone.addAndMakeVisible (*toneStrips[i]);
    }

    const std::array<int, 6> envelopeIds { pid::dcaAttack, pid::dcaDecay, pid::dcaSustain,
                                           pid::dcaRelease, pid::dcaKeyFollow, pid::dcaVelocity };

    for (size_t i = 0; i < envelopeStrips.size(); ++i)
    {
        envelopeStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), envelopeIds[i]);
        panelEnvelope.addAndMakeVisible (*envelopeStrips[i]);
    }

    const std::array<int, 6> modIds { pid::vibrato, pid::vibratoDelay, pid::vibratoWave,
                                      pid::pitchEnv, pid::modLevel, pid::noiseLevel };

    for (size_t i = 0; i < modStrips.size(); ++i)
    {
        modStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), modIds[i]);
        panelMod.addAndMakeVisible (*modStrips[i]);
    }

    addAndMakeVisible (chorusStrip);
    addAndMakeVisible (outputStrip);

    addAndMakeVisible (keyboard);
    keyboard.setKeyWidth (20.0f);
    keyboard.setAvailableRange (36, 96);
    keyboard.setLowestVisibleKey (48);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setOctaveForMiddleC (4);

    initButton.setTooltip ("First factory program");
    panicButton.setTooltip ("All notes off");
    initButton.onClick = [this] { proc.presets().loadProgram (0); };
    panicButton.onClick = [this] { proc.keyboard().allNotesOff (0); };
    addAndMakeVisible (initButton);
    addAndMakeVisible (panicButton);

    setResizable (true, true);
    setResizeLimits (960, 600, 1700, 1000);
    setSize (1180, 720);

    startTimerHz (10);
}

CZ101Editor::~CZ101Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CZ101Editor::timerCallback()
{
    if (programSelector != nullptr)
        programSelector->refresh();
}

void CZ101Editor::paint (juce::Graphics& g)
{
    g.fillAll (colours::body);

    // Top strip with the CZ wordmark.
    auto header = getLocalBounds().removeFromTop (64).toFloat();
    juce::ColourGradient gradient (colours::panel.brighter (0.12f), header.getTopLeft(),
                                   colours::panel.darker (0.3f), header.getBottomLeft(), false);
    g.setGradientFill (gradient);
    g.fillRect (header);
    g.setColour (colours::panelDark);
    g.drawLine (0.0f, header.getBottom(), (float) getWidth(), header.getBottom(), 1.5f);

    auto logoArea = header.toNearestInt().reduced (12, 8).removeFromLeft (196);
    g.setColour (colours::accent);
    g.fillRoundedRectangle (logoArea.toFloat(), 3.0f);
    g.setColour (colours::panelDark);
    g.setFont (printedFont (26.0f, true));
    g.drawText ("CZ-101", logoArea.reduced (10, 0).withTrimmedBottom (9), juce::Justification::centredLeft, false);
    g.setColour (juce::Colour::fromRGB (255, 255, 255));
    g.setFont (printedFont (7.5f, true));
    g.drawText ("PHASE DISTORTION SYNTH", logoArea.reduced (12, 0).withTrimmedTop (33),
                juce::Justification::centredLeft, false);
}

void CZ101Editor::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto header = area.removeFromTop (40);

    header.removeFromLeft (186);                       // logo space
    programSelector->setBounds (header.removeFromLeft (330).reduced (2, 0));
    initButton.setBounds (header.removeFromLeft (52).reduced (3, 8));
    panicButton.setBounds (header.removeFromLeft (58).reduced (3, 8));
    scope->setBounds (header.removeFromRight (juce::jmin (330, header.getWidth())).reduced (2, 0));

    area.removeFromTop (8);

    auto bottom = area.removeFromBottom (78);
    auto controlArea = bottom.removeFromRight (290);
    keyboard.setBounds (bottom);
    chorusStrip.setBounds (controlArea.removeFromTop (39));
    outputStrip.setBounds (controlArea);

    area.removeFromBottom (8);

    const auto layoutStrips = [] (const SectionPanel& panel, auto& strips, int columnsPerRow)
    {
        const auto content = panel.getContentArea();
        const int count = (int) strips.size();
        const int rows = (count + columnsPerRow - 1) / columnsPerRow;
        const int cellW = content.getWidth() / columnsPerRow;
        const int cellH = content.getHeight() / rows;
        int index = 0;

        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < columnsPerRow && index < count; ++c, ++index)
                strips[(size_t) index]->setBounds (juce::Rectangle<int> (c * cellW, r * cellH, cellW, cellH)
                                                       .reduced (6, 3));
    };

    // Two rows of six tone parameters, then two rows of three each.
    const int gap = 8;
    panelTone.setBounds (area.removeFromTop (160));
    area.removeFromTop (gap);
    panelEnvelope.setBounds (area.removeFromTop (juce::roundToInt ((float) area.getHeight() * 0.52f)));
    area.removeFromTop (gap);
    panelMod.setBounds (area);

    layoutStrips (panelTone, toneStrips, 6);
    layoutStrips (panelEnvelope, envelopeStrips, 3);
    layoutStrips (panelMod, modStrips, 3);
}

} // namespace cz101

//==============================================================================
juce::AudioProcessorEditor* cz101::makeEditor (CZ101Processor& processor)
{
    return new cz101::CZ101Editor (processor);
}
