#include "PluginEditor.h"

#include "PresetManager.h"
#include "SysexParser.h"
#include "SysexWriter.h"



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
    window never crushes or grotesquely stretches them.
    Pass areaOverride to lay out within a sub-region (e.g. reserving space
    for a visualization display). */
template <typename Strips>
void layoutStrips (SectionPanel& panel, Strips& strips, int columnsPerRow,
                   juce::Rectangle<int> areaOverride = {})
{
    const auto content = areaOverride.isEmpty() ? panel.getContentArea() : areaOverride;
    int count = 0;
    for (const auto& strip : strips)
        if (strip->isVisible())
            ++count;

    if (count == 0)
        return;

    const int rows = (count + columnsPerRow - 1) / columnsPerRow;
    const int cellW = content.getWidth() / columnsPerRow;
    const int cellH = content.getHeight() / rows;
    const int stripH = juce::jlimit (stripMinHeight, stripMaxHeight, cellH);
    int visibleIndex = 0;

    for (auto& strip : strips)
    {
        if (! strip->isVisible())
            continue;

        const int r = visibleIndex / columnsPerRow;
        const int c = visibleIndex % columnsPerRow;
        const auto cell = juce::Rectangle<int> (content.getX() + c * cellW,
                                                content.getY() + r * cellH,
                                                cellW, cellH);
        strip->setBounds (cell.withSizeKeepingCentre (cell.getWidth() - 12, stripH));
        ++visibleIndex;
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

    // Pick up library changes made by other editor instances before building
    // the menu. Already-open editors do not continuously poll the directory.
    proc.presets().reloadUserPresets();

    programSelector = std::make_unique<ProgramSelector> (proc.presets(),
        [this] { return proc.presets().getCurrentIndex(); },
        [this] (int index)
        {
            proc.setCurrentProgram (index);
            proc.updateHostDisplay();
        });
    addAndMakeVisible (*programSelector);

    scope = std::make_unique<ScopeComponent> (proc);
    addAndMakeVisible (*scope);

    addAndMakeVisible (panelTone);
    addAndMakeVisible (panelEnvelope);
    addAndMakeVisible (panelMod);

    // Full-width oscillator preview; envelope editing stays in section 2.
    waveformDisplay = std::make_unique<WaveformDisplay> (proc);
    panelTone.addAndMakeVisible (*waveformDisplay);

    // DCA envelope visualization lives in the ENVELOPES panel
    dcaDisplay = std::make_unique<DcaEnvelopeDisplay> (proc);
    panelEnvelope.addAndMakeVisible (*dcaDisplay);

    // The direct step-cell editor is the standard envelope page. The legacy
    // controls below are used only when an old session is already in ADSR mode.
    envelope8Editor = std::make_unique<Envelope8Editor> (proc);
    panelEnvelope.addAndMakeVisible (*envelope8Editor);

    panelEnvelope.addAndMakeVisible (envelopeExpandButton);
    envelopeExpandButton.setClickingTogglesState (true);
    envelopeExpandButton.setTooltip ("Give the 8-stage editor the full three-panel body");
    envelopeExpandButton.onClick = [this]
    {
        setEnvelopeExpanded (envelopeExpandButton.getToggleState());
    };

    const std::array<int, 15> toneIds { pid::line1Wave, pid::line1Wave2, pid::line1Window,
                                        pid::line2Wave, pid::line2Wave2, pid::line2Window,
                                        pid::resonance, pid::oscMode,
                                        pid::dcwValue, pid::dcwAttack, pid::dcwDecay,
                                        pid::dcwSustain, pid::dcwRelease, pid::dcwEnd,
                                        pid::dcwKeyFollow };

    for (size_t i = 0; i < toneStrips.size(); ++i)
    {
        toneStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), toneIds[i]);
        panelTone.addAndMakeVisible (*toneStrips[i]);
    }

    const std::array<int, 5> envelopeIds { pid::dcaAttack, pid::dcaDecay, pid::dcaSustain,
                                           pid::dcaRelease, pid::dcaKeyFollow };

    for (size_t i = 0; i < envelopeStrips.size(); ++i)
    {
        envelopeStrips[i] = std::make_unique<ParameterStrip> (proc.parameters(), envelopeIds[i]);
        panelEnvelope.addAndMakeVisible (*envelopeStrips[i]);
    }

    const std::array<int, 19> modIds { pid::vibrato, pid::vibratoRate, pid::vibratoDelay,
                                       pid::vibratoWave, pid::dcaVelocity, pid::modLevel,
                                       pid::noiseLevel, pid::octaveRange,
                                       pid::detunePol, pid::detuneOct, pid::detuneNote, pid::detuneFine,
                                       pid::lineSelect, pid::bendRange,
                                       pid::portamentoTime, pid::portamentoOn,
                                       pid::pitchEnv, pid::pitchEnvRate, pid::pitchEnvDir };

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
    panicButton.setTooltip ("Cut all sound immediately");
    loadButton.setTooltip ("Load .syx patch file");
    saveButton.setTooltip ("Save user preset with name, bank and tags; export .syx from the dialog");
    initButton.onClick = [this]
    {
        proc.setCurrentProgram (0);
        proc.updateHostDisplay();
    };
    panicButton.onClick = [this] { proc.panic(); };
    loadButton.onClick = [this]
    {
        juce::Component::SafePointer<CZ101Editor> safeThis (this);
        juce::FileChooser chooser ("Load CZ-101 Patch",
                                   juce::File::getSpecialLocation (juce::File::userHomeDirectory),
                                   "*.syx;*.SYX");
        if (chooser.browseForFileToOpen())
        {
            const auto file = chooser.getResult();
            Patch patch;
            if (SysexParser::loadFile (file.getFullPathName().toStdString(), patch))
            {
                proc.panic();
                Parameters::applyPatch (proc.parameters(), patch);
                proc.presets().markSelectionUnmatched();
                programSelector->refresh();
                loadButton.setButtonText ("OK");
                juce::Timer::callAfterDelay (1000, [safeThis]
                {
                    if (safeThis == nullptr)
                        return;
                    safeThis->loadButton.setButtonText ("LOAD");
                });
            }
            else
            {
                loadButton.setButtonText ("ERR");
                juce::Timer::callAfterDelay (1500, [safeThis]
                {
                    if (safeThis == nullptr)
                        return;
                    safeThis->loadButton.setButtonText ("LOAD");
                });
            }
        }
    };
    saveButton.onClick = [this] { showSavePresetDialog(); };
    addAndMakeVisible (initButton);
    addAndMakeVisible (panicButton);
    addAndMakeVisible (loadButton);
    addAndMakeVisible (saveButton);

    setResizable (true, true);
    setResizeLimits (960, 600, 1700, 1000);
    setSize (1180, 720);
    updateEnvelopePage();

    startTimerHz (10);
}

CZ101Editor::~CZ101Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CZ101Editor::showSavePresetDialog()
{
    juce::Component::SafePointer<CZ101Editor> safeThis (this);
    const bool hasSelection = proc.presets().hasValidSelection();
    const auto current = proc.presets().getProgramInfo (proc.presets().getCurrentIndex());
    const auto initialName = hasSelection ? current.name : juce::String();
    const auto initialBank = hasSelection && ! current.isHW ? current.bank : juce::String ("User");
    const auto initialTags = hasSelection && ! current.isHW ? current.tags.joinIntoString (", ")
                                                            : juce::String ("User");

    juce::AlertWindow dialog ("Save User Preset", "", juce::AlertWindow::NoIcon);
    juce::String message = "Name + Bank identifies a preset. Saving the same user Name + Bank overwrites it; HW presets are read-only.\n";
    message += proc.presets().getUserPresetDirectory().getFullPathName();
    if (! hasSelection)
        message += "\nNo matching library preset is selected. Enter a name for the live state; no identity is prefilled.";
    dialog.setMessage (message);
    dialog.addTextEditor ("name", initialName, "Name");
    dialog.addTextEditor ("bank", initialBank, "Bank");
    dialog.addTextEditor ("tags", initialTags, "Tags / label (e.g. HW, User)");
    dialog.addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog.addButton ("Export .syx", 2);
    dialog.addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    const int choice = dialog.runModalLoop();
    if (choice == 2)
    {
        exportSysexPatch();
        return;
    }
    if (choice != 1)
        return;

    const auto name = dialog.getTextEditorContents ("name");
    const auto bank = dialog.getTextEditorContents ("bank");
    const auto tags = dialog.getTextEditorContents ("tags");
    juce::String error;

    if (! proc.presets().saveUserPreset (name, bank, PresetManager::parseTagsText (tags), error))
    {
        saveButton.setButtonText ("ERR");
        juce::AlertWindow::showMessageBox (juce::AlertWindow::WarningIcon,
                                           "Preset not saved", error, "OK", this);
        juce::Timer::callAfterDelay (1500, [safeThis]
        {
            if (safeThis == nullptr)
                return;
            safeThis->saveButton.setButtonText ("SAVE");
        });
        return;
    }

    programSelector->rebuild();
    proc.updateHostDisplay();
    saveButton.setButtonText ("OK");
    juce::Timer::callAfterDelay (1000, [safeThis]
        {
            if (safeThis == nullptr)
                return;
            safeThis->saveButton.setButtonText ("SAVE");
        });
}

void CZ101Editor::exportSysexPatch()
{
    juce::Component::SafePointer<CZ101Editor> safeThis (this);
    juce::FileChooser chooser ("Export CZ-101 Patch",
                               juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                                   .getChildFile ("cz101-patch.syx"),
                               "*.syx");
    if (! chooser.browseForFileToSave (true))
        return;

    auto file = chooser.getResult();
    if (! file.hasFileExtension ("syx"))
        file = file.withFileExtension ("syx");

    const Patch patch = Parameters::readPatch (proc.parameters());
    if (SysexWriter::saveFile (file.getFullPathName().toStdString(), patch))
    {
        saveButton.setButtonText ("OK");
        juce::Timer::callAfterDelay (1000, [safeThis]
        {
            if (safeThis == nullptr)
                return;
            safeThis->saveButton.setButtonText ("SAVE");
        });
    }
    else
    {
        saveButton.setButtonText ("ERR");
        juce::Timer::callAfterDelay (1500, [safeThis]
        {
            if (safeThis == nullptr)
                return;
            safeThis->saveButton.setButtonText ("SAVE");
        });
    }
}

void CZ101Editor::setEnvelopeExpanded (bool expanded)
{
    envelopeExpanded = expanded && proc.is8StageEnvelopeMode();
    envelopeExpandButton.setToggleState (envelopeExpanded, juce::dontSendNotification);
    updateEnvelopePage();
}

void CZ101Editor::setWaveformView (WaveformView view)
{
    waveformDisplay->setView (view);
}

void CZ101Editor::timerCallback()
{
    if (proc.is8StageEnvelopeMode() != lastEnvelopeMode)
        updateEnvelopePage();

    if (programSelector != nullptr)
        programSelector->refresh();
}

void CZ101Editor::updateEnvelopePage()
{
    const bool use8Stage = proc.is8StageEnvelopeMode();
    lastEnvelopeMode = use8Stage;
    if (! use8Stage)
        envelopeExpanded = false;

    envelopeExpandButton.setVisible (use8Stage);
    envelopeExpandButton.setToggleState (envelopeExpanded, juce::dontSendNotification);
    envelopeExpandButton.setButtonText (envelopeExpanded ? "COLLAPSE" : "EXPAND");

    // Current sessions expose only hardware-envelope controls. The old strips
    // remain solely as an automatic compatibility page for legacy ADSR state.
    for (size_t i = 0; i < toneStrips.size(); ++i)
        toneStrips[i]->setVisible (! use8Stage || i < 8);

    for (auto& strip : envelopeStrips)
        strip->setVisible (! use8Stage);

    dcaDisplay->setVisible (! use8Stage);
    envelope8Editor->setVisible (use8Stage);

    for (size_t i = 0; i < modStrips.size(); ++i)
        modStrips[i]->setVisible (! use8Stage || i < 16);

    resized();
}

void CZ101Editor::layoutEnvelopePanel()
{
    auto heading = panelEnvelope.getLocalBounds().removeFromTop (SectionPanel::headingHeight);
    if (envelopeExpandButton.isVisible())
        envelopeExpandButton.setBounds (heading.removeFromRight (78).reduced (4, 2));

    auto content = panelEnvelope.getContentArea();
    if (proc.is8StageEnvelopeMode())
    {
        envelope8Editor->setExpanded (envelopeExpanded);
        envelope8Editor->setBounds (content);
        return;
    }

    const int displayHeight = juce::jlimit (50, 80, content.getHeight() / 3);
    auto displayArea = content.removeFromBottom (displayHeight).reduced (6, 3);
    layoutStrips (panelEnvelope, envelopeStrips, 3, content);
    dcaDisplay->setBounds (displayArea);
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
                                    .withSizeKeepingCentre (programWidth, 44));
    initButton.setBounds  (header.removeFromLeft (56).withSizeKeepingCentre (48, 30));
    panicButton.setBounds (header.removeFromLeft (60).withSizeKeepingCentre (52, 30));
    loadButton.setBounds  (header.removeFromLeft (56).withSizeKeepingCentre (48, 30));
    saveButton.setBounds  (header.removeFromLeft (56).withSizeKeepingCentre (48, 30));

    // Right side of header: scope only (waveform displays moved to panels)
    const int scopeW = juce::jmin (scopeWidth, juce::jmax (0, header.getWidth() - 8));

    if (scopeW >= 100)
        scope->setBounds (header.removeFromRight (scopeW).withSizeKeepingCentre (scopeW, 40));

    // Body: three equal section panels above a keyboard row.
    auto body = bounds.reduced (12, 0);
    body.removeFromTop (10);
    body.removeFromBottom (12);

    auto bottom = body.removeFromBottom (keyboardRowHeight);
    auto patchArea = bottom.removeFromRight (patchStripWidth);
    keyboard.setBounds (bottom);
    chorusStrip.setBounds (patchArea.removeFromTop (keyboardRowHeight / 2));
    outputStrip.setBounds (patchArea);

    const bool expandedEditor = envelopeExpanded && proc.is8StageEnvelopeMode();
    panelTone.setVisible (! expandedEditor);
    panelMod.setVisible (! expandedEditor);

    const int gap = 8;
    if (expandedEditor)
    {
        panelEnvelope.setBounds (body);
        layoutEnvelopePanel();
    }
    else
    {
        const int panelHeight = (body.getHeight() - 2 * gap) / 3;
        panelTone.setBounds (body.removeFromTop (panelHeight));
        body.removeFromTop (gap);
        panelEnvelope.setBounds (body.removeFromTop (panelHeight));
        body.removeFromTop (gap);
        panelMod.setBounds (body);

        // Panel 1: reserve display space only when every visible strip row keeps
        // its minimum usable height. Small legacy layouts hide the preview rather
        // than overlapping the compatibility controls.
        {
            auto content = panelTone.getContentArea();
            int visibleStrips = 0;
            for (const auto& strip : toneStrips)
                if (strip->isVisible())
                    ++visibleStrips;

            const int rows = (visibleStrips + 7) / 8;
            const int displayHeight = juce::jlimit (50, 70, content.getHeight() / 3);
            const bool showDisplay = rows == 0
                                  || content.getHeight() - displayHeight >= rows * stripMinHeight;
            waveformDisplay->setVisible (showDisplay);

            if (showDisplay)
            {
                auto displayArea = content.removeFromBottom (displayHeight).reduced (6, 3);
                waveformDisplay->setBounds (displayArea);
            }
            layoutStrips (panelTone, toneStrips, 8, content);
        }

        // Panel 2 (ENVELOPES): the direct editor, or the automatic legacy page.
        layoutEnvelopePanel();

        // Current sessions use two balanced rows of eight and keep the detune
        // quad together. Legacy sessions retain their seven-column layout.
        layoutStrips (panelMod, modStrips, proc.is8StageEnvelopeMode() ? 8 : 7);
    }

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
