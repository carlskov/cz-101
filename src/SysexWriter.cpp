#include "SysexWriter.h"

#include "dsp/Lfo.h"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace cz101
{

namespace
{
constexpr std::array<uint8_t, 7> syxHeader = { 0xF0, 0x44, 0x00, 0x00, 0x70, 0x20, 0x60 };

// Key follow second-byte lookup tables (from sysex format doc).
constexpr uint8_t dcaKeyFollowTable[] = { 0x00, 0x08, 0x11, 0x1A, 0x24, 0x2F, 0x3A, 0x45, 0x52, 0x5F };
constexpr uint8_t dcwKeyFollowTable[] = { 0x00, 0x1F, 0x2C, 0x39, 0x46, 0x53, 0x60, 0x6E, 0x92, 0xFF };

// Reverse of detail::vibWaveFromByte.
uint8_t vibratoWaveToByte (int wave)
{
    switch (std::clamp (wave, 0, 3))
    {
        case 0: return 0x08;  // triangle
        case 1: return 0x02;  // square
        case 2: return 0x04;  // saw up
        case 3: return 0x20;  // saw down
        default: return 0x08;
    }
}
} // namespace

int SysexWriter::encodeRate (char kind, int rate)
{
    const int r = std::clamp (rate, 0, 99);

    switch (kind)
    {
        case 'a':   // DCA: byte = 119 * rate / 99 (rate=0→0, rate=99→119)
            return r == 0 ? 0 : std::min (119, r * 119 / 99);

        case 'w':   // DCW: byte = 119 * rate / 99 + 8 (rate=0→8, rate=99→127)
            return std::min (127, r * 119 / 99 + 8);

        default:    // DCO: byte = 127 * rate / 99 (rate=0→0, rate=99→127)
            return r == 0 ? 0 : std::min (127, r * 127 / 99);
    }
}

int SysexWriter::encodeLevel (char kind, int level)
{
    const int l = std::clamp (level, 0, 99);

    switch (kind)
    {
        case 'a':   // DCA: firmware ui_env_convert_level_from_0_99_range_2d8e —
                    // stored = UI+28 (UI 0 -> 0, UI 1-99 -> 29-127)
            return l == 0 ? 0 : std::min (127, l + 28);

        case 'w':   // DCW: stored = floor(UI * 127 / 99) (firmware _2de0)
            return std::min (127, l * 127 / 99);

        default:    // DCO: level 0-63 → byte 0-63, level 64-99 → byte 68-103
            return l <= 63 ? l : std::min (127, l + 4);
    }
}

void SysexWriter::encodeEnvelope (std::array<uint8_t, 128>& data, int baseOffset,
                                  char kind, const Patch::Envelope8Data& env)
{
    const int endStep = std::clamp (env.endStep, 0, 7);
    data[(size_t) baseOffset] = (uint8_t) (endStep & 0x0F);

    for (int i = 0; i < 8; ++i)
    {
        const int rate = env.steps[i].rate;
        const int level = env.steps[i].level;

        // Direction flag comes straight from the patch data (rate byte bit 7);
        // the parser preserves it per step.
        const bool directionDown = env.steps[i].directionDown;
        const bool sustain = (i == env.sustainStep);

        int rateByte = encodeRate (kind, rate);
        int levelByte = encodeLevel (kind, level);

        if (directionDown)
            rateByte |= 0x80;
        if (sustain)
            levelByte |= 0x80;

        data[(size_t) (baseOffset + 1 + 2 * i)] = (uint8_t) rateByte;
        data[(size_t) (baseOffset + 2 + 2 * i)] = (uint8_t) levelByte;
    }
}

void SysexWriter::encodeWaveform (std::array<uint8_t, 128>& data, int offset,
                                  const Patch::Line& line, int modulation)
{
    // Identity mapping: the plugin wave index IS the hardware patch code
    // (the firmware writes the waveform word to the chip untranslated).
    // byte14: bits 7-5 = wave1 code, bits 4-2 = wave2 code, bit 1 = wave2
    // present, bit 0 = window bit 2.
    // byte15: bits 7-6 = window bits 1-0, bits 5-2 = modulation
    // (ring 0x20, pitch-mod 0x10, noise 0x08, mute 0x04).
    const int wave1 = std::clamp (line.wave, 0, 7);
    const int wave2 = std::clamp (line.wave2, 0, 7);
    const int window = std::clamp (line.window, 0, 7);

    uint8_t b14 = (uint8_t) ((wave1 << 5) | ((window >> 2) & 0x01));
    if (line.wave2Present)
        b14 |= (uint8_t) ((wave2 << 2) | 0x02);

    const uint8_t b15 = (uint8_t) (((window & 0x03) << 6) | (modulation & 0x3C));

    data[(size_t) offset] = b14;
    data[(size_t) (offset + 1)] = b15;
}

std::vector<uint8_t> SysexWriter::nibbleEncode (const std::array<uint8_t, 128>& raw)
{
    std::vector<uint8_t> result;
    result.reserve (264);

    for (uint8_t b : syxHeader)
        result.push_back (b);

    for (uint8_t byte : raw)
    {
        result.push_back (byte & 0x0F);         // low nibble first
        result.push_back ((byte >> 4) & 0x0F);  // high nibble second
    }

    result.push_back (0xF7);
    return result;
}

std::vector<uint8_t> SysexWriter::patchToSysex (const Patch& patch)
{
    std::array<uint8_t, 128> data {};

    // ---- PFLAG: line select (bits 0-1) + octave (bits 2-3) ----
    // LS: 00=1, 01=2, 10=1+1', 11=1+2'
    // OCTV: 00=0, 01=+1, 10=-1
    const int ls = std::clamp (patch.lineSelect, 0, 3);
    int octv = 0;
    if (patch.octaveRange == 1)       octv = 1;   // +1
    else if (patch.octaveRange == -1)  octv = 2;   // -1
    data[0] = (uint8_t) (ls | (octv << 2));

    // ---- Detune ----
    // Hardware (voice_update_tuning_offset_752a): signed semitones =
    // (byte3 & 0x7F) + byte2/256, sign from byte 1 bit 0. Byte 3 is
    // octave*12+note (UI: OCT 0-3, NOTE 0-11); byte 2 is the fine fraction,
    // written by the hardware UI as fine_value << 2 (so a multiple of 4;
    // the serialized fine_value skips 16/32/48).
    // Our patch stores coarse integer semitones + a fine knob (+/- ~1 st).
    const int coarse = std::clamp (patch.detuneCoarse, -127, 127);
    const double fineSemis = patch.detuneFineExact ? (double) patch.detuneFineSemis
                             : ((double) std::clamp (patch.detune, 0, 99) - 50.0) / 50.0;
    const double totalSemis = (double) coarse + fineSemis;
    const bool negative = totalSemis < 0.0;
    const double absTotal = std::abs (totalSemis);
    const int notes = std::min (127, (int) std::floor (absTotal));
    const double fineFrac = absTotal - (double) notes;

    data[1] = (uint8_t) (negative ? 0x01 : 0x00);
    data[3] = (uint8_t) notes;

    // Fine byte: multiple of 4, serialized value skipping 16/32/48.
    int fineSer = (int) std::lround (fineFrac * 64.0);   // 0..64
    if (fineSer == 16) fineSer = 15;
    else if (fineSer == 32) fineSer = 31;
    else if (fineSer == 48) fineSer = 47;
    else if (fineSer > 63) fineSer = 63;
    data[2] = (uint8_t) (fineSer << 2);

    // ---- Vibrato ----
    // Each parameter is a 3-byte group: UI value byte (0-99) followed by the
    // little-endian internal word the firmware derives from it
    // (vibrato_value_to_exponential_word_2ced; see Lfo::expWord).
    data[4] = vibratoWaveToByte (patch.vibratoWave);

    const int delayUI = std::clamp (patch.vibratoDelay, 0, 99);
    const int rateUI = std::clamp (patch.vibratoRate, 0, 99);
    const int depthUI = std::clamp (patch.vibrato, 0, 99);
    const int delayWord = Lfo::delayWordForUI (delayUI);
    const int rateWord = Lfo::rateWordForUI (rateUI);
    const int depthWord = Lfo::depthWordForUI (depthUI);

    data[5] = (uint8_t) delayUI;
    data[6] = (uint8_t) (delayWord & 0xFF);
    data[7] = (uint8_t) (delayWord >> 8);
    data[8] = (uint8_t) rateUI;
    data[9] = (uint8_t) (rateWord & 0xFF);
    data[10] = (uint8_t) (rateWord >> 8);
    data[11] = (uint8_t) depthUI;
    data[12] = (uint8_t) (depthWord & 0xFF);
    data[13] = (uint8_t) (depthWord >> 8);

    // ---- Line 1 ----
    {
        const int base = 0;
        int modulation = 0;
        if (patch.modLevel > 0) modulation = 0x20;       // ring
        else if (patch.noiseLevel > 0) modulation = 0x08; // noise

        encodeWaveform (data, 14 + base, patch.line1, modulation);

        // Key follow: first byte = value, second byte = table lookup
        const int dcaKF = std::clamp (patch.dcaKeyFollow, 0, 9);
        const int dcwKF = std::clamp (patch.dcwKeyFollow, 0, 9);
        data[16 + base] = (uint8_t) dcaKF;
        data[17 + base] = dcaKeyFollowTable[dcaKF];
        data[18 + base] = (uint8_t) dcwKF;
        data[19 + base] = dcwKeyFollowTable[dcwKF];

        // Envelopes
        encodeEnvelope (data, 20 + base, 'a', patch.dcaEnv8);
        encodeEnvelope (data, 37 + base, 'w', patch.dcwEnv8);
        encodeEnvelope (data, 54 + base, 'o', patch.dcoEnv8);
    }

    // ---- Line 2 (offset +57) ----
    {
        const int base = 57;
        encodeWaveform (data, 14 + base, patch.line2, 0);

        // Line 2 shares key follow with line 1 in the plugin model.
        const int dcaKF = std::clamp (patch.dcaKeyFollow, 0, 9);
        const int dcwKF = std::clamp (patch.dcwKeyFollow, 0, 9);
        data[16 + base] = (uint8_t) dcaKF;
        data[17 + base] = dcaKeyFollowTable[dcaKF];
        data[18 + base] = (uint8_t) dcwKF;
        data[19 + base] = dcwKeyFollowTable[dcwKF];

        encodeEnvelope (data, 20 + base, 'a', patch.dcaEnv8Line2);
        encodeEnvelope (data, 37 + base, 'w', patch.dcwEnv8Line2);
        encodeEnvelope (data, 54 + base, 'o', patch.dcoEnv8Line2);
    }

    return nibbleEncode (data);
}

bool SysexWriter::saveFile (const std::string& path, const Patch& patch)
{
    const auto sysex = patchToSysex (patch);
    if (sysex.empty())
        return false;

    std::ofstream file (path, std::ios::binary);
    if (! file)
        return false;

    file.write (reinterpret_cast<const char*> (sysex.data()), (std::streamsize) sysex.size());
    return file.good();
}

} // namespace cz101
