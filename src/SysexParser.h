#pragma once

#include "dsp/Patch.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cz101
{
/** Parser for Casio CZ-101 sysex patch files (.syx).

    File format (264 bytes):
      - 7-byte header:  F0 44 00 00 70 20 60
      - 256 nibbles:    128 bytes of patch data, low nibble first
      - 1-byte footer:  F7

    Patch data layout (128 bytes after nibble decoding):
      [0]    PFLAG: line select (bits 0-1), octave (bits 2-3)
      [1]    detune polarity (bit 0)
      [2]    detune fine (bits 2-7)
      [3]    detune octave*12 + note
      [4]    vibrato wave (0x08=tri, 0x04=sawUp, 0x20=sawDown, 0x02=sqr)
      [5-7]  vibrato delay (3-byte table encoding)
      [8-10] vibrato rate (3-byte table encoding)
      [11-13] vibrato depth (3-byte table encoding)
      [14-15] DCO1 waveform + modulation
      [16-17] DCA1 key follow
      [18-19] DCW1 key follow
      [20]    DCA1 envelope end step (low nibble)
      [21-36] DCA1 envelope (8 steps x 2 bytes: rate, level)
      [37]    DCW1 envelope end step
      [38-53] DCW1 envelope
      [54]    DCO1 envelope end step
      [55-70] DCO1 envelope
      [71-127] Line 2: same layout as lines 1 (offset +57)

    Reference: CiZ-synth/Source/CzTone.h, docs/reference/sysex-format/sysex.md
*/
class SysexParser
{
public:
    struct EnvelopeStep
    {
        int rate = 0;       // 0-99
        int level = 0;      // 0-99
        bool directionDown = false;
        bool sustain = false;
    };

    struct Envelope
    {
        int end = 0;        // last active step, 0-7
        int sustain = -1;   // sustain step index, or -1
        std::array<EnvelopeStep, 8> steps {};
    };

    struct LineData
    {
        int wave1 = 0;          // 0-7: chip transfer-function case (identity with patch code)
        int wave2 = 0;          // second waveform (if present)
        bool wave2Present = false;
        int window = 0;         // 0-7 window function
        int modulation = 0;     // raw modulation bits (byte15 bits 5-2)
        int dcaKeyFollow = 0;   // 0-9
        int dcaKeyFollowScale = 0; // raw patch scale byte (hardware KF offset math)
        int dcwKeyFollow = 0;   // 0-9
        int dcwKeyFollowScale = 0; // raw patch scale byte
        Envelope dca;
        Envelope dcw;
        Envelope dco;
    };

    struct PresetData
    {
        int lineSelect = 0;     // 0=1, 1=2, 2=1+1', 3=1+2'
        int octave = 0;         // 0=0, 1=+1, 2=-1
        int detunePolarity = 0; // 0=+, 1=-
        int detuneFine = 0;     // 0-60 (UI linear value)
        int detuneFineByte = 0; // raw serialized fine byte (hardware 8.8 fraction)
        int detuneNotesByte = 0; // raw notes byte (octave*12+note, bit 7 masked)
        int detuneOctave = 0;   // 0-3
        int detuneNote = 0;     // 0-11
        int vibratoWave = 1;    // 1-4
        int vibratoDelay = 0;   // 0-99 (approximated from table)
        int vibratoRate = 50;   // 0-99 (approximated from table)
        int vibratoDepth = 0;   // 0-99 (approximated from table)
        LineData lines[2];
    };

    /** Parse a 264-byte sysex file into PresetData.
        Returns false if the file is invalid. */
    static bool parse (const uint8_t* data, size_t size, PresetData& out);

    /** Parse a sysex file and map to our Patch struct.
        Makes intelligent approximations for parameters that don't map directly
        (8-step envelopes -> ADSR, dual waveforms -> single, etc.). */
    static bool parseToPatch (const uint8_t* data, size_t size, Patch& out);

    /** Load and parse a .syx file from disk. */
    static bool loadFile (const std::string& path, Patch& out);

    /** Get the factory preset names (from the operation manual). */
    static const char* factoryPresetName (int index);

private:
    static std::array<uint8_t, 128> decodeNibbles (const uint8_t* raw, size_t size);
    static Envelope decodeEnvelope (const std::array<uint8_t, 128>& data, int baseOffset, char kind);
    static int decodeRate (char kind, int byte);   // 'a'=DCA, 'w'=DCW, 'o'=DCO
    static int decodeLevel (char kind, int byte);  // 'a'=DCA, 'w'=DCW, 'o'=DCO
    static void decodeWaveform (const std::array<uint8_t, 128>& data, int line, LineData& out);
    static int decodeKeyFollow (const std::array<uint8_t, 128>& data, int offset);
    static void approxEnvelopeToADSR (const Envelope& env, int& attack, int& decay,
                                       int& sustain, int& release);
};

} // namespace cz101
