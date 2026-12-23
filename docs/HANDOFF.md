# CZ-101 Plugin — Session Handoff

> Last updated: 2026-12-23 (commit `83a090f`)
> Status: 52/52 tests + MAME verification passing, clean working tree

## Project Goal

Build a faithful Casio CZ-101 emulation as a macOS VST3/AU plugin using JUCE.
The CZ-101 is a 1984 phase-distortion synthesizer with 8 voices, 2 lines per
patch, and 8-stage Rate/Level envelopes (not ADSR).

## Repo Location

`/Users/jesthuecarlskov/code/cz-101/`

**Do not confuse with:**
- `/Users/jesthuecarlskov/code/cz-400/` — separate CZ-400 project
- `/Users/jesthuecarlskov/code/CZ-400 ` (trailing space) — RE data for CZ-400

## Build & Test

```bash
cd /Users/jesthuecarlskov/code/cz-101
cmake --build build-make -j8                    # full build (VST3+AU+Standalone+tests)
./build-make/tests/cz101_tests                  # 50/50 passing
./build-make/cz101_screenshot out.png [--tree]  # headless UI render
./build-make/cz101_render /tmp                  # offline audio render + sanity checks
```

Installs to `~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` and
`~/Library/Audio/Plug-Ins/Components/CZ101.component` automatically.

**Pre-existing failure:** `cz101_render` reports "envelope releases to silence"
FAIL — this predates the 8-stage work (the render tool sets `dcaAttack=0`
which after the rate-direction fix means 4 seconds, longer than the 1.5s
render window). Not caused by recent changes.

## Current State

### What Works

| Area | Status |
|------|--------|
| uPD933 oscillator | Chip-accurate from MAME reference — 8 waveforms, 8 windows, piecewise-linear phase warping, 2048-entry cosine table. **Verified against MAME formulas: 182,783 checks, 0 errors** (tests/upd933_mame_compare) |
| Mathematical oscillator | Alternative mode (phi^(1+4c^2), 3 waveforms) — non-default |
| ROM factory presets | 16 real presets from firmware ROM dump (ajxs/casio_cz101_rom_disassembly), correct names from operation manual |
| Sysex parser | Decodes 264-byte CZ-101 format, verified against ROM field offsets |
| Sysex writer | Encodes Patch → 264-byte sysex, round-trip verified. SAVE button in header. |
| 8-stage envelopes | Hardware-faithful Rate/Level envelopes (DCA/DCW/DCO) |
| ADSR fallback | Still available for non-ROM patches; auto-activates when user tweaks ADSR sliders |
| Real-time param response | Held notes respond to parameter changes |
| DCW/DCA visualizations | In respective panels, match DSP timing/curves |
| UI | CZ-101 color scheme (red buttons, charcoal body, green LCD), proper knobs, double-click reset |
| State persistence | 8-stage data survives save/restore via ValueTree child node |

### Known Issues / Limitations

1. **~~ADSR tweaks have no effect in 8-stage mode.~~ FIXED.** The processor
   now listens for ADSR envelope param changes and auto-disables the
   corresponding 8-stage envelope. Tweaking `dca_attack` disables `dcaEnv8`,
   tweaking `dcw_attack` disables `dcwEnv8`, etc. The guard property
   `isLoadingPreset` prevents auto-disable during preset loads and state
   restores. See `CZ101Processor::parameterChanged`.

2. **~~Line 2 envelopes not used.~~ FIXED.** Line 2 now has independent
   DCA/DCW/DCO 8-stage envelopes parsed from sysex (offset +57). The Voice
   applies envelopes per-line before mixing, matching the hardware
   architecture. ADSR fallback still shares line 1's values (no separate
   ADSR sliders in UI).

3. **~~No 8-stage envelope visual display.~~ FIXED.** The DCA and DCW
   displays now show the actual 8-stage step data (rates, levels, sustain
   point, end step) when `use8StageEnvelopes && env8.enabled`. See
   `src/ui/Envelope8Renderer.h`. Displays switch automatically between
   8-stage and ADSR rendering.

4. **~~No 8-stage editing UI.~~ FIXED.** The DCA and DCW envelope displays
   are now interactive. Click to select a step, drag up/down to edit LEVEL,
   drag left/right to edit RATE, scroll to fine-tune RATE, right-click to
   toggle sustain. Changes write directly to ValueTree and take effect
   immediately. See `Envelope8Renderer::hitTest()` and the mouse handlers
   in `DcaEnvelopeDisplay`/`WaveformDisplay`.

5. **~~No window selection UI.~~ FIXED.** Line 1 and Line 2 Window
   selectors (0-7: ---, RAMP, TRI, 2ND, 1ST, ITRI, ITR2, ITR3) added to
   the TONE panel. Note: window functions are not exposed in CZ-101
   sysex data — they default to 0 (---) for ROM presets.

6. **~~Missing hardware controls~~ ALL DONE.** Octave range (-1/0/+1),
   line select (1/2/1+1'/1+2'), bend range (0-12 semitones), and
   portamento (time 0-99 + on/off) all implemented. Commits `d79fe7a`
   (octave+line) and `83a090f` (bend+portamento).

7. **Pitch env semantics differ.** Plugin uses one-shot ±24 semitone sweep;
   hardware DCO envelope uses LEVEL where 66 = +1 octave. (The 8-stage DCO
   path now handles this correctly for ROM presets.)

8. **~~No .syx file loading from disk.~~ FIXED.** LOAD button in header
   opens a file browser for .syx files. Uses `SysexParser::loadFile()` +
   `Parameters::applyPatch()`. Button shows "OK"/"ERR" feedback.

9. **~~No preset saving.~~ FIXED.** SAVE button in header exports the
   current patch as a .syx file via `SysexWriter::saveFile()`. Round-trip
   verified by test. Limitation: vibrato uses simplified single-byte
   encoding (hardware uses 3-byte tables) — loads back correctly in
   the plugin but may not be hardware-compatible.

## Recent Commits (newest first)

| Commit | Change |
|--------|--------|
| `83a090f` | **Bend range + portamento** — MIDI pitch bend handling (0-12 semitones), portamento glide (time 0-99 + on/off). Voice glide interpolation, SynthEngine noteOn glide logic. MOD panel 14 strips. |
| `d79fe7a` | **Octave range + line select** — OCTAVE RANGE (-1/0/+1) and LINE SELECT (1/2/1+1'/1+2') patch parameters. Parsed from/written to sysex PFLAG. Voice frequency transpose + line muting. |
| `0f09831` | **MAME chip-level diagnostic** — programs actual MAME uPD933 model, 21/21 waveform comparisons at correlation=1.0000. Plus CZ-101 firmware ROMs added to `cz101/` |
| `a0115dd` | **Preset saving (.syx export)** — SysexWriter class converts Patch → 264-byte sysex. SAVE button in header. Round-trip verified by test. Vibrato uses simplified encoding (hardware uses 3-byte tables). |
| `fd023de` | **.syx file loading from disk** — LOAD button in header opens file browser. Uses SysexParser::loadFile() + Parameters::applyPatch(). OK/ERR visual feedback. |
| `7afab06` | **Interactive 8-stage envelope editor** — Click to select step, drag up/down for LEVEL, drag left/right for RATE, scroll to fine-tune, right-click to toggle sustain. Envelope8Renderer::hitTest() + selectedStep highlight. DcaEnvelopeDisplay and WaveformDisplay (DCW pane) both editable. Writes to ValueTree, auto-re-enables env8. |
| `31ae5df` | **Window function selection UI** — line1Window/line2Window params (0-7: ---, RAMP, TRI, 2ND, 1ST, ITRI, ITR2, ITR3). Added to TONE panel (15 strips, 8-column layout). Not in sysex data — defaults to 0 for ROM presets. |
| `f149de0` | **Line 2 independent envelopes** — dcaEnv8Line2/dcwEnv8Line2/dcoEnv8Line2 added to Patch. Voice now applies DCA/DCW/DCO per-line before mixing (hardware architecture). Sysex parser fills line 2 data from offset +57. ValueTree persistence as dca2/dcw2/dco2 nodes. |
| `79c16d0` | **8-stage envelope visual display** — Envelope8Renderer.h shared helper. DCA/DCW displays show actual step data (rates, levels, sustain/end markers, step numbers) when 8-stage mode is active. Auto-switches to ADSR rendering when env8 is disabled. |
| `8f9dcda` | **ADSR-tweak auto-disables 8-stage envelope** — APVTS listener in CZ101Processor auto-disables the corresponding env8 when user tweaks ADSR params. Guard property `isLoadingPreset` prevents false triggers during preset loads and state restores. |
| `9c7edaf` | **8-stage Rate/Level envelope support** — EnvelopeGenerator8, Patch.Envelope8Data, Voice dual-path, sysex parser fills 8-stage data, ValueTree persistence |
| `218c56d` | **Real ROM factory presets** — replaced third-party internal RAM dumps with actual ROM data from ajxs/casio_cz101_rom_disassembly |
| `c247d6f` | DCW envelope direction fix, key follow unification, viz matching DSP |
| `593d0a4` | Moved DCW display into Panel 1, DCA display into Panel 2 |
| `d3612a7` | CZ-101 color scheme (red buttons, charcoal body, green LCD) |
| `afe07dc` | uPD933 set as default oscillator mode |

## Key Files

### DSP (`src/dsp/`)

| File | Purpose |
|------|---------|
| `EnvelopeGenerator8.h` | **NEW** — 8-stage Rate/Level envelope generator. Header-only. Plays 8 steps with rate/level, sustain point, end step. Linear interpolation, instant zero-change transitions. |
| `EnvelopeGenerator.{h,cpp}` | ADSR envelope (fallback path). Exponential rate curve (99=fastest). Has `releaseTarget` for DCW release direction. |
| `Patch.h` | Patch struct. Includes `Envelope8Data` (8 steps, endStep, sustainStep, enabled) for DCA/DCW/DCO **line 1 AND line 2** (`dcaEnv8Line2`/`dcwEnv8Line2`/`dcoEnv8Line2`), plus `use8StageEnvelopes` flag. |
| `Voice.{h,cpp}` | Dual envelope paths: 8-stage + ADSR fallback. **Per-line envelopes**: line 1 uses `dca8`/`dcw8`/`dco8`, line 2 uses `dca8Line2`/`dcw8Line2`/`dco8Line2`. DCA applied per-line before mixing (hardware architecture). `isActive()`/`isReleasing()` check both lines. |
| `Upd933Oscillator.{h,cpp}` | Chip-accurate uPD933 model from MAME reference. Static math methods (warpPhase, computeWindow, volumeCurve, cosineTable) are public for testing. Verified against MAME formulas. |
| `PhaseDistortionOscillator.{h,cpp}` | Mathematical approximation (non-default). |
| `SynthEngine.{h,cpp}` | 8-voice polyphony, voice stealing, chorus, DC blocker. |

### JUCE Glue (`src/`)

| File | Purpose |
|------|---------|
| `Parameters.{h,cpp}` | 36 APVTS parameters. `readPatch`/`applyPatch` handle 8-stage data via `readEnvelope8`/`writeEnvelope8` (ValueTree child node "env8"). |
| `SysexParser.{h,cpp}` | Decodes 264-byte sysex. `parseToPatch` fills both 8-stage data AND ADSR approximation. `factoryPresetName` has correct ROM names. |
| `SysexWriter.{h,cpp}` | **NEW** — Encodes Patch → 264-byte sysex. Reverse of parser's decode functions. `patchToSysex()` + `saveFile()`. Round-trip verified. |
| `PresetManager.cpp` | 35 programs: 16 HW FACTORY (ROM sysex) + 19 original. |
| `FactorySysexData.h` | Auto-generated from `preset_patch_rom.bin`. 16 ROM presets as embedded byte arrays. |
| `PluginProcessor.cpp` | Standard JUCE processor. State save/restore via APVTS `copyState`/`replaceState` (includes env8 child node). |
| `PluginEditor.cpp` | UI layout. 3 panels + header + keyboard. |

### UI (`src/ui/`)

| File | Purpose |
|------|---------|
| `Envelope8Renderer.h` | **NEW** — Shared 8-stage envelope renderer. `compute()` calculates polyline points/step boundaries/sustain/end markers. `draw()` renders with markers. `label()` generates compact text (e.g. "8ST E4 S2"). |
| `WaveformDisplay.{h,cpp}` | DCW envelope contour + waveform, in Panel 1. Shows 8-stage steps when active, ADSR otherwise. Renders waveform at sustain-level DCW. |
| `DcaEnvelopeDisplay.{h,cpp}` | DCA envelope contour, in Panel 2. Shows 8-stage steps when active, ADSR otherwise. |
| `Controls.{h,cpp}` | `ParameterStrip` (drag-to-set value bars), `SectionPanel`, `KnobStrip`. |
| `LookAndFeel.{h,cpp}` | CZ-101 colors: red buttons (#b02424), charcoal body (#1e1e20), green LCD. |

### Tools (`tools/`)

| File | Purpose |
|------|---------|
| `embed_factory_syx.py` | Reads `preset_patch_rom.bin`, converts 128-byte raw patches to 264-byte sysex, generates `FactorySysexData.h`. |
| `screenshot.cpp` | Headless UI render to PNG. |
| `render.cpp` | Offline audio render + sanity checks. Takes output **directory** as arg. |
| `decode_syx.py` | Python sysex decoder for validation. |
| `tests/upd933_mame_compare.cpp` | **NEW** — Standalone MAME reference comparison. Verifies cosine table, phase warping, window functions, volume curve against formulas from upd933_ref.cpp. 182,783 checks. |

### Reference (`docs/reference/`)

| Path | Purpose |
|------|---------|
| `sysex/rom-factory/preset_patch_rom.bin` | **Actual ROM factory presets** (2048 bytes = 16×128). From ajxs/casio_cz101_rom_disassembly. |
| `sysex/rom-factory/ROM01-16_*.syx` | Converted sysex files (264 bytes each). |
| `sysex/cz101-factory/` | Old third-party internal RAM dumps. **NOT ROM presets.** Kept for reference only. |
| `sysex-format/sysex.md` | Complete MIDI/sysex specification. |
| `manuals/` | CZ-101 operation manual + service notes (PDFs). |
| `upd933_ref.cpp` | MAME behavioral model of the sound chip. |
| `README.md` | Documents memory bank structure (ROM/RAM/cartridge) and sources. |

## Technical Details

### CZ-101 Memory Banks

| Program # | Bank | Type |
|-----------|------|------|
| 00-0F | Preset sounds 1-16 | ROM (read-only) — **the actual factory presets** |
| 20-2F | Internal sounds 1-16 | RAM (user-writable) |
| 40-4F | Cartridge sounds 1-16 | Optional cartridge |

The plugin loads the ROM preset bank from `preset_patch_rom.bin`.

### 8-Stage Envelope Format

Each envelope (DCA/DCW/DCO per line) has:
- 8 steps, each with RATE (0-99, slope angle: 0=slow, 99=fast) and LEVEL (0-99)
- END step (0-7): last active step
- SUSTAIN point (0-7 or none): hold here until note-off

Sysex byte offsets (after nibble decoding):
- DCA1: end@20, steps@21-36 (rate,level pairs)
- DCW1: end@37, steps@38-53
- DCO1: end@54, steps@55-70
- Line 2: same +57

Rate decoding: DCA=`ceil(b*99/119)`, DCW=`ceil(max(0,b-8)*99/119)`, DCO=`ceil(b*99/127)`.
Level decoding: DCA=`b==0?0:max(0,b-28)`, DCW=`ceil(b*99/127)`, DCO=`b<=63?b:b-4`.

### EnvelopeGenerator8 Design

- Rate→time: same exponential curve as ADSR (`secondsForRate`)
- Step duration = |levelDiff| × secondsForRate(rate) × keyScale
- Linear interpolation between step start and target levels
- Zero level change → instant transition (loops through in one process() call)
- Sustain: holds at sustain step until `release()` called
- Release: continues from current position through remaining steps to end step
- Done: envelope stops at end step

### DCO Pitch Mapping

Hardware: LEVEL 66 = +1 octave, 66+6n = +n octaves.
Plugin: `semitones = (level - 60) * 2` (so 60=0, 66=+12, 72=+24, 54=-12).

### State Persistence

8-stage data is stored as a ValueTree child node named "env8" under the APVTS
state. Structure:
```
env8
├── use8Stage (bool)
├── dca (enabled, endStep, sustainStep, rate0-7, level0-7)
├── dcw (same structure)
└── dco (same structure)
```

This survives `applyPatch`/`readPatch` round-trips and plugin save/restore
without adding APVTS parameters.

## Next Steps (Priority Order)

1. **~~Missing hardware controls~~ ALL DONE.** Octave range, line select,
   bend range, portamento all implemented.

2. **~~AB verification~~ STRONG.** Math formulas (182,783 checks),
   chip-level audio (21/21 correlation=1.0000), MAME ROMs booting.

3. **End step editing UI.** Currently end step is read-only from ROM
   presets. Could add shift+click or a modifier to set end step.

4. **Full MAME audio comparison.** ROMs are set up and MAME boots the
   CZ-101. Triggering notes for audio capture requires either manual
   interaction or MIDI routing setup. The infrastructure is in place.

5. **Fix pre-existing `cz101_render` failure.** "envelope releases to
   silence" check fails because the render tool sets `dcaAttack=0`
   (4 seconds after rate-direction fix) — longer than the 1.5s render
   window. Update the render tool's test parameters.

## Test Coverage

52 tests passing:
- DSP: oscillator, uPD933, envelopes (ADSR + 8-stage), LFO, engine, sysex parser
- Plugin: parameter layout, spec table, round-trips, state save/restore,
  editor, strips, program selector, factory programs
- New 8-stage tests: `envelope8_plays_through_steps_to_end`,
  `envelope8_sustain_holds_until_release`, `envelope8_rate_controls_speed`,
  `envelope8_zero_level_change_is_instant`,
  `rom_presets_have_8stage_envelopes_enabled`,
  `adsr_tweak_auto_disables_corresponding_8stage_envelope`,
  `sysex_writer_round_trip`

## Gotchas

- `AudioParameterChoice::choices` is a public member (JUCE 9) — no getter.
- `juce::ValueTree` has no `replaceChild` — use `removeChild` + `addChild`.
- `Button::getButtonText()` not `getText()`; `triggerClick()` is async.
- `processBlock` injects keyboard-state events into the caller's MidiBuffer —
  clear it every block in audio tests.
- The `cz101_render` tool takes an output **directory**, not a file path.
- The small LCD font makes 6 and 8 hard to distinguish at 8px — verify
  numeric values with printf debugging, not screenshots.
