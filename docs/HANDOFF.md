# CZ-101 Plugin — Session Handoff

> Last updated: 2026-12-24 (commit `06efa34`)
> Status: 53/53 tests green, chip-exact vs MAME, clean working tree.
> VST3/AU/Standalone build and install on every build. 41 parameters
> (39 strips + chorus + output).

## Project Goal

Build a faithful Casio CZ-101 emulation as a macOS VST3/AU plugin using JUCE.
The CZ-101 is a 1984 phase-distortion synthesizer: 8 voices, 2 lines per
patch, 8-stage Rate/Level envelopes (not ADSR), uPD933 sound chip.
Hardware accuracy is the top priority; MAME (mame0285) is the reference
emulator, the firmware disassembly and ROM dump are the ground truth.

## Repo Location

`/Users/jesthuecarlskov/code/cz-101/`

**Do not confuse with:**
- `/Users/jesthuecarlskov/code/cz-400/` — separate CZ-400 project
- `/Users/jesthuecarlskov/code/CZ-400 ` (trailing space) — RE data for CZ-400

## Build & Test

```bash
cd /Users/jesthuecarlskov/code/cz-101
cmake --build build-make -j8                    # full build + INSTALLS VST3/AU
./build-make/tests/cz101_tests                  # 53/53 passing
./build-make/tests/upd933_mame_compare          # chip math vs MAME: 182784 checks, 0 errors
./build-make/tests/mame_chip_compare            # chip audio vs MAME: all OK (exit 0)
./build-make/cz101_screenshot out.png 1180 720  # headless UI render (default size 1180x720)
./build-make/cz101_render /tmp                  # offline render + sanity checks (takes a DIRECTORY)
```

Installs to `~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` and
`~/Library/Audio/Plug-Ins/Components/CZ101.component` automatically.
Active build tree is `build-make` (Unix Makefiles); `build/` (Xcode) is stale.

## Current State

### What Works

| Area | Status |
|------|--------|
| uPD933 oscillator | Chip-exact from MAME reference — 8 waveforms, 8 windows, dual-wave cycle alternation. Default mode; mathematical approximation kept as `oscMode` option |
| ROM factory presets | All 16 real presets from the firmware ROM dump, correct names from the operation manual, embedded via `FactorySysexData.h` |
| MAME audio validation | All 16 presets rendered and correlated against MAME capture: 14/16 >= 0.977 (see below) |
| Sysex parser/writer | 264-byte CZ-101 format both directions; LOAD/SAVE buttons in header; round-trip tested |
| 8-stage envelopes | Hardware-faithful Rate/Level envelopes (DCA/DCW/DCO, both lines), interactive editor in the displays (select, drag, scroll, right-click sustain, shift+click end step) |
| ADSR fallback | Auto-activates when the user tweaks an ADSR knob (8-stage env for that target auto-disables); guard `isLoadingPreset` prevents this during loads |
| Detune | Full hardware quad: polarity +/-, OCT 0-3, NOTE 0-11, FINE 0-60 (commit `355333e`) |
| Wave2 alternation | Per-line WAVE 2 choice knobs ("---" + 8 waves) driving the hardware cycle-alternation bit (commit `06efa34`) |
| Pitch env | Hardware DCO LEVEL depth (66 = +1 octave, fine/coarse split) + RATE speed knob; value text shows semitones (commit `6737a52`) |
| PANIC button | Hard cut — instant silence, no release tail (commit `6ce9559`); MIDI CC 120 = hard cut, CC 123 = soft release |
| Real-time param response | Held notes respond to knob changes (patch re-read every block) |
| State persistence | Full patch state via APVTS + `env8` ValueTree node; legacy-session migrations in `setStateInformation` |
| UI | CZ-101 color scheme, 3 panels + keyboard, DCW/DCA visualizations in their sections |

### MAME validation scores (all-16, 40 kHz, C4, 1.5 s notes)

Elec. Piano 1.0000, Funky Clavi. 0.9999, Brass Ens 2 0.9998, Brass Ens 1
0.9994, String Ens 1 0.9986, Fantastic Sound 0.9983, Carillon 0.9975,
Fantastic Piano 0.9964, Vibraphone 0.9943, Crispy Xylophone 0.9931,
Elec. Organ 0.9903, Fantastic Sound 2 0.9882, Trumpet 0.9869,
Synth. Strings 0.9774 — then two settled deviations:

- **Synth. Bass 0.9146** — DECIDED: keep the correct envelope model. MAME
  loses the DCW step-arrival interrupt when it collides with the DCA IRQ
  (edge-sensitive INT1); probably a MAME artifact, not hardware behavior.
  Do not emulate the IRQ-loss rule. Settle only with a real recording.
- **Steel Drum 0.2620** — inherent: the preset's pitch-mod noise source
  uses MAME's global PRNG (a placeholder, not a hardware model). Our white
  noise has the same distribution, different sequence. Unmatchable without
  fitting to the emulator.

Correct preset names (manual order = ROM order): Brass Ens 1, Trumpet,
Fantastic Piano, String Ens 1, Elec. Piano, Elec. Organ, Fantastic Sound,
Synth. Bass, Brass Ens 2, Vibraphone, Crispy Xylophone, Synth. Strings,
Funky Clavi., Carillon, Fantastic Sound 2, Steel Drum.

## Architecture Map

```
src/dsp/            engine, plain C++ (no JUCE), unit tested
                    Patch.h (parameter model + pitchmath helpers),
                    Upd933Oscillator, PhaseDistortionOscillator,
                    EnvelopeGenerator (ADSR), EnvelopeGenerator8 (8-stage),
                    Voice, SynthEngine, Chorus, Lfo, WhiteNoise
src/                JUCE glue: Parameters (APVTS; paramInfo table is indexed
                    by pid enum — enum and table MUST stay in sync),
                    PresetManager (the 16 ROM factory programs, parsed from
                    the embedded sysex dump — no hand-made programs),
                    PluginProcessor, PluginEditor, SysexParser, SysexWriter
src/ui/             LookAndFeel, Controls (SectionPanel, ParameterStrip),
                    ScopeComponent, WaveformDisplay, DcaEnvelopeDisplay,
                    Envelope8Renderer
tests/              cz101_tests (DSP + plugin layer + headless editor tests),
                    upd933_mame_compare, mame_chip_compare
tools/              render.cpp, screenshot.cpp
docs/               PLAN_CONTROL_FIDELITY.md (control audit + spec table),
                    REPO_STATE.md (historical snapshot, partly outdated),
                    reference/ (manuals, sysex specs, ROM)
```

Key mechanisms:
- `processBlock` calls `Parameters::readPatch` + `engine.setPatch` EVERY
  block — knob changes reach held notes with no listener wiring. The
  parameter-listener lists in the processor exist ONLY for the 8-stage
  auto-disable logic in `parameterChanged`.
- Message-thread → audio-thread signals (PANIC) go through an
  `std::atomic<bool>` consumed at the top of `processBlock`. Never touch
  `engine` from the message thread.
- `patchesEqual` (tests) + `factory_presets_survive_the_plugin_parameter_
  round_trip` guard every sound-affecting Patch field through the
  parse → applyPatch → readPatch path. Any new Patch field MUST be added
  to both, or presets silently lose it in the plugin path (this exact bug
  happened with wave2 alternation, commit `ba782a8`).

## Key Hardware Facts (verified — do not re-derive)

- Chip tuning: A4 = note 62 = 442 Hz; chip note = MIDI − 7; pitch word 7.9
  fixed (NOTE_SHIFT = 9); phase counters zeroed at note-on.
- Volume: no per-line level exists. Gain = 2^(13i/511 − 12) from the DCA
  envelope current value only (chip-exact, tested over 512 steps).
- Detune (patch bytes 1-3): byte1 bit0 = polarity; byte3 = oct*12+note
  (&0x7F); byte2 = serialise(fine)<<2 with serialise(L) = L+(L>15)+(L>30)+
  (L>45), inverse convert(S) = S−(S>15)−(S>31)−(S>47). Serialized values
  16/32/48 never occur. Audio = sign*(byte3 + byte2/256) semitones.
- DCO envelope LEVEL (UI 0-99) → pitch offset: below 64 fine units
  (level/16 semitones, 6.25 cents each); from 64 coarse units
  ((level−60)*2 semitones, so 66 = +1 octave, 72 = +2). Stored byte:
  u<64 ? u : u+4, bit 6 = coarse flag. RATE 0-99 is a slope angle:
  0 = slow/flat, 99 = fast/vertical (same for all envelopes).
- Patch layout (128 bytes) and envelope byte offsets: see
  `docs/PLAN_CONTROL_FIDELITY.md` and the parser; level byte bit7 =
  sustain marker, rate byte bit7 = direction.
- Waveform word: wave1 = bits 7-5, wave2 code = bits 4-2, wave2Present =
  bit 1, window = bit 0 + byte15 bits 7-6; modulation bits byte15 5-2
  (ring 0x20, PM 0x10, noise-src 0x08, mute 0x04).

## Known Limitations / Deviations (documented, decided)

1. **~~Pitch env knobs~~ RESOLVED** (`6737a52`): hardware LEVEL/RATE
   semantics; only the one-shot sweep shape and explicit dir switch
   remain simplifications of the full 8-stage DCO envelope.
2. **~~Wave2 alternation had no UI knob~~ RESOLVED** (`06efa34`).
3. **Window functions** exist in chip data but not in CZ-101 sysex; the
   UI exposes them anyway (extension).
4. **modLevel/noiseLevel** are continuous 0-99; hardware is on/off bits
   per line (extension). **dcaVelocity** — CZ-101 has no velocity (extension).
   **chorus/outputLevel** — no chorus on hardware; volume is a physical
   knob (extensions).
5. **Resonance toggle** — hardware carries resonance in waveforms 6-8
   (extension). Hardware UI combination rules (FIRST 6-8 restrict SECOND)
   are not enforced.
6. **Missing hardware performance functions**: Tone Mix, Solo, Key
   Transpose, Compare/Recall paradigm (host DAW covers most).
7. **~~Hand-made presets~~ REMOVED** (2026-12-24): the 19 baseline-plugin
   approximations (tuned for the old simplified engine, never validated,
   misleading names) are gone; the program list is the 16 real HW factory
   presets only.

## Recent Commits (newest first)

- `06efa34` Wave2/alternation choice knobs per line (+ legacy migration)
- `6737a52` Pitch env knobs use hardware DCO LEVEL/RATE semantics
- `c70cadb` HANDOFF.md rewritten to current state
- `6ce9559` PANIC is a hard cut (Voice::kill + SynthEngine::panic + atomic flag)
- `355333e` Detune split into hardware OCT/NOTE/FINE/polarity + session migration
- `ba782a8` CRITICAL: factory presets lost dual-wave alternation in plugin path
- `b71637b` Removed non-hardware Line Level knobs
- `6714f7c` Phase reset, modulation routing, 1+1' envelope sharing
- `bbc5968` Chip-exact ring mod / pitch mod / noise PM
- `b8dae7d` Hardware-faithful vibrato LFO decoded from firmware

## Next Steps (priority order)

1. User validation in Bitwig: detune controls on factory presets, PANIC
   hard cut, pitch env semitone readout, WAVE 2 knobs on alternation
   presets (Elec. Organ, Fantastic Piano, Synth. Bass, Synth. Strings,
   Carillon), live parameter response.
2. Optional: DCO note-cap table (ROM 0x044f); hardware performance
   functions (Tone Mix, Solo, Key Transpose); enforce the hardware
   wave-combination rules in the WAVE 2 choice lists.
3. Sync `docs/REPO_STATE.md` (historical, partly outdated) or mark it
   clearly as archive.

## Gotchas

- `paramInfo` table in Parameters.cpp is indexed directly by pid enum
  value — enum order and table rows MUST match exactly (the controlSpec
  test enforces count, not order).
- APVTS parameter IDs are string-based, so enum renumbering does not
  break state recall; orphaned old properties are harmless unless read
  (migrate and remove them in `setStateInformation`).
- `layoutStrips` clamps strip height to [48, 68] and centers strips in
  their cells — too many rows for the panel height causes OVERLAP, not
  shrinking. Verify layout changes with `cz101_screenshot`.
- `AudioParameterChoice::choices` is a public member (JUCE 9) — no getter.
- `Button::getButtonText()` not `getText()`; `triggerClick()` is async —
  pump with `MessageManager::runDispatchLoopUntil` in headless tests.
- `processBlock` injects keyboard-state events into the caller's
  MidiBuffer — clear it every block in audio tests.
- Test framework (tests/Test.h) has only TEST_CASE/CHECK/CHECK_NEAR
  (no REQUIRE/INFO).
- The CZ-101 operation manual PDF in docs/reference/manuals/ is
  image-scanned (no text layer) — use web search for manual content.
- /tmp validation sources (firmware disassembly, MAME src, render tool,
  cmp_all16.py) are NOT reboot-safe; rebuild from this repo + MAME if
  lost. MAME binary: `~/Downloads/mame0285-arm64`.
