# UI direction: Hardware view plus Editor view

> Status: the overall Hardware/Editor split remains a proposal. The direct
> step-cell 8-stage editor is now promoted; PROTO and the ADSR mode switch are
> removed, EXPAND is retained, and the UI spot colors are Casio blue. Rate/Level
> are rotary in both layouts. Small graph indicators use bright Casio yellow-green
> ink, while waveform traces retain the original green.

## Problem with the current direction

The existing editor exposes the engine well, but it is a compact plugin editor,
not a faithful CZ-101 faceplate. Simply restyling the current grids will not
make it feel like the hardware. Promoting the direct envelope editor and hiding
fallback-only strips has cleared the current 960x600 Tone/Mod crowding; the
automatic legacy compatibility page is not the design target for new work.

The recommended direction is to separate **hardware authenticity** from
**editor productivity** instead of forcing one view to do both.

## Proposed views

| View | Purpose | Contents |
|------|---------|----------|
| **Hardware** | A recognizable, hardware-oriented performance surface | Wide faceplate, grouped hardware buttons, 16x2 LCD, data slider, 49 mini keys, and pitch/volume controls |
| **Editor** | Full access to patch data and plugin extensions | Current parameter grids, full-width L1/L2/MIX waveform preview, legacy DCA display, six-target 8-stage envelope editor, preset tools, MATH/uPD933 mode, chorus, and other extensions |

A view switch should change only the editor presentation. It must not change
the sounding envelope mode, oscillator mode, patch, or preset.

## Promoted 8-stage editor

`Envelope8Editor` is now the standard editor for current ROM/8-stage sessions.
The PROTO and 8-STAGE/ADSR buttons are gone; EXPAND/COLLAPSE remains as a UI-only
layout control:

- DCA/DCW/DCO tabs and L1/L2 buttons select all six hardware envelopes.
- Eight equal-width cells expose every step's Rate/Level/direction and S/E badges.
- The time-based graph stays visible with duration-proportional finite segments,
  LCD-ink ms/s labels, ON/REL totals, an explicit non-timed sustain gap, and
  dashed post-sustain release segments. Rate/Level are rotary controls in both
  layouts; compact places them beside Direction, while EXPAND provides a
  full-body graph and larger knobs.
- End/sustain have self-labeling controls, step cells have a visible context
  menu, and keyboard navigation/editing is covered by headless tests.
- Selecting a step beyond END shows AFTER END; `1+1'` and BYPASSED remain visible.
- Casio blue replaces the former red accents on buttons, value bars, graphs,
  selection cells, and keyboard overlays.

`EnvelopeGenerator8::computeTiming()` and `rateToMs()` are the single timing
source for DSP and UI. The graph applies key follow at the last played note and
the current host sample rate, including DCA rate and DCW level/resonance rules.
An effective sustain occupies a fixed, explicitly non-timed 18% gap; finite
segments share the remaining 82% by duration. `EARLY OFF>END` identifies the
separate pre-sustain note-off jump, whose arbitrary mid-segment fall is not
given a misleading fixed width. Y remains in UI-level units, and sub-pixel
segments remain accessible through the step cells and selected-time label.

Current sessions show 24 parameter strips plus chorus/output. The other 15
fallback-only strips and all 41 APVTS parameters remain intact for compatibility.
A session already saved with `env8.use8Stage=false` opens its legacy page
automatically, preventing a silent ADSR-to-8-stage sound change; there is no
user-facing mode toggle. EXPAND does not alter patch or DSP state.

Compact and expanded release renders are checked at 960x600, 1180x720, and
1700x1000. Release, instant, extreme-duration, sustain-at-END, and key-follow
fixtures are checked at 960x600 and 1180x720; the suite is 93/93 green.
Interactive Bitwig validation remains the next UI checkpoint, including
preset-change voice cutting and repeated-note level consistency.

## Waveform inspector

Section 1 no longer duplicates the lower editor's DCW envelope graph. Its
full-width static preview has **L1/L2/MIX** tabs. L1/L2 are solo inspection views
using the selected line's effective held DCW, with a **MUTED** label when patch
routing excludes that line. Env8 previews apply the sustain-before-END rule,
hardware END override, firmware quantization and resonance clamp; legacy previews
use the ADSR sustain formula. MIX follows line-select muting and `1+1'` sharing,
while legacy or disabled line-2 envelopes fall back to line 1 DCW.

The fixed-pitch, first-cycle preview is oscillator-only and peak-normalized. Key
follow, odd-cycle WAVE 2 alternation, DCA/DCO, detune, modulation, chorus and
output processing are not rendered; the top-right scope remains the live output
view. View selection is UI-only and does not alter patch or DSP state. At the
minimum legacy layout, the preview hides rather than crowding the compatibility
controls.

## Hardware view guidelines

- Use the CZ-101 operation manual, front-panel photographs, and MAME's layout
  as references rather than inventing a generic synthesizer panel.
- Preserve the hardware's grouping and interaction model: numbered tone
  buttons, line/modulation controls, LCD prompts, and a data slider for value
  entry.
- Use the LCD for preset identity, bank/tags, and meaningful status messages.
- Include the 49 mini keys and physical-style pitch/volume controls as part of
  the faceplate rather than treating the keyboard as an unrelated footer.
- Do not add decorative hardware buttons for unimplemented functions. Tone
  Mix, Solo, Key Transpose, and Compare/Recall remain missing unless their
  behavior is actually implemented.
- Keep plugin-only extensions out of the Hardware view or label them clearly
  as extensions.

Commercial branding and faceplate artwork are a separate legal/design review;
see `docs/COMMERCIAL.md`.

## Editor view guidelines

- Retain the direct controls, interactive graphs, bank-grouped preset menu,
  and native DCA/DCW/DCO envelope editing.
- Keep the current 960x600 two-row Mod layout clean; the automatic legacy page
  is compatibility-only, not the release design target.
- Clearly distinguish hardware-faithful controls from approximations and
  extensions.
- Keep the CZ-101-inspired charcoal/Casio-blue scheme with bright yellow-green
  LCD lettering and original green traces, but do not copy logos or protected
  artwork without review.

## State and behavior rules

Both views must use the same processor, `Patch`, APVTS, and `env8` ValueTree
state. In particular:

- Do not create a second preset or envelope representation for the Hardware
  view.
- Parameter edits must continue to reach held notes.
- The existing 41 host-automatable parameters must remain stable; adding a view
  toggle must not renumber them.
- Env8 controls remain plugin-side ValueTree state until host automation is
  deliberately redesigned. The legacy mode flag is retained only so old ADSR
  sessions can open their automatic compatibility page.
- Preset program IDs, bank/tags, sysex import/export, and session recall must
  behave identically in both views.

## Suggested implementation order

1. Validate the promoted editor, EXPAND, and Casio-blue palette in Bitwig at
   960x600, 1180x720, and 1700x1000.
2. Build the Hardware view as an alternate editor component driven by the
   existing processor state.
3. Add a Hardware/Editor view toggle without changing sound or patch state.
4. Validate both views with `cz101_screenshot` and interactive Bitwig use.
5. Compare interaction and labeling against the manual, MAME, and real
   hardware; record any remaining deviations in `docs/HANDOFF.md`.
