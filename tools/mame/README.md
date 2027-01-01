# MAME factory-preset comparison

This directory preserves the final all-16 factory-preset comparison workflow.
It compares the current engine with MAME 0.285 running the CZ-101 firmware.
The chip-level formula and audio comparisons already live in `tests/`; a full
MAME source tree is not needed for those tests and is not copied here.

## Files

| File | Purpose |
|------|---------|
| `capture_all16.lua` | Drives the MAME front panel through all 16 ROM presets and plays C4 for 1.5 seconds per preset |
| `render_all16.cpp` | Builds `cz101_mame_render`, which renders the same 16 ROM patches through the current engine |
| `compare_all16.py` | Finds onsets, aligns windows, and reports pitch, waveform correlation, and relative harmonics |

The original final scripts were recovered from `/private/tmp/all16.lua`,
`/private/tmp/render_mame_cmp.cpp`, and `/private/tmp/cmp_all16.py` on
2026-12-25. Paths are now explicit, the renderer handles all 16 presets in one
run, and the comparator no longer executes on import.

## External requirements

- MAME **0.285**. The installed macOS binary is
  `~/Downloads/mame0285-arm64/mame`; `mame0285-arm64` is a directory, not the
  executable.
- A CZ-101 ROM set visible through MAME's `rompath`. The existing set is
  `~/Downloads/mame0285-arm64/roms/cz101.zip`. ROMs are external test inputs;
  do not assume they may be redistributed. See `docs/COMMERCIAL.md`.
- Python 3 for the comparator; it uses only the standard library.
- The normal CMake build tree in `build-make`.

The inspected MAME source tree was clean upstream commit
`f379cd060ac3b2bd567ebbd0957aed059d6895ff` (`Bumped version to 0.285`).
There were no local source modifications to preserve. The framework-free chip
reference used by the tests is already in `docs/reference/upd933_ref.{cpp,h}`.

### Known ROM warning

The currently installed `cz101.zip` produces this MAME warning:

```text
hd44780_a00.bin WRONG CHECKSUMS:
    EXPECTED: CRC(e459877c) ... BAD_DUMP
    FOUND: CRC(c71c0011) ...
WARNING: the machine might not run correctly.
```

A headless smoke test still produced a valid 40 kHz WAV with this warning.
Treat ROM identity and checksums as comparison variables; do not assume a
different ROM set will produce identical captures.

## 1. Build and render the current engine

Run all three steps in order in the same shell. This step creates a fresh work
directory; the later steps reuse it so the MAME capture starts with clean NVRAM.

```bash
REPO="$HOME/code/cz-101"
WORK="$(mktemp -d /tmp/cz101-mame.XXXXXX)"
printf 'Work directory: %s\n' "$WORK"

cmake -G "Unix Makefiles" -S "$REPO" -B "$REPO/build-make" -DCMAKE_BUILD_TYPE=Release
cmake --build "$REPO/build-make" --target cz101_mame_render -j8
"$REPO/build-make/cz101_mame_render" \
  "$WORK/ours" 1.5 \
  "$REPO/docs/reference/sysex/rom-factory/preset_patch_rom.bin"
```

This creates `$WORK/ours/our_p0.wav` through `our_p15.wav`. Each file is mono
16-bit PCM at 40 kHz, with C4 (MIDI note 60) starting at sample zero, released
after 1.5 seconds, and a total duration of 3.0 seconds. The renderer uses raw
engine mode, master level 1.0, and no chorus. It constructs a fresh engine for
each preset.

The ROM path argument is optional when running from the repository root; the
default is `docs/reference/sysex/rom-factory/preset_patch_rom.bin`.

## 2. Capture MAME

```bash
REPO="$HOME/code/cz-101"
MAME_DIR="$HOME/Downloads/mame0285-arm64"
# Reuse WORK from step 1; do not reset it here.

mkdir -p "$WORK/cfg" "$WORK/nvram" "$WORK/snap"

"$MAME_DIR/mame" cz101 \
  -rompath "$MAME_DIR/roms" \
  -cfg_directory "$WORK/cfg" \
  -nvram_directory "$WORK/nvram" \
  -snapshot_directory "$WORK/snap" \
  -noreadconfig -nowriteconfig \
  -video none -sound none \
  -samplerate 40000 \
  -autoboot_script "$REPO/tools/mame/capture_all16.lua" \
  -wavwrite "$WORK/mame_all16.wav" \
  -seconds_to_run 55 \
  -nothrottle -skip_gameinfo
```

The separate config/NVRAM/snapshot directories and `-noreadconfig
-nowriteconfig` keep the run from depending on or modifying the user's normal
MAME configuration. Because `WORK` is fresh, NVRAM starts empty; use another
new `WORK` directory for each independent reference capture. With MAME 0.285,
`-sound none` suppresses live audio but `-wavwrite` still records the mixer;
this was smoke-tested.

MAME also prints `[LUA] emu.register_frame is deprecated`. That warning is
expected: the script intentionally retains the API used for the reference
capture. See the comment in `capture_all16.lua` before replacing it.

### Capture timing

- Lua frame callbacks run at 50 Hz.
- Preset `i` uses base frame `80 + 160*i`.
- Note-on is base + 50 frames: `2.6 + 3.2*i` seconds.
- Note-off is base + 125 frames, giving a 1.5-second hold.
- The upper bank is selected through the front-panel Select button using
  firmware address `0x8026`, bit 3.
- Total capture length is 55 seconds.

These details are specific to the MAME 0.285 CZ-101 driver and firmware. Do not
reuse the script unchanged with another emulator version without checking its
input fields, frame rate, and memory map.

## 3. Compare

```bash
python3 "$REPO/tools/mame/compare_all16.py" \
  "$WORK/mame_all16.wav" "$WORK/ours"
```

For a quicker single-preset check:

```bash
python3 "$REPO/tools/mame/compare_all16.py" \
  "$WORK/mame_all16.wav" "$WORK/ours" --only 0
```

`--only` is zero-based and may be repeated. `--search N` changes the default
+/-400-sample alignment search. The comparator requires equal sample rates and
uses the first channel if a WAV is stereo.

Correlation is diagnostic, not a pass/fail criterion. The recorded baseline in
`docs/HANDOFF.md` has 14/16 presets at correlation >= 0.977, with Synth. Bass at
0.9146 and Steel Drum at 0.2620. Synth. Bass has a decided MAME IRQ-collision
deviation; Steel Drum depends on MAME's global PRNG noise sequence, which is a
placeholder rather than a hardware noise model. Small numerical differences
are possible after engine, MAME, ROM, or configuration changes.

The continuous NOISE-depth extension preserves level 99, the value imported for
ROM noise presets. All 16 engine-rendered WAVs were byte-identical before and
after that change on 2026-12-26. Lower custom NOISE values are a plugin extension,
not a hardware-reference baseline.

## Chip-level checks

These do not require the MAME application or ROM set:

```bash
"$REPO/build-make/tests/upd933_mame_compare"
"$REPO/build-make/tests/mame_chip_compare"
ctest --test-dir "$REPO/build-make" --output-on-failure
```

`upd933_mame_compare` is the pass/fail formula gate for the cosine table, phase
warping, windows, and DCA volume curve. `mame_chip_compare` is **diagnostic-only
and always returns 0**, even if its printed report contains failures; its inclusion
in CTest is not a pass gate. It compiles the framework-free MAME-derived chip model
and compares steady-tone output. Windowed output is excluded because fixed-point
and floating-point phase drift causes misalignment. See the source headers for
scope and harness limitations.
