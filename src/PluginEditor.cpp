#include "PluginEditor.h"

#include "PresetManager.h"



namespace cz101
{
namespace
{
constexpr int headerHeight      = 64;   // the band paint() draws
constexpr int logoWidth         = 196;  // painted CZ-101 wordmark
constexpr int programWidth      = 330;  // program selector LCD
constexpr int scopeWidth        = 330;
constexpr int keyboardRowHeight = 78;
constexpr int patchStripWidth   = 290;
constexpr int stripMinHeight    = 48;   // keeps the -/+ keys usable when squeezed
constexpr int stripMaxHeight    = 68;

/** Lays a panel's strips out on a rows x columns grid. Strips keep a sane,
    fixed-ish height (centred in their cell) so shrinking or growing the
    window never crushes or grotesquely stretches them. */
template <typename Strips>
void layoutStrips (SectionPanel& panel, Strips& strips, int columnsPerRow)
{
    const auto content = panel.getContentArea();
    const int count = (int) strips.size();
    const int rows = (count + columnsPerRow - 1) / columnsPerRow;
    const int cellW = content.getWidth() / columnsPerRow;
    const int cellH = content.getHeight() / rows;
    const int stripH = juce::jlimit (stripMinHeight, stripMaxHeight, cellH);
    int index = 0;

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columnsPerRow && index < count; ++c, ++index)
        {
            const auto cell = juce::Rectangle<int> (content.getX() + c * cellW,
                                                    content.getY() + r * cellH,
                                                    cellW, cellH);
            strips[(size_t) index]->setBounds (cell.withSizeKeepingCentre (cell.getWidth() - 12, stripH));
        }
}

/** White keys in a MIDI range, used to stretch the keyboard over its row. */
int countWhiteKeys (int firstKey, int lastKey)
{
    int white = 0;

    for (int note = firstKey; note <= lastKey; ++note)
        if (! juce::MidiMessage::isMidiNoteBlack (note))
            ++white;

    return white;
}
}

CZ101Editor::CZ101Editor (CZ101Processor& processor)
    : AudioProcessorEditor (&processor),
      proc (processor),
      keyboard (processor.keyboard(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    programSelector = std::make_unique<ProgramSelector> (
        [this] { return proc.presets().getCurrentIndex(); },
        [this] (int index) { proc.presets().loadProgram (index); });
    addAndMakeVisible (*programSelector);

    scope = std::make_unique<ScopeComponent> (proc);
    addAndMakeVisible (*scope);

    waveformDisplay = std::make_unique<WaveformDisplay> (proc);
    addAndMakeVisible (*waveformDisplay);

    addAndMakeVisible (panelTone);
    addAndMakeVisible (panelEnvelope);
    addAndMakeVisible (panelMod);

    const std::array<int, 13> toneIds { pid::line1Wave, pid::line1Level, pid::line2Wave,
                                        pid::line2Level, pid::resonance, pid::oscMode,
                                        pid::dcwValue, pid::dcwAttack, pid::dcwDecay,
                                        pid::dcwSustain, pid::dcwRelease, pid::dcwEnd,
                                        pid::dcwKeyFollow };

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

    const std::array<int, 9> modIds { pid::vibrato, pid::vibratoRate, pid::vibratoDelay,
                                      pid::vibratoWave, pid::pitchEnv, pid::pitchEnvDir,
                                      pid::modLevel, pid::noiseLevel, pid::detune };

    for (size_t i = 0; i < modStrips.size(); ++i)
    {
        modStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), modIds[i]);
        panelMod.addAndMakeVisible (*modStrips[i]);
    }

    addAndMakeVisible (chorusStrip);
    addAndMakeVisible (outputStrip);

    addAndMakeVisible (keyboard);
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
    auto bounds = getLocalBounds();

    // Header: the controls sit centred inside the same 64px band paint()
    // draws, so nothing overlaps the painted wordmark or the separator line.
    auto header = bounds.removeFromTop (headerHeight).reduced (12, 0);
    header.removeFromLeft (logoWidth + 12);             // painted CZ-101 wordmark
    programSelector->setBounds (header.removeFromLeft (programWidth)
                                    .withSizeKeepingCentre (programWidth, 36));
    initButton.setBounds  (header.removeFromLeft (56).withSizeKeepingCentre (48, 30));
    panicButton.setBounds (header.removeFromLeft (60).withSizeKeepingCentre (52, 30));

    // Right side of header: waveform display + scope, split the available space
    const int rightWidth = header.getWidth();
    const int waveW = juce::jmin (280, juce::jmax (0, rightWidth / 2 - 4));
    const int scopeW = juce::jmin (scopeWidth, juce::jmax (0, rightWidth - waveW - 8));

    if (scopeW >= 100)
        scope->setBounds (header.removeFromRight (scopeW).withSizeKeepingCentre (scopeW, 40));

    if (waveW >= 100)
        waveformDisplay->setBounds (header.removeFromRight (waveW).withSizeKeepingCentre (waveW, 40));

    // Body: three equal section panels above a keyboard row.
    auto body = bounds.reduced (12, 0);
    body.removeFromTop (10);
    body.removeFromBottom (12);

    auto bottom = body.removeFromBottom (keyboardRowHeight);
    auto patchArea = bottom.removeFromRight (patchStripWidth);
    keyboard.setBounds (bottom);
    chorusStrip.setBounds (patchArea.removeFromTop (keyboardRowHeight / 2));
    outputStrip.setBounds (patchArea);

    const int gap = 8;
    const int panelHeight = (body.getHeight() - 2 * gap) / 3;

    panelTone.setBounds (body.removeFromTop (panelHeight));
    body.removeFromTop (gap);
    panelEnvelope.setBounds (body.removeFromTop (panelHeight));
    body.removeFromTop (gap);
    panelMod.setBounds (body);

    layoutStrips (panelTone, toneStrips, 6);
    layoutStrips (panelEnvelope, envelopeStrips, 3);
    layoutStrips (panelMod, modStrips, 3);

    // Keyboard: stretch the keys so the visible range fills its row exactly.
    const int whiteKeys = countWhiteKeys (keyboard.getLowestVisibleKey(),
                                          keyboard.getRangeEnd());

    if (whiteKeys > 0 && keyboard.getWidth() > 0)
        keyboard.setKeyWidth ((float) keyboard.getWidth() / (float) whiteKeys);
}

} // namespace cz101

//==============================================================================
juce::AudioProcessorEditor* cz101::makeEditor (CZ101Processor& processor)
{
    return new cz101::CZ101Editor (processor);
}
