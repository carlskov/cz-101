#include "SysexParser.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace cz101
{

namespace detail
{
// Vibrato wave byte -> Lfo::Shape (0 triangle, 1 square, 2 saw up, 3 saw down).
// Hardware bytes: 0x08 triangle, 0x02 square, 0x04 saw up, 0x20 saw down.
constexpr int vibWaveFromByte (uint8_t b) noexcept
{
    switch (b)
    {
        case 0x08: return 0;  // triangle
        case 0x02: return 1;  // square
        case 0x04: return 2;  // saw up
        case 0x20: return 3;  // saw down
        default:   return 0;
    }
}

// Wave code (bits 7-5 of byte14) -> waveform index (0-7).
// The firmware writes the patch waveform word to the uPD933 untranslated
// (voice_upd933_update_waveform_7454), so the patch code IS the chip's
// transfer-function case number: 0 saw, 1 square, 2 pulse, 3 silent
// (undocumented), 4 double sine, 5 saw/pulse, 6 resonance, 7 double pulse.
// (The old mapping confused the UI wave number minus one with the chip code.)
constexpr int waveFromCode (int code, int resoVariant) noexcept
{
    return code & 7;
}
} // namespace detail

std::array<uint8_t, 128> SysexParser::decodeNibbles (const uint8_t* raw, size_t size)
{
    std::array<uint8_t, 128> result {};

    if (size < 264 || raw[0] != 0xF0 || raw[size - 1] != 0xF7)
        return result;

    // 7-byte header, then 256 nibbles (low nibble first), then F7
    const uint8_t* body = raw + 7;

    for (size_t i = 0; i < 128; ++i)
    {
        const uint8_t lo = body[i * 2] & 0x0F;
        const uint8_t hi = body[i * 2 + 1] & 0x0F;
        result[i] = static_cast<uint8_t> (lo | (hi << 4));
    }

    return result;
}

int SysexParser::decodeRate (char kind, int byte)
{
    const int b = byte & 0x7F;

    switch (kind)
    {
        case 'a':  // DCA: r = 99*byte/119 + 1 (byte=0→0, byte=0x7F→99)
            if (b == 0) return 0;
            if (b == 0x7F) return 99;
            return std::min (99, (99 * b / 119) + 1);

        case 'w':  // DCW: r = 99*(byte-8)/119 + 1 (byte<=8→0, byte>=127→99)
            if (b <= 8) return 0;
            return std::min (99, (99 * (b - 8) / 119) + 1);

        default:   // DCO: r = 99*byte/127 + 1 (byte=0→0, byte=0x7F→99)
            if (b == 0) return 0;
            if (b == 0x7F) return 99;
            return std::min (99, (99 * b / 127) + 1);
    }
}

int SysexParser::decodeLevel (char kind, int byte)
{
    const int b = byte & 0x7F;

    switch (kind)
    {
        case 'a':  // DCA: firmware ui_env_convert_level_to_0_99_range_2dcc —
                   // stored = UI+28 (UI 0 -> 0, UI 1-99 -> 29-127); reverse: UI = stored-28.
            // (The youngmonkey sysex doc's linear 99*b/127+1 formula is WRONG for DCA.)
            if (b == 0) return 0;
            return std::clamp (b - 28, 0, 99);

        case 'w':  // DCW: stored = UI*127/99; reverse UI = stored==0?0 : stored==127?99
                   //          : floor(stored*99/127)+1 (firmware _2df0)
            if (b == 0) return 0;
            if (b == 0x7F) return 99;
            return std::min (99, (99 * b / 127) + 1);

        default:   // DCO: stored = UI<64 ? UI : UI+4; reverse UI = stored<64?stored:stored-4
            return b <= 63 ? b : b - 4;
    }
}

SysexParser::Envelope SysexParser::decodeEnvelope (
    const std::array<uint8_t, 128>& data, int baseOffset, char kind)
{
    Envelope env;
    env.end = std::min (7, data[static_cast<size_t> (baseOffset)] & 0x0F);

    for (int i = 0; i < 8; ++i)
    {
        const int rateByte = data[static_cast<size_t> (baseOffset + 1 + 2 * i)];
        const int levelByte = data[static_cast<size_t> (baseOffset + 2 + 2 * i)];

        auto& step = env.steps[static_cast<size_t> (i)];
        step.rate = decodeRate (kind, rateByte);
        step.level = decodeLevel (kind, levelByte);
        step.directionDown = (rateByte & 0x80) != 0;
        step.sustain = (levelByte & 0x80) != 0;

        if (step.sustain && i <= env.end && env.sustain < 0)
            env.sustain = i;
    }

    return env;
}

void SysexParser::decodeWaveform (const std::array<uint8_t, 128>& data, int line, LineData& out)
{
    const int offset = 14 + 57 * line;
    const uint8_t b14 = data[static_cast<size_t> (offset)];
    const uint8_t b15 = data[static_cast<size_t> (offset + 1)];

    const int firstCode = (b14 >> 5) & 0x07;
    const int secondCode = (b14 >> 2) & 0x07;

    // Patch code -> chip transfer-function case is the identity mapping
    // (the firmware writes the waveform word to the chip untranslated).
    out.wave1 = firstCode;
    out.wave2Present = (b14 & 0x02) != 0;
    out.wave2 = out.wave2Present ? secondCode : firstCode;

    // Window function: chip value bit 8 = byte14 bit 0, bits 7-6 = byte15
    // bits 7-6. window = ((b14 & 1) << 2) | (b15 >> 6).
    out.window = ((b14 & 0x01) << 2) | ((b15 >> 6) & 0x03);

    // Modulation bits (byte15 bits 5-2): ring 0x20, pitch-mod 0x10,
    // noise source 0x08, mute 0x04. The firmware merges these from the
    // line-pair voice's patch; we keep the raw bits for now.
    out.modulation = b15 & 0x3C;
}

int SysexParser::decodeKeyFollow (const std::array<uint8_t, 128>& data, int offset)
{
    return std::min (9, data[static_cast<size_t> (offset)] & 0x0F);
}

bool SysexParser::parse (const uint8_t* raw, size_t size, PresetData& out)
{
    if (size != 264 || raw[0] != 0xF0 || raw[size - 1] != 0xF7)
        return false;

    const auto data = decodeNibbles (raw, size);

    // PFLAG
    out.lineSelect = data[0] & 3;
    out.octave = (data[0] >> 2) & 3;

    // Detune
    // FINE uses a non-linear encoding: byte high nibble selects range
    // (0: 0-15, 1: 16-30, 2: 31-45, 3: 46-60), low nibble is offset.
    // Formula: FINE = (byte >> 4) * 15 + (byte & 0x0F)
    out.detunePolarity = data[1] & 1;
    out.detuneFineByte = data[2];
    out.detuneNotesByte = data[3] & 0x7F;   // hardware masks bit 7 of the word's high byte
    out.detuneFine = (data[2] >> 4) * 15 + (data[2] & 0x0F);
    out.detuneOctave = std::min (3, data[3] / 12);
    out.detuneNote = std::min (11, data[3] % 12);

    // Vibrato
    out.vibratoWave = detail::vibWaveFromByte (data[4]);
    // Delay/rate/depth use 3-byte table encodings — simplified approximation
    out.vibratoDelay = std::min (99, static_cast<int> (data[5]));
    out.vibratoRate = std::min (99, static_cast<int> (data[8]));
    out.vibratoDepth = std::min (99, static_cast<int> (data[11]));

    // Both lines
    for (int line = 0; line < 2; ++line)
    {
        auto& ld = out.lines[line];
        const int base = 57 * line;

        decodeWaveform (data, line, ld);
        ld.dcaKeyFollow = decodeKeyFollow (data, 16 + base);
        ld.dcaKeyFollowScale = data[static_cast<size_t> (17 + base)];
        ld.dcwKeyFollow = decodeKeyFollow (data, 18 + base);
        ld.dcwKeyFollowScale = data[static_cast<size_t> (19 + base)];
        ld.dca = decodeEnvelope (data, 20 + base, 'a');
        ld.dcw = decodeEnvelope (data, 37 + base, 'w');
        ld.dco = decodeEnvelope (data, 54 + base, 'o');
    }

    return true;
}

void SysexParser::approxEnvelopeToADSR (const Envelope& env, int& attack, int& decay,
                                         int& sustain, int& release)
{
    // 8-step hardware envelope -> ADSR approximation.
    //
    // Hardware model: each step has a rate (speed) and target level.
    // The envelope moves from step to step until reaching `end`.
    // Sustain point (if any) holds until note-off, then continues to `end`.
    //
    // ADSR approximation:
    //   Attack  = rate of step 0 (time to reach first level)
    //   Decay   = rate of step 1 (or the step after attack)
    //   Sustain = level at the sustain point (or end step if no sustain)
    //   Release = rate of the final step

    const int end = std::clamp (env.end, 0, 7);

    // Attack: rate of first step
    attack = env.steps[0].rate;

    // Decay: rate of second step (or first if only one step)
    decay = end >= 1 ? env.steps[1].rate : env.steps[0].rate;

    // Sustain: level at sustain point, or level at end step
    if (env.sustain >= 0 && env.sustain <= end)
        sustain = env.steps[static_cast<size_t> (env.sustain)].level;
    else
        sustain = env.steps[static_cast<size_t> (end)].level;

    // Release: rate of the last active step
    release = env.steps[static_cast<size_t> (end)].rate;

    // If the last step goes down to 0, use its rate for release
    // (this is the typical release behavior)
    if (env.steps[static_cast<size_t> (end)].level == 0 && end > 0)
        release = env.steps[static_cast<size_t> (end)].rate;
}

bool SysexParser::parseToPatch (const uint8_t* raw, size_t size, Patch& out)
{
    PresetData preset;

    if (! parse (raw, size, preset))
        return false;

    // Use uPD933 mode for authentic waveform reproduction
    out.useUpd933 = true;

    // Enable 8-stage hardware envelopes — this is the native CZ-101 format.
    out.use8StageEnvelopes = true;

    // PFLAG: line select (bits 0-1) + octave range (bits 2-3)
    // LS: 00=1, 01=2, 10=1+1', 11=1+2'
    // OCTV: 00=0, 01=+1, 10=-1
    out.lineSelect = preset.lineSelect;
    switch (preset.octave)
    {
        case 1:  out.octaveRange = 1;  break;   // +1
        case 2:  out.octaveRange = -1; break;   // -1
        default: out.octaveRange = 0;  break;   // 0
    }

    // Helper: copy parsed 8-step envelope data into Patch::Envelope8Data.
    const auto copyEnv8 = [] (const Envelope& src, Patch::Envelope8Data& dst, int kfScale, int kind)
    {
        for (int i = 0; i < 8; ++i)
        {
            dst.steps[i].rate  = src.steps[static_cast<size_t> (i)].rate;
            dst.steps[i].level = src.steps[static_cast<size_t> (i)].level;
            dst.steps[i].directionDown = src.steps[static_cast<size_t> (i)].directionDown;
        }
        dst.endStep = std::clamp (src.end, 0, 7);
        dst.sustainStep = (src.sustain >= 0 && src.sustain <= dst.endStep)
                          ? src.sustain : -1;
        dst.keyFollowScale = kfScale;
        dst.kind = kind;
        dst.enabled = true;
    };

    // Line 1 — always load both lines' data. The Voice handles muting
    // via the lineSelect parameter (hardware-faithful).
    {
        const auto& ld = preset.lines[0];
        out.line1.wave = std::clamp (ld.wave1, 0, 7);
        out.line1.wave2 = std::clamp (ld.wave2, 0, 7);
        out.line1.wave2Present = ld.wave2Present;
        out.line1.level = 99;
        out.line1.window = std::clamp (ld.window, 0, 7);

        // Fill 8-stage envelope data (native hardware format).
        copyEnv8 (ld.dca, out.dcaEnv8, ld.dcaKeyFollowScale, 0);
        copyEnv8 (ld.dcw, out.dcwEnv8, ld.dcwKeyFollowScale, 1);
        copyEnv8 (ld.dco, out.dcoEnv8, 0, 2);

        // Also fill ADSR approximation as fallback (used when 8-stage is
        // disabled, e.g. after the user tweaks an ADSR control).
        approxEnvelopeToADSR (ld.dca, out.dcaAttack, out.dcaDecay,
                              out.dcaSustain, out.dcaRelease);
        out.dcaKeyFollow = ld.dcaKeyFollow;

        out.dcwValue = ld.dcw.steps[0].level;
        approxEnvelopeToADSR (ld.dcw, out.dcwAttack, out.dcwDecay,
                              out.dcwSustain, out.dcwRelease);
        out.dcwKeyFollow = ld.dcwKeyFollow;
        out.dcwEnd = ld.dcw.steps[static_cast<size_t> (ld.dcw.end)].level;

        // DCO pitch env fallback
        if (ld.dco.end > 0 && ld.dco.steps[0].level > 0)
        {
            out.pitchEnv = ld.dco.steps[0].rate;
            out.pitchEnvDir = ld.dco.steps[0].directionDown ? 0 : 1;
        }

        // Modulation (byte15 bits 5-2): ring 0x20, pitch-mod enable 0x10,
        // pitch-mod noise source 0x08, mute 0x04. The engine applies these
        // to the line-1 voice (verified empirically against MAME: all
        // factory presets carry the bits on line 1). modLevel/noiseLevel
        // mirror the bits for the UI knobs.
        out.line1Mod = ld.modulation & 0x3C;
        if ((ld.modulation & 0x20) != 0)  // ring
            out.modLevel = 99;
        else if ((ld.modulation & 0x18) != 0)  // noise
            out.noiseLevel = 99;
    }

    // Line 2 — always load. Voice handles muting via lineSelect.
    {
        const auto& ld = preset.lines[1];
        out.line2.wave = std::clamp (ld.wave1, 0, 7);
        out.line2.wave2 = std::clamp (ld.wave2, 0, 7);
        out.line2.wave2Present = ld.wave2Present;
        out.line2.level = 99;
        out.line2.window = std::clamp (ld.window, 0, 7);

        // Fill line 2's independent 8-stage envelope data.
        copyEnv8 (ld.dca, out.dcaEnv8Line2, ld.dcaKeyFollowScale, 0);
        copyEnv8 (ld.dcw, out.dcwEnv8Line2, ld.dcwKeyFollowScale, 1);
        copyEnv8 (ld.dco, out.dcoEnv8Line2, 0, 2);

        // Detune from hardware OCT/NOTE/FINE (voice_update_tuning_offset_752a):
        // the 16-bit word at patch bytes 2-3 (little-endian, bit 15 masked)
        // is 8.8 fixed-point semitones = (byte3 & 0x7F) + byte2/256, with the
        // polarity byte's bit 0 as sign. It applies to the even/line-2 voice
        // only, when the lines are paired. Byte 3 is octave*12 + note
        // (hardware UI: OCT 0-3, NOTE 0-11); byte 2 is the fine fraction
        // (hardware UI writes fine_value << 2).
        // Our knob covers the fine part (+/- ~1 semitone); the integer part
        // is kept exactly in detuneCoarse so presets like Synth Brass
        // (+12.125 st) or Electric Piano (+30 st) sound correct.
        const int sign = preset.detunePolarity ? -1 : 1;
        const int notes = preset.detuneNotesByte & 0x7F;
        out.detuneCoarse = sign * notes;
        const double fineSemis = sign * (double) preset.detuneFineByte / 256.0;
        out.detune = std::clamp ((int) std::lround (50.0 + fineSemis * 50.0), 0, 99);
        // Keep the exact fine value for rendering: the 0-99 knob quantizes
        // to ~2 cents, which audibly detunes loaded patches (beat-phase
        // drift against hardware within a held note).
        out.detuneFineSemis = (float) fineSemis;
        out.detuneFineExact = true;
    }

    // Vibrato (shared)
    out.vibrato = preset.vibratoDepth;
    out.vibratoRate = preset.vibratoRate;
    out.vibratoDelay = preset.vibratoDelay;
    out.vibratoWave = preset.vibratoWave;

    return true;
}

bool SysexParser::loadFile (const std::string& path, Patch& out)
{
    std::ifstream file (path, std::ios::binary);

    if (! file)
        return false;

    std::vector<uint8_t> buffer (std::istreambuf_iterator<char> (file), {});

    if (buffer.size() != 264)
        return false;

    return parseToPatch (buffer.data(), buffer.size(), out);
}

const char* SysexParser::factoryPresetName (int index)
{
    // ROM factory preset names from the CZ-101 operation manual.
    // These are the read-only PRESET sounds (program 00-0F), extracted
    // from preset_patch_rom.bin in ajxs/casio_cz101_rom_disassembly.
    static const char* names[] = {
        "Brass Ens 1",       // 1
        "Trumpet",           // 2
        "Fantastic Piano",   // 3
        "String Ens 1",      // 4
        "Elec. Piano",       // 5
        "Elec. Organ",       // 6
        "Fantastic Sound",   // 7
        "Synth. Bass",       // 8
        "Brass Ens 2",       // 9
        "Vibraphone",        // 10
        "Crispy Xylophone",  // 11
        "Synth. Strings",    // 12
        "Funky Clavi.",      // 13
        "Carillon",          // 14
        "Fantastic Sound 2", // 15
        "Steel Drum",        // 16
    };

    if (index >= 0 && index < 16)
        return names[index];

    return "Unknown";
}

} // namespace cz101
