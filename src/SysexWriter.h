#pragma once

#include "dsp/Patch.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cz101
{
/** Writer for Casio CZ-101 sysex patch files (.syx).

    Converts a Patch struct to the 264-byte sysex format that the
    SysexParser can read back. Focuses on round-trip consistency:
    save → load produces an equivalent patch.

    File format (264 bytes):
      - 7-byte header:  F0 44 00 00 70 20 60
      - 256 nibbles:    128 bytes of patch data, low nibble first
      - 1-byte footer:  F7

    Limitation: vibrato delay/rate/depth use simplified single-byte
    encoding (the hardware uses complex 3-byte table lookups). The
    parser reads these back correctly but real hardware may not.
*/
class SysexWriter
{
public:
    /** Convert a Patch to 264-byte sysex format.
        Returns the sysex bytes, or empty vector on failure. */
    static std::vector<uint8_t> patchToSysex (const Patch& patch);

    /** Save a Patch to a .syx file.
        Returns true on success. */
    static bool saveFile (const std::string& path, const Patch& patch);

private:
    // Encode a single envelope's 8-stage data into the 128-byte patch buffer.
    static void encodeEnvelope (std::array<uint8_t, 128>& data, int baseOffset,
                                char kind, const Patch::Envelope8Data& env);

    // Reverse of SysexParser::decodeRate.
    static int encodeRate (char kind, int rate);

    // Reverse of SysexParser::decodeLevel.
    static int encodeLevel (char kind, int level);

    // Encode waveform byte pair for one line (identity code mapping).
    // modulation = raw byte15 bits 5-2 (ring 0x20, pitch-mod 0x10, noise 0x08, mute 0x04).
    static void encodeWaveform (std::array<uint8_t, 128>& data, int offset,
                                const Patch::Line& line, int modulation);

    // Nibble-encode 128 bytes of patch data into 256 sysex bytes.
    static std::vector<uint8_t> nibbleEncode (const std::array<uint8_t, 128>& raw);
};

} // namespace cz101
