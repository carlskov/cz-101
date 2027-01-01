#pragma once

#include "PluginProcessor.h"
#include "dsp/Patch.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace cz101
{
enum class WaveformView
{
    line1,
    line2,
    mix
};

/** Sample data and effective line metadata for the static waveform preview. */
struct WaveformPreviewData
{
    Patch source;
    std::vector<float> points;
    float line1Dcw = 0.0f;
    float line2Dcw = 0.0f;
    int line1Wave = 0;
    int line2Wave = 0;                 // -1 selects the MATH carrier label
    bool line1Muted = false;           // patch routing, not solo-view visibility
    bool line2Muted = false;
    bool line2UsesLine1 = false;
};

/** Renders the first cycle at each line's effective held DCW. Env8 uses a
    sustain only before END; END applies the hardware override and resonance
    clamp, with firmware UI->stored quantization. Legacy uses its sustain formula.

    L1/L2 are solo inspection views, even when patch routing mutes that line.
    MIX follows lineSelect muting and 1+1' sharing. Legacy or disabled line-2
    envelopes fall back to line 1's DCW, matching Voice's amount2 fallback.

    Fixed-pitch oscillator-only preview: key follow, the odd alternation cycle,
    DCA/DCO, detune, modulation, chorus and output are not rendered. Paint
    normalizes each view to its own peak, so absolute levels are not comparable.
*/
WaveformPreviewData renderWaveformPreview (const Patch& patch, WaveformView view,
                                           int numPoints = 256);

/** Full-width waveform inspector. Envelope visualization and editing remain in
    Envelope8Editor; this component only previews the resulting oscillator shape. */
class WaveformDisplay : public juce::Component,
                        private juce::Timer
{
public:
    explicit WaveformDisplay (CZ101Processor& processor);

    void setView (WaveformView newView);
    WaveformView getView() const noexcept { return view; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void visibilityChanged() override;
    void refreshPreview();

    CZ101Processor& proc;
    WaveformView view = WaveformView::mix;
    WaveformPreviewData preview;

    juce::ToggleButton line1Button { "L1" };
    juce::ToggleButton line2Button { "L2" };
    juce::ToggleButton mixButton { "MIX" };
    juce::Rectangle<int> labelArea;
    juce::Rectangle<int> waveformArea;

    static constexpr int numPoints = 256;
};

} // namespace cz101
