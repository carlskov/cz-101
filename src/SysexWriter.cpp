#include "SysexWriter.h"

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

// Reverse of detail::waveFromCode: map plugin wave index (0-7) to hardware code.
// Returns the 3-bit code and sets resoVariant for resonance waves.
int waveToCode (int wave, int& resoVariant)
{
    resoVariant = 0;
    switch (std::clamp (wave, 0, 7))
    {
        case 0: return 0;  // SAW
        case 1: return 1;  // SQR
        case 2: return 2;  // PLS
        case 3: return 4;  // DBL
        case 4: return 5;  // S/P
        case 5: resoVariant = 1; return 6;  // RES1
        case 6: resoVariant = 2; return 6;  // RES2
        case 7: resoVariant = 3; return 6;  // RES3
        default: return 0;
    }
}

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
        case 'a':   // DCA: byte = 127 * level / 99 (level=0→0, level=99→127)
        case 'w':   // DCW: same formula as DCA
            return l == 0 ? 0 : std::min (127, l * 127 / 99);

        default:    // DCO: level 0-63 → byte 0-63, level 64-99 → byte 68-103
            return l <= 63 ? l : std::min (127, l + 4);
    }
}

void SysexWriter::encodeEnvelope (std::array<uint8_t, 128>& data, int baseOffset,
                                  char kind, const Patch::Envelope8Data& env)
{
    const int endStep = std::clamp (env.endStep, 0, 7);
    data[(size_t) baseOffset] = (uint8_t) (endStep & 0x0F);

    int prevLevel = 0;

    for (int i = 0; i < 8; ++i)
    {
        const int rate = env.steps[i].rate;
        const int level = env.steps[i].level;

        // Direction flag: set bit 7 of rate byte if level is decreasing.
        const bool directionDown = level < prevLevel;
        const bool sustain = (i == env.sustainStep);

        int rateByte = encodeRate (kind, rate);
        int levelByte = encodeLevel (kind, level);

        if (directionDown)
            rateByte |= 0x80;
        if (sustain)
            levelByte |= 0x80;

        data[(size_t) (baseOffset + 1 + 2 * i)] = (uint8_t) rateByte;
        data[(size_t) (baseOffset + 2 + 2 * i)] = (uint8_t) levelByte;

        prevLevel = level;
    }
}

void SysexWriter::encodeWaveform (std::array<uint8_t, 128>& data, int offset,
                                  int wave, int modulation)
{
    int resoVariant = 0;
    const int code = waveToCode (wave, resoVariant);

    // First byte: bits 7-5 = wave code, bit 1 = wave2 present (always 0 for plugin)
    uint8_t b14 = (uint8_t) ((code << 5) & 0xE0);

    // Second byte: bits 7-6 = reso variant, bits 5-3 = modulation
    uint8_t b15 = (uint8_t (((resoVariant & 0x03) << 6) | ((modulation & 0x07) << 3)));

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
    // Plugin detune is 0-99 (50=center), mapping to +/-100 cents.
    // Hardware FINE is 0-60 (0-100 cents) with non-linear byte encoding:
    //   FINE 0-15  -> byte 0x00-0x0F
    //   FINE 16-30 -> byte 0x11-0x1F
    //   FINE 31-45 -> byte 0x21-0x2F
    //   FINE 46-60 -> byte 0x31-0x3F
    const int detune = std::clamp (patch.detune, 0, 99);
    const int cents = (detune - 50) * 100 / 49;  // -100..+100 cents

    if (cents != 0)
    {
        const int fine = std::min (60, std::abs (cents) * 60 / 100);
        data[1] = (uint8_t) (cents < 0 ? 0x01 : 0x00);  // polarity

        // Encode FINE using the hardware's non-linear scheme.
        if (fine <= 15)       data[2] = (uint8_t) fine;
        else if (fine <= 30)  data[2] = (uint8_t) (0x10 | (fine - 15));
        else if (fine <= 45)  data[2] = (uint8_t) (0x20 | (fine - 30));
        else                  data[2] = (uint8_t) (0x30 | (fine - 45));
    }
    // data[3] = 0 (OCT=0, NOTE=0)

    // ---- Vibrato ----
    data[4] = vibratoWaveToByte (patch.vibratoWave);
    // Simplified: write value directly to first byte of each 3-byte group.
    // The parser reads these back correctly.
    data[5] = (uint8_t) std::clamp (patch.vibratoDelay, 0, 99);
    data[8] = (uint8_t) std::clamp (patch.vibratoRate, 0, 99);
    data[11] = (uint8_t) std::clamp (patch.vibrato, 0, 99);

    // ---- Line 1 ----
    {
        const int base = 0;
        int modulation = 0;
        if (patch.modLevel > 0) modulation = 4;       // ring
        else if (patch.noiseLevel > 0) modulation = 3; // noise

        encodeWaveform (data, 14 + base, patch.line1.wave, modulation);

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
        encodeWaveform (data, 14 + base, patch.line2.wave, 0);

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
