# CZ-101 — a Casio CZ-101 clone as a VST3

A phase-distortion synthesiser modelled on the Casio CZ-101: eight voices, the
CZ's two-line "phase distortion" oscillators, its 8-step envelopes and the
built-in stereo chorus. Built with JUCE 9 and CMake; ships as **VST3**, **AU**
and a **Standalone** app on macOS.

```
src/dsp/   the engine (plain C++, no JUCE): oscillator, envelopes, voice, chorus
src/       plugin processor, parameter model, presets and the hardware-style editor
tests/     the DSP unit tests (ctest)
tools/     render.cpp - offline renderer / smoke test that writes a demo WAV
```

## Why it sounds like a CZ

The CZ-101 is not a subtractive synth: it has no filter. Instead every waveform
is made by reading a **band-limited triangle table with a distorted phase**:

```
index = phi^(1 + 4c²)        c = wave level / 99
out   = table[index]         phi = 0 … 1
```

* `c = 0` → the read is a plain sine.
* as `c` rises the sine is squeezed towards the left of the cycle, which bends
  it towards a saw/square (Casio's "wave level").
* `c = 1` → the mapping is `phi^5`, the classic CZ saw/square shape.

Because the distortion only moves the read pointer *inside* one cycle, every
partial stays at a whole-number multiple of the fundamental: the output is
band-limited at any amount and needs no oversampling. The square and pulse
shapes are built from phase-shifted copies (saw + half-cycle-shifted saw, and
pulse = saw + half + quarter), which is why they have the CZ's odd-harmonic
"fuzzy" character.

The CZ has **two lines**. Line 1 is the carrier: it follows the DCW envelope
(the phase distortion envelope). Line 2 is a second sine read at line 1's
already-bent phase, with its own level and detune:

| line 1 | line 2 | sound |
|--------|--------|------|
| saw    | saw    | saw-sine, very bright |
| saw    | square | square-sine / saw-square |
| pulse  | square | pulse-square |
| any    | + resonance | resonant (C-shaped) timbre |
| any    | + MOD  | ring modulation of the two lines |
| any    | + NOISE | white noise added to the mix |

Line 1's DCW follows the DCW envelope, so the DCW sliders sweep the timbre the
way the hardware's phase distortion does. DCW key follow, DCA key follow and
DCA velocity are modelled, the envelope attack is a two-stage (peak then a
short drop), releases are curved and long, and vibrato is a delayed-fade LFO.

## Hardware-accurate mode (uPD933)

The default oscillator uses the mathematical `phi^(1+4c²)` approximation
described above. Setting `Patch::hardwareMode = true` switches to a
cycle-accurate model of the NEC uPD933 phase-distortion chip, ported from
MAME's behavioural model (`docs/reference/upd933_ref.cpp`, by Devin Acker).

The hardware takes a fundamentally different approach: instead of a
power-function distortion, it stores a single **2048-entry raised-cosine
table** and derives all eight waveforms by **piecewise-linear phase warping**
around a pivot point set by the DCW amount:

```
pivot = 0x400 - dcw          dcw = 0…0x400 (11-bit)
pos   = phase & 0x7ff        11-bit position within the cycle
```

Each of the 8 waveforms (SAW, SQUARE, PULSE, DOUBLE SINE, SAW/PULSE, RESO 1/2/3)
has its own warping algorithm, and 8 window functions (none, ramp, triangle,
half-ramps, inverted triangles) shape the result further. The hardware also
limits maximum DCW at higher notes (`dcw_limit`) to prevent aliasing.

| Feature | Vintage mode | Hardware mode |
|---------|-------------|---------------|
| Waveforms | 3 (SAW/SQR/PLS) | 8 (all CZ waves) |
| Windows | none | 8 window functions |
| Distortion | `phi^(1+4c²)` | piecewise-linear pivot |
| Cosine table | band-limited triangle | raised cosine (hw formula) |
| Volume curve | squared with floor | exponential (hw table) |
| DCW limiting | none | frequency-dependent |

Reference files: `docs/reference/upd933_ref.{cpp,h}` (MAME model),
`docs/reference/upd933_cosine.hex` (the 2048-entry cosine table).

## Parameters

Every parameter is a discrete step, exactly like the instrument's block
switches, so hosts, MIDI learn and automation show the same values:

| Block | Parameters |
|-------|------------|
| **Line** | Line 1 Wave (SAW/SQR/PUL), Line 1 Level, Line 2 Wave (SAW/SQR), Line 2 Level, Resonance (OFF/ON) |
| **DCW** | DCW (0–99), DCW Attack / Decay / Sustain / Release, DCW Key Follow (-3…+3), DCW End |
| **DCA** | DCA Attack / Decay / Sustain / Release, DCA Key Follow (-3…+3), DCA Velocity (OFF…3) |
| **Mod** | Vibrato, Vibrato Delay, Vibrato Wave (TRI/SQR), Pitch Env, Pitch Env Dir (DOWN/UP), Mod (ring), Noise, Detune |
| **Output** | Chorus, Output |

## Building

```bash
# JUCE 9 (once)
git clone --depth 1 --branch 9.0.6 https://github.com/juce-framework/JUCE.git third_party/JUCE

# Plugin (VST3 + AU + Standalone) and the test suite
cmake -G "Unix Makefiles" -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target CZ101_VST3 cz101_tests -j8
ctest --test-dir build --output-on-failure
```

`COPY_PLUGIN_AFTER_BUILD` installs the build to `~/Library/Audio/Plug-Ins/VST3`
and `~/Library/Audio/Plug-Ins/Components`.

## Smoke test / auditioning without a host

`cz101_render <out-dir>` renders a short melody with the engine and runs a set
of sanity checks (sine at DCW 0, harmonics at DCW 99, aliasing, envelope to
silence, voice stealing, ring modulation, determinism):

```bash
cmake --build build --target cz101_render && ./build/cz101_render .
```

## Screenshot tool (UI checks without a window)

`cz101_screenshot [image] [width] [height] [--tree]` renders the editor to a
PNG headlessly; `--tree` prints the component tree with bounds for layout
debugging:

```bash
cmake --build build --target cz101_screenshot
./build/cz101_screenshot editor.png            # default 1180x720
./build/cz101_screenshot min.png 960 600 --tree
```

## Editor

The panel follows the instrument: three numbered blocks of parameter strips
(each with the printed value and a drag-to-set slider over the value bar), a
program selector with the 19 factory programs, an LCD-style scope,
chorus/output sliders and a playable keyboard. Program selection also works
through the host's program list.
