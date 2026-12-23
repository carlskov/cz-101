#pragma once

#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/DcaEnvelopeDisplay.h"
#include "ui/LegendButton.h"
#include "ui/LookAndFeel.h"
#include "ui/ScopeComponent.h"
#include "ui/WaveformDisplay.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>

namespace cz101
{
/** The hardware-style editor: three numbered blocks of stepped parameter rows,
    the program selector, a small scope and a playable keyboard. */
class CZ101Editor final : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit CZ101Editor (CZ101Processor&);
    ~CZ101Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    CZ101Processor& proc;
    CzLookAndFeel lookAndFeel;

    std::unique_ptr<ProgramSelector> programSelector;
    std::unique_ptr<ScopeComponent> scope;

    SectionPanel panelTone { "1   TONE  /  DCW  /  DCA" };
    std::array<std::unique_ptr<ParameterStrip>, 15> toneStrips;
    std::unique_ptr<WaveformDisplay> dcwDisplay;

    SectionPanel panelEnvelope { "2   DCW  /  DCA  ENVELOPES" };
    std::array<std::unique_ptr<ParameterStrip>, 6> envelopeStrips;
    std::unique_ptr<DcaEnvelopeDisplay> dcaDisplay;

    SectionPanel panelMod { "3   VIBRATO  /  MOD  /  TUNE" };
    std::array<std::unique_ptr<ParameterStrip>, 11> modStrips;

    juce::MidiKeyboardComponent keyboard;
    KnobStrip chorusStrip { proc.parameters(), pid::chorus, "Chorus" };
    KnobStrip outputStrip { proc.parameters(), pid::outputLevel, "Output" };

    LegendButton initButton { "INIT" };
    LegendButton panicButton { "PANIC" };
    LegendButton loadButton { "LOAD" };
    LegendButton saveButton { "SAVE" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CZ101Editor)
};

/** Creates the editor (used by the processor and by the screenshot tool). */
juce::AudioProcessorEditor* makeEditor (CZ101Processor&);

} // namespace cz101
