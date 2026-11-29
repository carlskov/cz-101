# Plan: CZ-101 Control Fidelity Verification

> Status: **not started** — this is the immediate next task on `main`.
> Starting point: `main` @ `8126269`, clean tree, 26/26 tests green in `build-make`.

## Steps

1. **Audit parameter definitions against hardware spec.**
   Cross-reference every entry in `src/Parameters.h` (id, min, max, default)
   against the CZ-101 service manual / CZ SysEx spec. Flag any parameter
   whose range or default differs from hardware. Reference points:

   | Parameter        | Hardware range | Default |
   |------------------|----------------|---------|
   | Line wave select | 8 choices      | 0 (saw) |
   | DCW              | 0-99           | 99?     |
   | DCA env rates    | 0-99           | patch   |
   | Vibrato rate     | 0-99           | patch   |
   | Vibrato delay    | 0-99           | patch   |
   | Vibrato wave     | 4 choices      | 0 (tri) |
   | Key follow       | -9 ... +9      | 0       |
   | Line 2 detune    | +/-12 (semi)   | 0       |

   (`?` = confirm against the manual before coding the table into a test.)

2. **Write the spec table as code.**
   Add a `constexpr` spec table (id -> {min, max, default}) in
   `tests/plugin_tests.cpp` (or a new `tests/ControlSpec.h` if it grows).
   One TEST_CASE iterates all 24 parameter IDs and asserts min/max/default
   against the table.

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

- [ ] Spec table covers all 24 parameter IDs with hardware-sourced ranges.
- [ ] One TEST_CASE asserts every ID's min/max/default against that table.
- [ ] Curve tests cover at least DCW, DCA env, vibrato rate/depth/delay.
- [ ] Full suite green (existing 26 + new spec/curve tests).
- [ ] Deviations from hardware documented in `docs/REPO_STATE.md`.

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
