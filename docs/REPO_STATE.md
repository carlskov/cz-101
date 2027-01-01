# CZ-101 — repository state

> **ARCHIVED HISTORY — NOT CURRENT STATE (archived 2026-12-24).**
> For current state, see `docs/HANDOFF.md` (working tree based on `36c7d28`).
> This snapshot
> from 29 Nov 2026 predates the uPD933 default, ROM factory presets, 8-stage
> envelope work, detune/pitch-env fixes, line-level removal and preset cleanup.
> Do not use its parameter, preset or test counts as current documentation.

## What this is

A Casio CZ-101 clone as an audio plugin: eight voices of phase-distortion
synthesis (band-limited triangle table read at a distorted phase, no filter),
two-line patches, 8-step envelopes, stereo chorus. Builds as **VST3, AU and
Standalone** on macOS with JUCE 9.0.6 (vendored in `third_party/JUCE`) and
CMake.

## Layout

```
src/dsp/            the engine, plain C++ (no JUCE), unit tested
                    Patch.h — parameter model; PhaseDistortionOscillator,
                    EnvelopeGenerator, Lfo, Voice, Chorus, SynthEngine
src/                JUCE glue: Parameters (APVTS, all discrete steps),
                    PresetManager (19 factory programs), PluginProcessor,
                    PluginEditor, PluginEntry
src/ui/             LookAndFeel (palette + printed look), Controls
                    (SectionPanel, ParameterStrip, KnobStrip), LegendButton
                    (flat printed keys + ProgramSelector), ScopeComponent
tests/              cz101_tests — 27 cases: DSP suite + plugin-layer
                    round-trips (parameters, presets, state, editor) and
                    headless control tests (every -/+ key, both sliders,
                    program selector, INIT/PANIC) (ctest)
tools/render.cpp    cz101_render — offline renderer + engine sanity checks
tools/screenshot.cpp cz101_screenshot — headless editor -> PNG (UI checks)
```

## Build trees

| tree         | generator | state |
|--------------|-----------|-------|
| `build/`     | Xcode     | stale (28 nov 20:52), unused by the fix |
| `build-make/`| Makefiles | **active** — all binaries, tests, artefacts |

Targets: `CZ101_VST3`, `CZ101_AU`, `CZ101_Standalone`, `cz101_tests`,
`cz101_render`, `cz101_screenshot`. `COPY_PLUGIN_AFTER_BUILD` installs the
VST3 to `~/Library/Audio/Plug-Ins/VST3`, the AU to
`~/Library/Audio/Plug-Ins/Components` on every build. The installed AU passes
`auval -v aumu Cz01 CzAa`.

```
cmake -G "Unix Makefiles" -S . -B build-make -DCMAKE_BUILD_TYPE=Release
cmake --build build-make -j8            # everything
ctest --test-dir build-make             # 27 test cases, all passing
./build-make/cz101_screenshot out.png [width] [height] [--tree]
```

`--tree` prints the component tree with bounds (layout debugging); width and
height default to the editor's 1180x720.

## UI state: found broken, fixed 29 nov 2026

**Symptom** (screenshot from the Standalone built 28 nov ~21:00): strips
piled up and overlapping, giant value text, panels 2/3 empty, header elements
clipped.

**Two independent causes:**

1. **`tools/screenshot.cpp` double-applied offsets.** `paintTree` recursed into
   children while the parent's transform was still active *and* passed a
   cumulative offset, so every hierarchy level above the leaf was translated
   twice. The tree dump (also added that day, `--tree`) proved the editor's
   actual component bounds were correct — the tool's rendering was the lie.
   Fixed by translating once per level, relative to the parent, with the
   parent's transform still active.

2. **Editor header/panel arithmetic** in `src/PluginEditor.cpp`:
   - `paint()` drew a 64px header band but `resized()` laid the header row out
     as 40px, so the tone panel overlapped the gradient and hid the separator
     line; the painted 196px wordmark overlapped the program LCD by ~8px.
   - Panel heights came from a `0.52f` fraction of whatever height was left,
     giving three different strip heights (60/82/70px at 720px tall) and
     11px-tall `-`/`+` keys at the 960x600 minimum.
   - The keyboard used a fixed 20px key width, leaving ~286px of dead space.

   Both functions now share `headerHeight = 64` and the same logo geometry;
   the three panels are equal thirds; `layoutStrips` places each strip
   centred in its grid cell with the height clamped to 48..68px; the
   `-`/`+` keys scale with the strip (18..30px tall); and the keyboard's key
   width is derived from its width and the white-key count of its visible
   range so the keys fill the row.

**Verified** with headless renders at 960x600, 1180x720 and 1700x1000 (all
clean: no overlap, no clipping, usable keys), `cz101_render` smoke checks
passed, and `cz101_tests` passing. Plugin targets rebuilt and reinstalled.

## Branch: `slider-strip-controls`

Experiment replacing the strips' `-`/`+` keys with sliders — the ± keys felt
like poor UX for sweeping values. Each strip's value bar is now the control:
a discrete (1-step) horizontal slider overlays the bar (transparent look —
the strip paints the dark bar, a position fill up to the value with a bright
edge marker, and the printed value on top); drag anywhere, or scroll to
nudge. `CzStripLookAndFeel::drawLinearSlider` draws nothing on purpose.
Choice parameters (3-way/2-way) become switch-like bars. The chorus/output
KnobStrips keep their standard red tracks. Tests updated: the per-value
sweep now drives every strip's slider in both directions (UI -> parameter at
every step, parameter -> UI at min/mid/max-1/top).

## Control fidelity (verified against the CZ-101 manual)

All 28 parameters were audited against the CZ-101 Operation Manual
(`docs/PLAN_CONTROL_FIDELITY.md` holds the audit; `tests/plugin_tests.cpp`
holds the spec table that pins it). Two response-curve bugs were found by the
new curve tests and fixed:

- **Envelope rate direction inverted**: the plugin treated rate 0 as fastest,
  99 as slowest — hardware is the opposite (rate is a slope angle: 00 = flat,
  99 = near vertical = fastest). `secondsForTime` now matches the manual, and
  every envelope rate value in the factory programs + defaults was flipped
  v -> 99-v, which preserves each time exactly (exponential curve identity).
- **DCA key scaling inverted**: envelope durations grew with pitch; the manual
  has key follow shortening envelopes as notes rise. Now scaled by (60 - note).

Fidelity fixes since: vibrato split into DEPTH (0-99) + RATE (0-99, new
`vibrato_rate` parameter), vibrato wave extended to the hardware's 4 choices
(TRI/SQR/SAWU/SAWD), key follow widened to the hardware's unsigned 0-9 with
the manual's sine-ward direction, and DETUNE + PITCH ENV DIR strips added to
the panel (29 parameters, 27 strips, 31/31 tests).


Intentional deviations (asserted by the spec test, decide-before-change):
waves 3+2 vs the hardware's 8 x window matrix; detune as a +/-100 cent fine
knob vs OCT/NOTE/FINE; pitch env as a one-shot sweep vs the DCO envelope
level (66 = +1 octave); plus plugin extensions without a CZ-101 counterpart
(resonance switch, per-line levels, DCA velocity, continuous ring/noise
depth, chorus, output). Vibrato DEPTH/RATE split and the 0-9 key follow now
match the hardware; 29 parameters, 27 strips, suite 31/31.

