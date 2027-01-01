# CZ-101 — a Casio CZ-101 clone as a VST3/AU/CLAP plugin

A phase-distortion synthesiser modelled on the Casio CZ-101: eight voices, two
oscillator lines, 8-stage Rate/Level envelopes and a default uPD933 chip model.
Mathematical oscillator mode and stereo chorus are optional plugin extensions.
Built with JUCE 9 and CMake; ships as **VST3**, **AU**, **CLAP** and a
**Standalone** app on macOS.

**Current architecture, validation results and known deviations:**
see [`docs/HANDOFF.md`](docs/HANDOFF.md).

**Commercial/release risks:** see [`docs/COMMERCIAL.md`](docs/COMMERCIAL.md).
**UI direction and the promoted 8-stage editor:** see
[`docs/UI_DIRECTION.md`](docs/UI_DIRECTION.md); the overall Hardware/Editor split
is still a proposal.

```
src/dsp/   the engine (plain C++, no JUCE): oscillator, envelopes, voice, chorus
src/       plugin processor, parameter model, presets and the hardware-style editor
tests/     DSP, plugin-layer and headless editor tests (ctest)
tools/     render.cpp, screenshot.cpp and mame/ - audio/UI checks and MAME comparison
```

## Mathematical oscillator mode (optional)

The default oscillator is the uPD933 model described below. **MATH** mode is an
optional approximation that reads a band-limited triangle table at a distorted
phase:

```
index = phi^(1 + 4c²)        c = wave level / 99
out   = table[index]         phi = 0 … 1
```

* `c = 0` gives a plain sine.
* increasing `c` bends the read pointer towards the classic CZ saw/square shapes.
* `c = 1` gives the mapping `phi^5`.

Both oscillator modes use two lines and DCA/DCW/DCO envelopes. The 16 ROM
factory presets use the hardware's 8-stage Rate/Level envelopes. Current
sessions use the direct step-cell editor exclusively; the old ADSR/PROTO
switches have been removed. Legacy ADSR sessions retain an automatic
compatibility page rather than silently changing sound on reload.

## uPD933 mode (default, chip-accurate)

The default oscillator (`OSC MODE = uPD933`, `Patch::useUpd933 = true`) is a
cycle-accurate model of the NEC uPD933 phase-distortion chip, ported from
MAME's behavioural model (`docs/reference/upd933_ref.cpp`, by Devin Acker).
Setting `Patch::useUpd933 = false` (`OSC MODE = MATH`) selects the
approximation above.

The hardware takes a fundamentally different approach: instead of a
power-function distortion, it stores a single **2048-entry raised-cosine
table** and derives all eight waveforms by **piecewise-linear phase warping**
around a pivot point set by the DCW amount:

```
pivot = 0x400 - dcw          dcw = 0…0x400 (11-bit)
pos   = phase & 0x7ff        11-bit position within the cycle
```

The plugin exposes eight raw chip cases: SAW, SQR, PLS, `---` (silent,
undocumented), DBL (double sine), S/P (saw/pulse), RES (resonance), and DBL-P
(double pulse, undocumented). Each has its own warping algorithm. Eight window
functions (none, ramp, triangle, half-ramps, inverted triangles) shape the result
further. The hardware also limits maximum DCW at higher notes (`dcw_limit`) to
prevent aliasing. The operation manual uses different front-panel waveform names;
see `docs/reference/README.md`.

| Feature | Mathematical mode | uPD933 mode |
|---------|------------------|-------------|
| Waveforms | 3 (SAW/SQR/PLS) | 8 raw chip cases |
| Windows | none | 8 window functions |
| Distortion | `phi^(1+4c²)` | piecewise-linear pivot |
| Cosine table | band-limited triangle | raised cosine (hw formula) |
| DCW limiting | none | frequency-dependent |

Both modes use the same voice DCA envelope/gain path; the table above describes
oscillator generation, not separate volume-curve implementations.

Reference files: `docs/reference/upd933_ref.{cpp,h}` (MAME model),
`docs/reference/upd933_cosine.hex` (the 2048-entry cosine table).

## Parameters

There are 41 discrete automatable parameters. The current 8-stage UI shows 24
parameter strips plus chorus and output; 15 fallback-only strips remain hidden
unless an old ADSR session opens its automatic compatibility page. Hosts, MIDI
learn and automation can still address all 41 parameters.

| Block | Controls |
|-------|----------|
| **Tone** | Eight waves per line, second-wave/cycle alternation, windows, resonance, MATH/uPD933 oscillator mode |
| **Envelopes** | Direct DCA/DCW/DCO editing on both lines, eight Rate/Level step cells, END/SUSTAIN, direction and an interactive hardware-timed graph |
| **Mod / Tune** | Vibrato depth/rate/delay/wave, DCA velocity, ring/noise, hardware detune polarity/OCT/NOTE/FINE, octave, line select, bend range and portamento |
| **Output** | Chorus and output level (plugin extensions) |

**LINE SELECT** has the four hardware labels `1`, `2`, `1+1'`, and `1+2'`; the
apostrophe is part of Casio's notation. `1` and `2` solo their respective lines.
`1+1'` shares line 1's wave/window/envelope data with the detuned second line,
while `1+2'` uses independent line data and is the plugin default.

The live ranges and hardware-versus-extension provenance for all 41 parameters
are pinned by `controlSpec[]` in `tests/plugin_tests.cpp`.

**NOISE** is 0 (OFF) or a continuous depth from 1-99. In uPD933 mode with paired
lines (`1+1'` or `1+2'`), it scales random pitch jumps on the modulated line every
8 samples: `0 or +32 * (level/99)^1.5` semitones. Level 99 preserves the previous
hardware-style +32-semitone maximum; lower levels reduce the jump depth. Single-line
modes remain unmodulated. MATH mode instead adds white noise with gain
`0.3 * (level/99)^1.5`, scaled by line 1's DCA envelope. Continuous NOISE depth is
a plugin extension; the hardware function itself is on/off. **MOD** uses fixed
hardware ring gain for any nonzero setting in paired uPD933 modes; MATH mode
applies continuous ring depth. Single-line uPD933 modes force modulation off.

Plugin presets retain both values, but `.syx` export stores only on/off bits and
gives ring precedence over noise when both are enabled, so the exported file omits
noise in that case. Export also uses simplified single-byte vibrato delay/rate/depth
encoding; plugin round-trip is tested, but real-hardware compatibility of those
exported vibrato fields is not guaranteed (see `src/SysexWriter.h`).

The Tone panel includes a full-width static waveform inspector with **L1/L2/MIX**
views. Solo views use the selected line's effective held DCW and show **MUTED**
when patch routing excludes that line. Env8 previews apply the sustain-before-END
rule, hardware END override, firmware quantization and resonance clamp; legacy
previews use the ADSR sustain formula. MIX follows line-select muting and `1+1'`
sharing, while legacy or disabled line-2 envelopes fall back to line 1 DCW.

The fixed-pitch, first-cycle preview is oscillator-only and peak-normalized. Key
follow, odd-cycle WAVE 2 alternation, DCA/DCO, detune, modulation, chorus and
output processing are not rendered; the top-right scope remains the live output
view. Envelope visualization and editing remain in section 2.

## 8-stage envelope editor

The promoted ENVELOPES editor provides:

- **DCA/DCW/DCO** tabs and **L1/L2** selectors for all six hardware envelopes.
- Eight visible step cells showing Rate, Level, direction, and sustain/end badges.
- A persistent time-based graph and selected-step Rate/Level/Direction inspector.
  Finite segment widths are proportional to the shared `EnvelopeGenerator8`
  DSP timing, with LCD-ink ms/s labels and note-on/release totals.
- Rotary Rate/Level knobs with value boxes in both layouts. Compact places them
  beside Direction; **EXPAND/COLLAPSE** provides a full-body graph and larger
  knobs. EXPAND is UI-only, is not persisted, and does not change patch or DSP state.
- Click or Left/Right to select steps, Up/Down to edit Level, Shift+Up/Down to
  edit Rate, and right-click for sustain/end/reset actions. Graph dragging,
  scroll-wheel Rate edits, and shift-click END selection remain available.
- Visible `AFTER END`, `BYPASSED`, and `1+1' SHARED` status cues. In `1+1'` mode
  line 1 is locked because the hardware voice shares those envelopes.

An effective sustain before END gets an explicit 18% **HOLD / NOTE OFF** gap;
the finite segments share the other 82% by duration. Dashed segments after the
hold are the post-sustain release path. **EARLY OFF>END** marks the separate
rule for note-off before sustain arrival; that arbitrary mid-segment fall is
not assigned a fake fixed width. Key follow uses the last played MIDI note and
the current host sample rate. DCA rate offsets, DCW level offsets/resonance,
END overrides, zero-distance arrivals, wrong-direction snaps, and extreme
durations all use the same fixed-point conversion as the DSP. Y remains in the
edited UI-level domain, including DCO coarse levels. Very short segments can
be sub-pixel; their equal-width step cells and the selected-segment time label
remain available.

Current ROM/8-stage sessions hide the old DCA/DCW/DCO fallback strips. A session
already saved with `env8.use8Stage=false` opens its legacy page automatically so
its sound does not change silently; there is no user-facing ADSR mode switch.
The legacy DSP fields and all 41 APVTS parameters remain for session/host
compatibility, but they are no longer part of the current editing UI.

Envelope edits use the existing plugin-side `env8` ValueTree data—the same data
used by ROM presets, session recall, and sysex export. These controls are not
additional host-automatable APVTS parameters. The master mode and ADSR fallback
are plugin state, not CZ-101 sysex fields.

## Preset banks, tags, and user presets

Each `FactoryProgram` has a bank and a list of tags. The 16 ROM presets use bank
**HW Factory** with tags **HW**, **ROM**, and **Factory**. These embedded HW
entries are read-only: they cannot be renamed, overwritten, or deleted. Loading
an HW preset and tweaking the controls is allowed; saving then creates a
separate user preset rather than modifying the HW entry.

**SAVE** opens a dialog for **Name**, **Bank**, and comma-separated **Tags /
label** values (for example `HW` or `User`). User presets are written as
`.cz101preset` XML files in:

```
~/Library/Application Support/CZ101/Presets
```

The files contain the complete APVTS state, including all six 8-stage envelope
trees and plugin extensions. Writes use a temporary-file replacement so an
unsuccessful save does not truncate an existing preset.

**Name + Bank** is the preset identity, compared exactly after trimming
whitespace. Tags are labels and are not part of the identity:

- The same Name + Bank as an existing **user** preset overwrites that file.
- A different name or a different bank creates a new file.
- The same Name + Bank as an **HW** preset is rejected; choose another name or
  bank. A blank bank defaults to `User`.

The selector appends user presets after the 16 stable HW program indexes and
groups both kinds by bank. Reopening the editor rescans the library for external
additions; already-open editors do not continuously poll the folder. **LOAD**
still imports `.syx` files. The SAVE dialog also has **Export .syx** for the
original sysex export workflow; bank/tags are plugin-library metadata and are
not CZ-101 sysex fields.

Changing programs, restoring a session/host preset, or importing `.syx` hard-cuts
existing voices so held notes and release tails cannot inherit the new patch.
Ordinary knob edits do not cut sound: held notes continue to respond live.

If the selected file disappears or a `.syx` is imported, the live state is
marked **unmatched** rather than silently assigning another preset's identity.
The selector clears its selection and SAVE starts with a blank name. Restoring
the missing file can recover the saved Name/Bank selection. `CZ101_PRESET_DIR`
can override the library location for isolated tests or an alternate library.

## Building

```bash
# JUCE 9 (once, if third_party/JUCE is absent)
git clone --depth 1 --branch 9.0.6 https://github.com/juce-framework/JUCE.git third_party/JUCE

# Active build tree: plugin formats, tools and tests
cmake -G "Unix Makefiles" -S . -B build-make -DCMAKE_BUILD_TYPE=Release
cmake --build build-make -j8

# Tests
./build-make/tests/cz101_tests
./build-make/tests/upd933_mame_compare
./build-make/tests/mame_chip_compare
```

`upd933_mame_compare` is a pass/fail formula gate. `mame_chip_compare` is
**diagnostic-only and always exits 0**, even when its printed report contains
failures; do not treat its exit status as a test gate.

The active CMake configuration sets `COPY_PLUGIN_AFTER_BUILD=TRUE`, so the full
build installs the VST3 to `~/Library/Audio/Plug-Ins/VST3`, the AU to
`~/Library/Audio/Plug-Ins/Components`, and CLAP to
`~/Library/Audio/Plug-Ins/CLAP/CZ101.clap`. The CLAP target is `CZ101_CLAP`;
its bundle is built at `build-make/CZ101_artefacts/Release/CLAP/CZ101.clap`.
CMake fetches the pinned `free-audio/clap-juce-extensions` adapter and its CLAP
headers on first configure, so network access is required then. The CLAP exposes
all 41 JUCE parameters with their native ranges. Targeted tool, test, and
screenshot builds do not install. The `build/` Xcode tree is stale; use
`build-make/`.

## MAME factory-preset comparison

The all-16 capture, render, and correlation workflow is preserved in
[`tools/mame/README.md`](tools/mame/README.md). After configuring `build-make`,
build its renderer with `cmake --build build-make --target cz101_mame_render
-j8`. MAME 0.285 and a CZ-101 ROM set remain external requirements.

## Smoke test / auditioning without a host

`cz101_render <out-dir>` renders a short melody with the engine and runs sanity
checks (harmonics, aliasing, envelopes, voice stealing, ring modulation and
determinism):

```bash
cmake --build build-make --target cz101_render
./build-make/cz101_render /tmp
```

## Screenshot tool (UI checks without a window)

`cz101_screenshot [image] [width] [height] [--tree] [--env8-expanded]
[--wave-l1 | --wave-l2 | --wave-mix] [--line-select=N] [--legacy] [--note=N]
[--env8-case=release|instant|extreme|sustain-end|keyfollow]` renders the editor
to a PNG headlessly. `--tree` prints component bounds, `--env8-expanded`
renders the full-body envelope layout, the waveform flags select the inspector
view, `--line-select=N` overrides patch routing for visual checks (0=line 1,
1=line 2, 2=`1+1'`, 3=`1+2'`), and `--legacy` opens the compatibility page.
`--note=N` selects a single MIDI note for deterministic key-follow previews;
`--env8-case` installs a screenshot-only DCA timing fixture:

```bash
cmake --build build-make --target cz101_screenshot
./build-make/cz101_screenshot /tmp/cz101-editor.png       # default 1180x720
./build-make/cz101_screenshot /tmp/cz101-min.png 960 600 --tree
./build-make/cz101_screenshot /tmp/cz101-expanded.png 1180 720 --env8-expanded
./build-make/cz101_screenshot /tmp/cz101-l2.png 960 600 --wave-l2 --line-select=3
./build-make/cz101_screenshot /tmp/cz101-muted.png 960 600 --wave-l2 --line-select=0
./build-make/cz101_screenshot /tmp/cz101-legacy.png 960 600 --legacy
./build-make/cz101_screenshot /tmp/cz101-release.png 1180 720 --env8-expanded --env8-case=release
./build-make/cz101_screenshot /tmp/cz101-instant.png 960 600 --env8-case=instant
./build-make/cz101_screenshot /tmp/cz101-extreme.png 1180 720 --env8-expanded --env8-case=extreme
./build-make/cz101_screenshot /tmp/cz101-kf.png 1180 720 --env8-expanded --env8-case=keyfollow --note=84
```

## Editor

The panel follows the instrument: three numbered blocks, a clickable
bank-grouped dropdown listing the 16 numbered ROM factory programs followed by
user presets, previous/next buttons, a full-width L1/L2/MIX waveform preview,
the direct six-envelope editor, an LCD-style scope, chorus/output sliders and a
playable keyboard. Casio blue is used for buttons, value bars, selection cells, graphs
and other spot colors. LCD lettering uses bright Casio yellow-green `#c0f760`;
secondary labels are 95% opaque and small graph labels 90%. Waveform traces retain
the original green `#70d890`. The LCD shows the active bank and tags. The menu, arrows,
INIT and host program selection stay in sync. **EXPAND/COLLAPSE** switches the
envelope editor between the compact panel and a full-body layout. **SAVE**
opens the user-preset metadata dialog (with **Export .syx** as an alternative),
**LOAD** imports `.syx` patches, and PANIC hard-cuts sound.
