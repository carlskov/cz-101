// Debug: print actual sample values from both MAME chip and our oscillator.
#include "dsp/Upd933Oscillator.h"
#include "../docs/reference/upd933_ref.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

using namespace upd933ref;

static void writeReg (Upd933& chip, u8 reg, u16 value, u64& tick)
{
    chip.write (reg);
    tick += TICKS_PER_SAMPLE;
    chip.write ((u8) (value >> 8));
    tick += TICKS_PER_SAMPLE;
    chip.write ((u8) (value & 0xff));
    tick += TICKS_PER_SAMPLE;
}

int main()
{
    Upd933 chip;
    u64 tick = 0;
    chip.device_reset (tick);
    tick += TICKS_PER_SAMPLE;

    // Enable chip select
    chip.cs_w (0, tick);
    tick += TICKS_PER_SAMPLE;

    // Pitch: note 62 (A4 = 442 Hz)
    writeReg (chip, 0x60, (u16) (62 << 9), tick);

    // Waveform: wave 0 (SAW), window 0 (none)
    // bits 13-15: wave[0] = 0, bits 6-8: window = 0
    writeReg (chip, 0x68, 0, tick);

    // DCA: sustain at target 100, fast rate
    u16 dcaValue = 100;           // target
    dcaValue |= (1 << 7);          // sustain
    dcaValue |= (0x7f << 8);       // fast rate
    writeReg (chip, 0x00, dcaValue, tick);

    // DCW: target 0 (no distortion), sustain
    u16 dcwValue = 0;
    dcwValue |= (1 << 7);
    dcwValue |= (0x7f << 8);
    writeReg (chip, 0x20, dcwValue, tick);

    // DCO: target 0, sustain
    u16 dcoValue = 0;
    dcoValue |= (1 << 7);
    dcoValue |= (0x7f << 8);
    writeReg (chip, 0x10, dcoValue, tick);

    printf ("=== MAME chip output (first 40 samples) ===\n");
    for (int i = 0; i < 40; ++i)
    {
        const s32 s = chip.generate();
        printf ("  [%2d] %6d\n", i, s);
        tick += TICKS_PER_SAMPLE;
    }

    printf ("\n=== MAME chip coverage ===\n");
    printf ("  wave[0] (SAW): %llu\n", (unsigned long long) chip.cov.wave[0]);
    printf ("  window[0]: %llu\n", (unsigned long long) chip.cov.window[0]);
    printf ("  pitch_out_of_range: %llu\n", (unsigned long long) chip.cov.pitch_out_of_range);
    printf ("  dcw_limited: %llu\n", (unsigned long long) chip.cov.dcw_limited);

    // Now our oscillator
    printf ("\n=== Our oscillator output (first 40 samples) ===\n");
    cz101::Upd933Oscillator osc;
    osc.setSampleRate (40000.0);
    osc.reset (0.0);
    const double freq = 442.0;  // Match MAME note 62
    for (int i = 0; i < 40; ++i)
    {
        const float s = osc.process (freq, 0, 0, 0, 0.0f, 100.0f / 127.0f);
        printf ("  [%2d] %+.6f\n", i, s);
    }

    // Also print MAME tables for reference
    printf ("\n=== MAME pitch table [62] ===\n");
    const auto& t = tables();
    printf ("  pitch[62] = %u (0x%08x)\n", t.pitch[62], t.pitch[62]);
    printf ("  Expected step for 442 Hz at 40kHz: (1<<20) * 442 * 2048 / 40000 = %u\n",
            (unsigned) ((1 << 20) * 442.0 * 2048.0 / 40000.0));

    printf ("\n=== MAME volume table ===\n");
    printf ("  volume[0] = %u\n", t.volume[0]);
    printf ("  volume[100] = %u\n", t.volume[100]);
    printf ("  volume[511] = %u\n", t.volume[511]);

    return 0;
}
