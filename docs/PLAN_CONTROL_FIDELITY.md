# Plan: CZ-101 Control Fidelity Verification

> Status: **steps 1-2 done** (audit above; spec table implemented in tests).
> Starting point: `main` @ `8126269`, clean tree, 26/26 tests green in `build-make`.

## Step 1 — Audit results (hardware spec vs plugin)

Hardware source: CZ-101 Operation Manual (archive.org
`casio-cosmo-synthesizer-cz-101-operation-manual-095d-sa`), appendix
"Specifications" + "About the Rate and Level Values". Authoritative ranges:

```
VIBRATO (WAVE = 1~4, DELAY = 0~99, RATE = 0~99, DEPTH = 0~99)
OCTAVE (RANGE = -1, 0, +1)
DCO 1/DCO 2  WAVE FORM (FIRST = 1-5 > SECOND = 0-8, FIRST = 6-8 > SECOND = 0-5)
             ENVELOPE GENERATOR/PITCH (STEP = 1~8, RATE = 0~99, LEVEL = 0~99)
DCW 1/DCW 2  KEY FOLLOW (WAVE RANGE = 0-9)
             ENVELOPE GENERATOR/WAVE (STEP = 1~8, RATE = 0~99, LEVEL = 0~99)
DCA 1/DCA 2  KEY FOLLOW (AMP RANGE = 0~9)
             ENVELOPE GENERATOR/AMPLITUDE (STEP = 1~8, RATE = 0~99, LEVEL = 0~99)
DETUNE (OCT = 0~3, NOTE = 0~11, FINE = 0~60), LINE SELECT (1, 2, 1+2', 1+1'),
MODULATION (RING, NOISE)
BEND RANGE (0~12), PORTAMENTO TIME (0~99), TONE MIX (LEVEL = 1~9)
```

Plus: DCO/Pitch-env LEVEL 66 = +1 octave, 66+6n = +n octaves; DCW env LEVEL
99 = selected waveform, 00 = sine; RATE 00 = flat slope (slow), 99 = near
vertical (fast); 8 waveforms = SAW TOOTH, SQUARE, PULSE, DOUBLE SINE,
SAW PULSE, RESONANCE I (triangle), RESONANCE II (trapezoid), RESONANCE III
(sawtooth); "resonance wave forms 6 to 8 cannot be combined" with all
windows.

### Per-parameter verdict

| Parameter | Plugin (id) | CZ-101 hardware | Verdict |
|---|---|---|---|
| Line 1 Wave | 0-2 SAW/SQR/PUL (`line1Wave`) | 8 firsts x window second | Simplified (PD core has 3 shapes) — intentional |
| Line 1 Level | 0-99 (`line1Level`) | none (per-line DCA env) | Extension |
| Line 2 Wave | 0-1 SAW/SQR (`line2Wave`) | same 8 as line 1 | Simplified — intentional |
| Line 2 Level | 0-99 (`line2Level`) | none | Extension |
| Resonance | OFF/ON (`resonance`) | none (waves 6-8 carry it) | Extension |
| DCA A/D/S/R | 0-99 each | 8-step env, RATE 0-99 + LEVEL 0-99 | Simplified ADSR; ranges + exponential rate curve match (99 = fast, like hardware) |
| DCW | 0-99 (`dcwValue`) | DCW level 0-99 (99 = wave, 0 = sine) | **MATCH** |
| DCW A/D/S/R | 0-99 | DCW env rates 0-99 | **MATCH** (simplified env) |
| DCW Key Follow | -3..+3 signed (`dcwKeyFollow`) | WAVE RANGE = 0-9 | **Range mismatch** (see decisions) |
| DCW End | 0-99 (`dcwEnd`) | env end level 0-99 | **MATCH** |
| DCA Key Follow | -3..+3 signed (`dcaKeyFollow`) | AMP RANGE = 0~9 | **Range mismatch** (same as above) |
| DCA Velocity | 0-3 (`dcaVelocity`) | none on CZ-101 (CZ-1 touch) | Extension |
| Vibrato | 0-99, one value = rate AND depth (`vibrato`) | RATE 0-99 and DEPTH 0-99 are **separate** | **Conflation — flagged** |
| Vibrato Delay | 0-99 (`vibratoDelay`) | DELAY 0-99 | **MATCH** |
| Vibrato Wave | 2 (TRI/SQR) | WAVE = 1~4 | **Missing saw up/down** |
| Pitch Env | 0-99 = sweep time, fixed +/-24 semitones (`pitchEnv`) | DCO env LEVEL 0-99, 66 = +1 oct, 66+6n = +n oct | **Semantics differ — flagged** |
| Pitch Env Dir | DOWN/UP | (implicit in env level sign) | Approximation |
| Mod | 0-99 (`modLevel`) | RING on/off per line | Extension (continuous depth) |
| Noise | 0-99 (`noiseLevel`) | NOISE on/off per line | Extension (continuous depth) |
| Detune | 0-99, 50 center, +/- ~100 cents (`detune`) | +/- OCT 0-3 + NOTE 0-11 + FINE 0-60 (~1.67 cents each) | Simplified fine-only detune — intentional |
| Chorus | 0-99 (`chorus`) | no chorus on CZ-101 | Extension |
| Output | 0-100 (`outputLevel`) | physical volume knob | Extension |

Not modeled (out of scope for the single-patch plugin): OCTAVE per tone
(-1/0/+1), LINE SELECT, PORTAMENTO TIME, TONE MIX, BEND RANGE.

### Flagged for a decision (affects Step 2/3 tests)

1. **Vibrato conflation**: one `vibrato` value drives both LFO rate
   (`vibrato.setRate`) and depth (x 0.5/99 semitones). Fix = add a separate
   RATE parameter (depth keeps 0-99; ON/OFF = depth 0) — hardware has both.
2. **Vibrato wave 2 vs 4**: add SAW UP / SAW DOWN LFO shapes.
3. **Key follow -3..+3 vs 0-9**: hardware is an unsigned amount 0-9 with the
   direction fixed by design (higher notes -> closer to pure sine; faster
   DCA envelope decay for higher notes). Options: widen to 0-9 and drop the
   sign, or keep signed and document. Needs a decision before the spec
   table freezes.
4. **Pitch env semantics**: hardware depth = level (66/octave); plugin is a
   one-shot sweep with fixed +/-24 semitone depth and speed control. Either
   remap (value 66 = 1 octave like hardware) or document the deviation.

### Match already (spec table can assert as-is)

dcwValue, dcw Attack/Decay/Sustain/Release, dcwEnd, dca Attack/Decay/
Sustain/Release, vibratoDelay: all 0-99 with hardware semantics; envelope
rate curve is exponential with 99 = fastest, matching the manual's
"99 = near vertical slope".

## Steps

1. ~~**Audit parameter definitions against hardware spec.**~~ **DONE** — see
   "Step 1 — Audit results" above.

2. ~~**Write the spec table as code.**~~ **DONE** — implemented as
   `constexpr ControlSpecEntry controlSpec[]` in `tests/plugin_tests.cpp`
   with one `ControlSpecEntry` per parameter: {id, min, max, default,
   provenance}. Provenance codes: `hw` (matches the manual), `ext` (plugin
   extension), `flagged`/`simplified` (deviation, documented in the audit
   above). TEST_CASE `control_spec_matches_the_cz101_hardware_audit`
   asserts, for every id: table completeness (covers all `numParams`
   exactly once), `Parameters::min/max/default` == spec, the live APVTS
   range (start/end/interval 1 for ints, choice count for choices), and
   `getDefaultValue()` == spec default. Suite is 27/27 green.
   The four "flagged" rows are asserted at their CURRENT plugin ranges;
   when a deviation gets fixed (or a decision lands), update the row and
   the audit doc together.

3. **Verify response curves, not just endpoints.**
   For envelope/vibrato parameters assert mid-range behaviour, e.g.:
   - DCW value 50 is perceptually between 0 and 99 (monotonic, non-clamped).
   - Key follow -9/+9 produce symmetric, opposite pitch deviation from C4.
   - Vibrato depth 0 produces no modulation; depth 99 produces the documented
     maximum (per service manual, in cents if stated).

4. **Run, fix, document.**
   - `cmake --build build-make -j8 && ./build-make/tests/cz101_tests`
   - Fix any parameter whose code range disagrees with the spec table (decide
     per-case: code bug vs. spec-table typo).
   - Append a "control fidelity verified" section to `docs/REPO_STATE.md`
     listing any intentional deviations from hardware.

## Acceptance criteria

- [x] Spec table covers all 28 parameters (24 strips + chorus + output) with the audited CZ-101 provenance (step 1).
- [x] One TEST_CASE asserts every id's min/max/default + live APVTS range/choices/defaults against the table (`control_spec_matches_the_cz101_hardware_audit`).
- [ ] Curve tests cover at least DCW, DCA env, vibrato rate/depth/delay. (step 3)
- [x] Full suite green — 27/27 (26 existing + the new spec test).
- [ ] Deviations documented in `docs/REPO_STATE.md` (step 4; the audit itself lives in this doc).

## Build / test commands

```sh
cmake --build build-make -j8            # all targets
./build-make/tests/cz101_tests          # full suite
./build-make/cz101_screenshot /tmp/x.png 1180 720   # visual check
```

## Gotchas (from this session)

- `AudioParameterChoice::choices` is a public member (JUCE 9) — no getter.
- `Button::getButtonText()` not `getText()`; `triggerClick()` is async —
  pump with `MessageManager::runDispatchLoopUntil` in headless tests.
- Strip sliders are `CzStripLookAndFeel`-drawn; the 24 strips live in
  `ParameterStrip` (12 tone + 6 env + 6 mod), ids via `getParameterId()`.
- `processBlock` injects keyboard-state events into the caller's MidiBuffer
  — clear it every block in audio tests.
