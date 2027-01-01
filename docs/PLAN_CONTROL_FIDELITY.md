# Plan: CZ-101 Control Fidelity Verification

> **ARCHIVED HISTORY — NOT CURRENT STATE (archived 2026-12-24).**
> This was the control-fidelity plan at `main` @ `8126269` (26/26 tests). Its
> tables and decisions predate the uPD933 default, ROM presets, 8-stage
> envelopes, wave2 controls, detune split, line-level removal and preset cleanup.
> In particular, the old line-level decision below was reversed and those knobs
> were removed. Use `docs/HANDOFF.md` for current state and the live
> `controlSpec[]` table in `tests/plugin_tests.cpp` for current parameter ranges.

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
| DCW Key Follow | 0-9 unsigned (`dcwKeyFollow`) | WAVE RANGE = 0-9 | **RESOLVED** (was -3..+3; hardware semantics) |
| DCW End | 0-99 (`dcwEnd`) | env end level 0-99 | **MATCH** |
| DCA Key Follow | 0-9 unsigned (`dcaKeyFollow`) | AMP RANGE = 0~9 | **RESOLVED** (was -3..+3; shortens envelopes now) |
| DCA Velocity | 0-3 (`dcaVelocity`) | none on CZ-101 (CZ-1 touch) | Extension |
| Vibrato | 0-99 depth (`vibrato`) | DEPTH 0-99 | **RESOLVED** (rate split out into `vibratoRate`) |
| Vibrato Delay | 0-99 (`vibratoDelay`) | DELAY 0-99 | **MATCH** |
| Vibrato Wave | 4 (TRI/SQR/SAWU/SAWD) | WAVE = 1~4 | **RESOLVED** (was 2) |
| Pitch Env | 0-99 = hardware DCO env LEVEL; <64 fine = level/16 st, >=64 coarse = (level-60)*2 st (`pitchEnv`) | DCO env LEVEL 0-99, 66 = +1 oct, 66+6n = +n oct | **RESOLVED** (2026-12-24: remapped to hardware LEVEL units; value text shows semitones) |
| Pitch Env Dir | DOWN/UP (`pitchEnvDir`) | (implicit in env step sequence) | Extension (explicit sign) |
| Pitch Rate | 0-99 = sweep speed, 0=slow 99=fast (`pitchEnvRate`) | DCO env RATE 0-99 slope angle | **MATCH** (added 2026-12-24; took over the old speed role) |
| Mod | 0-99 (`modLevel`) | RING on/off per line | Extension (continuous depth) |
| Noise | 0-99 (`noiseLevel`) | NOISE on/off per line | Extension (continuous depth) |
| Detune | 0-99, 50 center, +/- ~100 cents (`detune`) | +/- OCT 0-3 + NOTE 0-11 + FINE 0-60 (~1.67 cents each) | Simplified fine-only detune — intentional |
| Chorus | 0-99 (`chorus`) | no chorus on CZ-101 | Extension |
| Output | 0-100 (`outputLevel`) | physical volume knob | Extension |

Not modeled (out of scope for the single-patch plugin): OCTAVE per tone
(-1/0/+1), LINE SELECT, PORTAMENTO TIME, TONE MIX, BEND RANGE.

### Still flagged for a decision (any future fidelity fix)

1. **~~Pitch env semantics~~ RESOLVED 2026-12-24.** `pitchEnv` now uses
   hardware DCO env LEVEL units (66 = +1 octave, fine/coarse split per the
   firmware storedLevel conversion) and a new `pitchEnvRate` knob carries
   the hardware RATE (0=slow, 99=fast). The one-shot sweep shape and the
   explicit direction switch remain simplifications of the full 8-stage
   DCO envelope (which the env8 editor exposes authentically). Old
   sessions migrate in `setStateInformation` (speed -> rate, fixed 24 st
   -> level 72).

### Match already (spec table can assert as-is)

dcwValue, dcw Attack/Decay/Sustain/Release, dcwEnd, dca Attack/Decay/
Sustain/Release, vibratoDelay, vibrato (depth), vibratoRate, vibratoWave:
all with hardware semantics; envelope rate curve is exponential with 99 =
fastest, matching the manual's "99 = near vertical slope".

### Fidelity fixes applied during step 3 (curve tests caught real bugs)

1. **Envelope rate direction was inverted.** The plugin mapped rate value 0 to
   the shortest time and 99 to the longest — the CZ-101 manual is unambiguous:
   RATE is a slope angle, 00 = flat (slowest), 99 = near vertical (fastest).
   `EnvelopeGenerator::secondsForTime` now maps 99 -> minSeconds and 0 ->
   maxSeconds.
2. **Factory programs + defaults re-tuned time-exactly.** Every envelope rate
   value was flipped v -> 99-v (the exponential curve satisfies
   seconds_new(99-v) == seconds_old(v) exactly), so all 19 programs sound
   identical to before, under hardware semantics. Defaults in `Patch.h` and
   `Parameters.cpp` flipped the same way.
3. **DCA key scaling direction was inverted.** The envelope duration scale
   multiplied durations as the note rose — the manual says key follow
   *shortens* the envelope the higher the note. `Voice::start` now scales
   with (60 - note).

### Resolved (vibrato split, wave choices, key follow)

1. **Vibrato rate/depth split**: new VIBRATO RATE parameter (0-99, exponential
   0.9-15 Hz); `vibrato` keeps the printed 0-99 depth role. Factory programs
   carry `vibratoRate = <old depth>` so the sound is unchanged.
2. **Vibrato wave 4 choices**: TRI, SQR, SAWU (saw up), SAWD (saw down) -
   `Lfo::Shape`, four-way switch strip.
3. **Key follow 0-9**: `dcwKeyFollow`/`dcaKeyFollow` are now unsigned 0-9.
   The DCW curve bends high notes toward a pure sine (hardware direction) and
   the DCA key follow shortens envelopes as notes rise. Factory remaps:
   -1 -> 3 (Big Brass DCW, Electric Piano DCA), -2 -> 6 (Saw Bass DCW).

Still open (documented deviation, decide later):

4. ~~Pitch env~~ RESOLVED 2026-12-24 (see above): level/rate now hardware
   semantics; only the one-shot shape and explicit dir switch remain
   simplified.

## Addendum: Line Level Investigation (2026-12-23)

Verified against MAME `upd933_ref.cpp:377-379`: the uPD933 chip has **no
separate volume register**. Amplitude is controlled entirely by the DCA
envelope's current value, which directly indexes the volume table:

```cpp
const u16 volume = m_dca[vnum].m_current >> ENV_DCA_SHIFT;
sample = ((s32)sample * t.volume[volume]) >> VOLUME_SHIFT;
```

**Decision: keep `line1Level`/`line2Level` as plugin extensions (Option A).**
They apply a pre-DCA gain at the oscillator input. ROM presets default to
99 (full), so hardware patches sound authentic — the DCA envelope data does
all the amplitude work, matching the chip. The knobs are useful for sound
design (balancing lines differently than the original patch). Provenance
strings in `controlSpec[]` updated to document this.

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
   The pitch env row was the last "flagged" entry; it was remapped to
   hardware LEVEL/RATE semantics on 2026-12-24 (see above). When a
   deviation gets fixed (or a decision lands), update the
   row and the audit doc together.

3. ~~**Verify response curves, not just endpoints.**~~ **DONE** — four new
   TEST_CASEs in `tests/plugin_tests.cpp`:
   `envelope_rate_curve_is_exponential_with_99_fastest` (endpoints, geometric
   midpoint, strict monotonic decrease, behavioural fast/slow attack),
   `dcw_amount_shapes_the_timbre_monotonically` (Goertzel harmonic energy
   rises monotonically across DCW 0/33/66/99; 0 = pure-ish core),
   `vibrato_rate_delay_and_depth_follow_the_audited_mapping` (rate curve
   0.9->15 Hz increasing, delay curve 0->4 s, LFO peak = +/-1 => depth 99 =
   +/-50 cents, delay window silent then full depth),
   `dca_key_follow_rolls_off_high_notes` (engine-level RMS: flat at kf 0,
   high notes quieter at kf -3). They caught the envelope-rate inversion and
   the key-scaling inversion — both fixed (see "Fidelity fixes").
   The pre-existing `envelope_times_are_monotonic` and engine release tests
   in `tests/dsp_tests.cpp` were updated to the hardware direction.

4. ~~**Run, fix, document.**~~ **DONE** — suite is 31/31 green; the two curve
   inversions found were fixed (above); deviations live in
   `docs/REPO_STATE.md` under "Control fidelity".

## Acceptance criteria

- [x] Spec table covers all 29 parameters (27 strips + chorus + output) with the audited CZ-101 provenance (step 1).
- [x] One TEST_CASE asserts every id's min/max/default + live APVTS range/choices/defaults against the table (`control_spec_matches_the_cz101_hardware_audit`).
- [x] Curve tests cover DCW, DCA env rate, vibrato rate/depth/delay, key follow (step 3).
- [x] Full suite green — 31/31 (26 original + spec test + 4 curve tests, DSP tests updated).
- [x] Deviations documented in `docs/REPO_STATE.md` (step 4; the audit itself lives in this doc).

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
