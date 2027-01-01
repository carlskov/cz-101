// Render all 16 ROM factory presets through the current engine for MAME comparison.
//
// Usage: cz101_mame_render <out-dir> [hold_seconds] [rom_path]
//
// Defaults: hold_seconds = 1.5, rom_path =
// docs/reference/sysex/rom-factory/preset_patch_rom.bin (relative to cwd).
// Output: our_p0.wav ... our_p15.wav, mono 16-bit PCM at 40 kHz.

#include "dsp/SynthEngine.h"
#include "SysexParser.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 40000.0;
constexpr int presetCount = 16;
constexpr int patchSize = 128;
constexpr const char* defaultRomPath =
    "docs/reference/sysex/rom-factory/preset_patch_rom.bin";

std::vector<uint8_t> rawToSysex (const uint8_t* raw)
{
    std::vector<uint8_t> out = { 0xF0, 0x44, 0x00, 0x00, 0x70, 0x20, 0x60 };
    out.reserve (264);

    for (int i = 0; i < patchSize; ++i)
    {
        out.push_back (raw[i] & 0x0F);
        out.push_back ((raw[i] >> 4) & 0x0F);
    }

    out.push_back (0xF7);
    return out;
}

bool readRom (const std::string& path, std::array<uint8_t, presetCount * patchSize>& rom)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size (path, ec);

    if (ec || size != rom.size())
    {
        std::fprintf (stderr, "ROM must be exactly %zu bytes: %s\n", rom.size(), path.c_str());
        return false;
    }

    std::ifstream input (path, std::ios::binary);
    input.read (reinterpret_cast<char*> (rom.data()),
                static_cast<std::streamsize> (rom.size()));

    if (input.gcount() != static_cast<std::streamsize> (rom.size()))
    {
        std::fprintf (stderr, "Could not read ROM: %s\n", path.c_str());
        return false;
    }

    return true;
}

bool writeWav (const std::filesystem::path& path, const std::vector<float>& samples)
{
    FILE* f = std::fopen (path.string().c_str(), "wb");

    if (f == nullptr)
    {
        std::fprintf (stderr, "Could not open output: %s\n", path.string().c_str());
        return false;
    }

    const auto frames = static_cast<uint32_t> (samples.size());
    const auto w32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    const auto w16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const auto wtag = [f] (const char* tag) { std::fwrite (tag, 1, 4, f); };

    wtag ("RIFF"); w32 (36 + frames * 2); wtag ("WAVE");
    wtag ("fmt "); w32 (16); w16 (1); w16 (1);
    w32 (static_cast<uint32_t> (sampleRate));
    w32 (static_cast<uint32_t> (sampleRate) * 2); w16 (2); w16 (16);
    wtag ("data"); w32 (frames * 2);

    for (const float sample : samples)
    {
        const auto pcm = static_cast<int16_t> (
            std::clamp (sample, -1.0f, 1.0f) * 32767.0f);
        std::fwrite (&pcm, 2, 1, f);
    }

    const bool ok = std::ferror (f) == 0;
    std::fclose (f);

    if (! ok)
        std::fprintf (stderr, "Could not write output: %s\n", path.string().c_str());

    return ok;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2 || argc > 4)
    {
        std::fprintf (stderr,
                      "usage: %s <out-dir> [hold_seconds] [rom_path]\n", argv[0]);
        return 2;
    }

    char* end = nullptr;
    const double holdSec = argc > 2 ? std::strtod (argv[2], &end) : 1.5;

    if (argc > 2 && (end == argv[2] || *end != '\0'
                     || ! std::isfinite (holdSec) || holdSec <= 0.0))
    {
        std::fprintf (stderr, "hold_seconds must be a positive number\n");
        return 2;
    }

    const std::filesystem::path outDir = argv[1];
    const std::string romPath = argc > 3 ? argv[3] : defaultRomPath;
    std::array<uint8_t, presetCount * patchSize> rom {};

    if (! readRom (romPath, rom))
        return 1;

    std::error_code ec;
    std::filesystem::create_directories (outDir, ec);

    if (ec)
    {
        std::fprintf (stderr, "Could not create output directory: %s\n",
                      outDir.string().c_str());
        return 1;
    }

    const int releaseSample = static_cast<int> (std::ceil (holdSec * sampleRate));
    const int total = static_cast<int> ((holdSec + 1.5) * sampleRate);

    for (int preset = 0; preset < presetCount; ++preset)
    {
        const auto syx = rawToSysex (rom.data() + preset * patchSize);
        cz101::Patch patch;

        if (! cz101::SysexParser::parseToPatch (syx.data(), syx.size(), patch))
        {
            std::fprintf (stderr, "Could not parse preset %d\n", preset);
            return 1;
        }

        cz101::SynthEngine engine;
        engine.prepare (sampleRate);
        engine.setPatch (patch);
        engine.setMasterLevel (1.0f);
        engine.setChorusAmount (0.0f);
        engine.setRawMode (true);

        std::vector<float> out (static_cast<size_t> (total));
        engine.noteOn (60, 1.0f); // C4; the CZ-101 has no velocity sensing.

        for (int sample = 0; sample < total; ++sample)
        {
            if (sample == releaseSample)
                engine.noteOff (60);

            float left = 0.0f, right = 0.0f;
            engine.renderSample (left, right);
            out[static_cast<size_t> (sample)] = left;
        }

        const auto path = outDir / ("our_p" + std::to_string (preset) + ".wav");

        if (! writeWav (path, out))
            return 1;

        float peak = 0.0f;
        for (const float sample : out)
            peak = std::max (peak, std::abs (sample));

        std::printf ("preset %2d -> %s (peak=%.3f, %.2fs @ %.0f Hz)\n",
                     preset, path.string().c_str(), peak,
                     static_cast<double> (total) / sampleRate, sampleRate);
    }

    return 0;
}
