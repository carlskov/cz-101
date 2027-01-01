# CZ-101 Reference Materials

Collected 2026-12-23. Sources and contents for verifying the plugin against
real CZ-101 hardware behavior. These are reference inputs, not current plugin
status; see [`docs/HANDOFF.md`](../HANDOFF.md) for the current state.

## Directory Structure

```
docs/reference/
├── manuals/
│   ├── cz101_operation_manual.pdf    (1.2 MB) — User manual with specs,
│   │                                        envelope tables, factory preset list
│   └── cz101_service_notes.pdf       (2.9 MB) — Schematics, CPU/sound chip
│                                            documentation, calibration
├── sysex/
│   ├── rom-factory/                  — ACTUAL ROM factory presets (used by plugin)
│   │   ├── preset_patch_rom.bin      (2048 bytes) — Raw ROM data: 16 patches x 128 bytes
│   │   │                               Source: ajxs/casio_cz101_rom_disassembly
│   │   │                               (BINCLUDEd at patch_rom_preset_6000 in firmware)
│   │   └── ROM01-16_*.syx            (264 bytes each) — Converted to sysex format
│   │                                   Names from CZ-101 operation manual:
│   │                                   Brass Ens 1, Trumpet, Fantastic Piano, String Ens 1,
│   │                                   Elec. Piano, Elec. Organ, Fantastic Sound, Synth. Bass,
│   │                                   Brass Ens 2, Vibraphone, Crispy Xylophone, Synth. Strings,
│   │                                   Funky Clavi., Carillon, Fantastic Sound 2, Steel Drum
│   ├── cz101-factory/                — Third-party internal RAM dumps (NOT ROM presets)
│   │   ├── Internal01-16.syx         (264 bytes each) — User RAM bank dumps (program 20-2F)
│   │   │                               Source: polynominal.com free sample pack
│   │   │                               WARNING: These are NOT the ROM factory presets.
│   │   │                               Kept for reference only — not loaded by the plugin.
│   │   ├── Preset02 [Trumpet].syx    — Named presets (different data from Internal files)
│   │   ├── Preset03 [Violin].syx
│   │   ├── Preset10 [Vibraphone].syx
│   │   ├── Preset11 [Crispy Xylophone].syx
│   │   └── DUMPREQ.syx               — Dump request message
│   └── CZ-230S/                      — 99 presets compatible with CZ-101
│       ├── presets/*.syx             — Individual patch files
│       ├── CZ230S-00-15.syx, CZ230S-16-31.syx, CZ230S-31-47.syx,
│       │   CZ230S-48-63.syx, CZ230S-64-79.syx, CZ230S-80-95.syx
│       │       (4224 bytes / 16 patches each; filenames preserved as downloaded)
│       ├── CZ230S-96-99.syx          (1056 bytes / 4 patches)
│       └── CZ230Sindex.txt           — Bank index
├── sysex-format/
│   ├── sysex.md                      — Complete MIDI/sysex specification
│   │                                    (from youngmonkey via ajwills72/cz101)
│   └── ajwills72_README.md           — Resource index with more links
├── upd933_ref.cpp                    — MAME behavioral model of the sound chip
├── upd933_ref.h                      — (by Devin Acker, via synthcores)
├── upd933_tables.cpp                 — Table generation code
└── upd933_cosine.hex                 — The 2048-entry cosine table
```

The downloaded `CZ230S-31-47.syx` filename overlaps the preceding `16-31` range
at patch 31; the filename is preserved unchanged.

## CZ-101 Memory Banks (from official sysex spec)

The CZ-101 has three separate patch banks:

| Program # | Bank | Type | Access |
|-----------|------|------|--------|
| 00-0F | Preset sounds 1-16 | ROM | Read-only — **the actual factory presets** |
| 20-2F | Internal sounds 1-16 | RAM | User-writable |
| 40-4F | Cartridge sounds 1-16 | Cartridge | Optional RAM cartridge |

The plugin loads the **ROM preset bank** (program 00-0F) extracted from
`preset_patch_rom.bin` in the ajxs/casio_cz101_rom_disassembly repo.
This file is `BINCLUDE`d directly into the firmware ROM at `patch_rom_preset_6000`.

## Sysex Patch Format (264 bytes)

```
Offset         Size  Description
0x00-0x06      7     Header: F0 44 00 00 70 20 60
0x07-0x106   256     256 nibbles encoding 128 patch bytes, low nibble first
0x107          1     0xF7 — Sysex end
```

Total: 7 + 256 + 1 = 264 bytes. See `sysex-format/sysex.md` for the parameter
layout after nibble decoding, and `src/SysexParser.h` for the plugin's patch map.

## Key Technical Facts (from manuals)

### Envelopes
- 8 stages per envelope, each with RATE (0-99) and LEVEL (0-99)
- 6 envelopes total: DCO pitch, DCW wave, DCA amplitude — per line (2 lines)
- RATE 00 = flat/slow, 99 = near vertical/fast (slope angle)
- DCO env LEVEL 66 = +1 octave, 66+6n = +n octaves
- DCW env LEVEL 99 = selected waveform, 00 = pure sine
- Sustain and end points assignable to any stage

### Waveforms (manual front-panel names)
- 8 base waveforms: SAW, SQUARE, PULSE, DOUBLE SINE, SAW/PULSE,
  RESONANCE I/II/III
- 8 window functions; valid waveform/window combinations are restricted by
  hardware rules rather than forming an unrestricted 64-combination matrix
- Resonance waves (6-8) cannot be combined with all windows
- All derived from a single 2048-entry cosine table via phase warping

### Plugin raw chip cases

The plugin UI exposes the raw uPD933 transfer-function cases, not the manual's
front-panel names above: 0=SAW, 1=SQR, 2=PLS, 3=`---` (silent, undocumented),
4=DBL (double sine), 5=S/P (saw/pulse), 6=RES (resonance), and 7=DBL-P (double
pulse, undocumented). All 8 chip windows are exposed; front-panel combination
rules are not fully enforced.

### Controls (front panel)
- VIBRATO: WAVE 1-4, DELAY 0-99, RATE 0-99, DEPTH 0-99
- OCTAVE: RANGE -1/0/+1
- DETUNE: OCT 0-3, NOTE 0-11, FINE 0-60
- BEND RANGE: 0-12 semitones
- PORTAMENTO TIME: 0-99
- TONE MIX: LEVEL 1-9
- LINE SELECT: 1, 2, 1+2', 1+1'
- MODULATION: RING, NOISE (on/off per line)

### Sound Chip (uPD933)
- 8 voices, time-shared at 40 kHz sample rate
- 112 clocks per sample at 4.48 MHz
- 3 envelopes per voice (DCA, DCW, DCO) — hardware rate/target based
- Ring modulation and noise between voice pairs
- See upd933_ref.cpp for the complete behavioral model

## Audio Reference Links

These cannot be downloaded directly but are useful for AB comparison:

- **MAME CZ-101 all 32 presets**: https://www.youtube.com/watch?v=ljtPzxF7gZo
  (Emulated hardware running factory presets — closest to authentic reference)
- **CZ-101 sound demo**: https://www.youtube.com/watch?v=c9iIHNVh36A
- **CZ-101 preset tones**: https://www.youtube.com/watch?v=S24OMMA94p4

## Online Resources

- **Casio CZ App overview** — Official Casio description of the four line-output
  types and two-DCO detuning: https://web.casio.com/app/en/cz/
- **madtheory.com** — In-depth CZ technology article by Tomás Mulcahy
  http://madtheory.com/site/?p=320
- **kasploosh.com/cz** — Sampled base waveforms (paid), sysex tools
  https://www.kasploosh.com/cz/
- **ajwills72/cz101** — Sysex docs, resource index
  https://github.com/ajwills72/cz101
- **ajxs/casio_cz101_rom_disassembly** — Firmware disassembly
  https://github.com/ajxs/casio_cz101_rom_disassembly
- **synthcores/cores/cz101** — FPGA implementation with MAME reference
  https://github.com/gmcnaught/synthcores

## Using These Materials for Verification

1. **Sysex patches**: Parse the 264-byte format, extract parameter values,
   load into the plugin, compare output
2. **Manuals**: Cross-reference envelope times, waveform shapes, control ranges
3. **uPD933 model**: Already integrated as the uPD933 oscillator mode
4. **YouTube videos**: AB listening comparison (manual process)
5. **MAME**: The reproducible all-16 capture/render/compare workflow is in
   [`tools/mame/README.md`](../../tools/mame/README.md) (requires external
   MAME 0.285 and ROM files).
