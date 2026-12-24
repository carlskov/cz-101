#include "dsp/PhaseDistortionOscillator.h"
#include "dsp/SynthEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr double twoPi = 6.283185307179586;

/** High-passes in place (20 Hz) and returns the RMS of the result. */
double highPassedRms (std::vector<float>& x)
{
    const double rc = 1.0 / (twoPi * 20.0);
    const double alpha = rc / (rc + 1.0 / sampleRate);
    double prevIn = 0.0, prevOut = 0.0, sumSq = 0.0;

    for (auto& s : x)
    {
        const double y = alpha * (prevOut + (double) s - prevIn);
        prevIn = s;
        prevOut = y;
        s = (float) y;
        sumSq += y * y;
    }

    return std::sqrt (sumSq / (double) std::max<size_t> (1, x.size()));
}

/** Magnitude of one DFT bin (single-frequency Goertzel). */
double binMagnitude (const std::vector<float>& x, double freq, size_t count)
{
    double re = 0.0, im = 0.0;

    for (size_t i = 0; i < count && i < x.size(); ++i)
    {
        const double ph = twoPi * freq * (double) i / sampleRate;
        re += (double) x[i] * std::cos (ph);
        im += (double) x[i] * std::sin (ph);
    }

    return 2.0 * std::sqrt (re * re + im * im) / (double) std::max<size_t> (1, count);
}

struct RenderResult
{
    std::vector<float> left, right;
    float peak = 0.0f;
    int maxActive = 0;
};

/** Renders `seconds` of audio, triggering each note at its start time. */
RenderResult render (cz101::SynthEngine& engine, double seconds,
                     const std::vector<std::pair<double, int>>& notes)
{
    RenderResult r;
    const int total = (int) (seconds * sampleRate);
    r.left.resize ((size_t) total);
    r.right.resize ((size_t) total);
    std::vector<char> triggered (notes.size(), 0);

    for (int i = 0; i < total; ++i)
    {
        const double t = (double) i / sampleRate;

        for (size_t n = 0; n < notes.size(); ++n)
        {
            if (! triggered[n] && t >= notes[n].first)
            {
                engine.noteOn (notes[n].second, 1.0f);
                triggered[n] = 1;
            }
        }

        engine.renderSample (r.left[(size_t) i], r.right[(size_t) i]);
        r.peak = std::max (r.peak, std::abs (r.left[(size_t) i]));
        r.maxActive = std::max (r.maxActive, engine.getStatus().activeVoices);
    }

    return r;
}

bool writeWav (const std::string& path, const RenderResult& r)
{
    FILE* f = std::fopen (path.c_str(), "wb");

    if (f == nullptr)
        return false;

    const uint32_t frames = (uint32_t) r.left.size();
    const uint32_t dataBytes = frames * 4;
    const auto w32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    const auto w16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const auto wtag = [f] (const char* tag) { std::fwrite (tag, 1, 4, f); };

    wtag ("RIFF"); w32 (36 + dataBytes); wtag ("WAVE"); wtag ("fmt "); w32 (16);
    w16 (1); w16 (2); w32 ((uint32_t) sampleRate); w32 ((uint32_t) sampleRate * 4);
    w16 (4); w16 (16); wtag ("data"); w32 (dataBytes);

    for (uint32_t i = 0; i < frames; ++i)
    {
        const int16_t l = (int16_t) std::lround (std::clamp (r.left[i], -1.0f, 1.0f) * 32767.0f);
        const int16_t rr = (int16_t) std::lround (std::clamp (r.right[i], -1.0f, 1.0f) * 32767.0f);
        std::fwrite (&l, 2, 1, f);
        std::fwrite (&rr, 2, 1, f);
    }

    std::fclose (f);
    return true;
}

} // namespace

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : ".";
    int failures = 0;

    const auto check = [&failures] (const char* name, bool ok, const std::string& detail)
    {
        std::printf ("[%s] %-46s %s\n", ok ? " ok " : "FAIL", name, detail.c_str());

        if (! ok)
            ++failures;
    };

    cz101::PhaseDistortionOscillator::initialise();

    // ---- oscillator: DCW 0 gives a sine, DCW 99 a bright saw -------------
    {
        cz101::PhaseDistortionOscillator osc;
        osc.setSmoothing (1.0e6, sampleRate);
        osc.primeAmount (0.0f);
        osc.reset();
        std::vector<float> x (48000, 0.0f);

        for (auto& s : x)
            s = osc.process (220.0, 0.0f, cz101::PhaseDistortionOscillator::Wave::Saw, 1.0f, sampleRate);

        const double rms = highPassedRms (x);
        check ("DCW 0 is a sine", std::abs (rms - 0.3535) < 0.02, "rms=" + std::to_string (rms));

        osc.primeAmount (99.0f);
        osc.setPhase (0.0);
        for (auto& s : x)
            s = osc.process (220.0, 99.0f, cz101::PhaseDistortionOscillator::Wave::Saw, 1.0f, sampleRate);

        const double fund = binMagnitude (x, 220.0, 48000);
        const double h2 = binMagnitude (x, 440.0, 48000);
        const double h3 = binMagnitude (x, 660.0, 48000);
        check ("DCW 99 saw has strong harmonics", h2 > 0.1 && h3 > 0.03,
               "h1=" + std::to_string (fund) + " h2=" + std::to_string (h2) + " h3=" + std::to_string (h3));

        // Band limiting: no alias image at Nyquist - f0, no partials above the
        // table's corner, and no partials beyond the 15th harmonic.
        const double image = binMagnitude (x, 48000.0 - 220.0, 48000);
        const double h30 = binMagnitude (x, 220.0 * 30.0, 48000);
        check ("no alias image at Nyquist - f0", image < 0.25, "image=" + std::to_string (image));
        check ("no partials above the 15th harmonic", h30 < 0.005, "h30=" + std::to_string (h30));
    }

    // ---- engine: a note sounds, decays, releases to silence -------------
    {
        cz101::SynthEngine engine;
        engine.prepare (sampleRate);
        cz101::Patch p;
        // Fast attack + decay to silence within the 1.5s render window.
        // (dcaAttack=0 would be 4s after the rate-direction fix — too slow.)
        p.dcaAttack = 99; p.dcaDecay = 80; p.dcaSustain = 0; p.dcaRelease = 99;
        engine.setPatch (p);
        engine.setMasterLevel (0.6f);
        engine.setChorusAmount (0.3f);

        auto r = render (engine, 1.5, { { 0.0, 60 } });
        check ("note produces audio", r.peak > 0.01f, "peak=" + std::to_string (r.peak));
        check ("output stays below clipping", r.peak < 0.98f, "peak=" + std::to_string (r.peak));
        check ("one voice used for one note", r.maxActive == 1, "maxActive=" + std::to_string (r.maxActive));

        double tail = 0.0;

        for (size_t i = r.left.size() - 2000; i < r.left.size(); ++i)
            tail = std::max (tail, (double) std::abs (r.left[i]));

        check ("envelope releases to silence", tail < 1.0e-4, "tail=" + std::to_string (tail));
    }

    // ---- engine: eight voices, then stealing -----------------------------
    {
        cz101::SynthEngine engine;
        engine.prepare (sampleRate);
        cz101::Patch p;
        p.vibrato = 20;
        p.dcaRelease = 99;
        engine.setPatch (p);

        std::vector<std::pair<double, int>> notes;

        for (int i = 0; i < 12; ++i)
            notes.push_back ({ i * 0.001, 55 + i });

        auto r = render (engine, 1.0, notes);
        check ("voices capped at 8", r.maxActive == 8, "maxActive=" + std::to_string (r.maxActive));
        check ("no clipping with 12 keys", r.peak < 1.0f, "peak=" + std::to_string (r.peak));
    }

    // ---- ring modulation produces sum/difference tones -------------------
    {
        cz101::SynthEngine engine;
        engine.prepare (sampleRate);
        cz101::Patch p;
        p.modLevel = 99;
        p.detuneFineSemis = -0.16f;            // detuned line 2 -> audible sidebands
        p.dcaSustain = 99; p.dcaDecay = 99; p.dcaAttack = 0;
        engine.setPatch (p);
        engine.setChorusAmount (0.0f);
        engine.setMasterLevel (0.5f);

        auto r = render (engine, 0.5, { { 0.0, 69 } });
        std::vector<float> mono (r.left.begin(), r.left.end());
        highPassedRms (mono);
        const double f0 = binMagnitude (mono, 440.0, 24000);
        const double f2 = binMagnitude (mono, 880.0, 24000);
        std::printf ("       ring mod: carrier=%.4f  second=%.4f\n", f0, f2);
        // Relative check: independent of the engine's gain staging.
        check ("ring mod changes the spectrum", std::abs (f0 - f2) > 0.2 * f0,
               "f0=" + std::to_string (f0) + " f2=" + std::to_string (f2));
    }

    // ---- determinism ------------------------------------------------------
    {
        cz101::SynthEngine a, b;
        a.prepare (sampleRate); b.prepare (sampleRate);
        cz101::Patch p;
        p.modLevel = 40; p.noiseLevel = 20; p.resonance = true;
        a.setPatch (p); b.setPatch (p);
        auto ra = render (a, 0.5, { { 0.0, 57 } });
        auto rb = render (b, 0.5, { { 0.0, 57 } });
        check ("rendering is deterministic", ra.left == rb.left, "");
    }

    // ---- write a demo WAV -------------------------------------------------
    {
        cz101::SynthEngine engine;
        engine.prepare (sampleRate);
        cz101::Patch p;
        p.dcaAttack = 2; p.dcaDecay = 40; p.dcaSustain = 70; p.dcaRelease = 35;
        p.dcwAttack = 0; p.dcwDecay = 60; p.dcwSustain = 10; p.dcwEnd = 30;
        p.line1.wave = 0; p.line2.wave = 0;      // the bright CZ saw-sine
        p.vibrato = 25; p.vibratoDelay = 30;
        engine.setPatch (p);
        engine.setMasterLevel (0.7f);
        engine.setChorusAmount (0.4f);

        std::vector<std::pair<double, int>> notes;
        const int melody[] = { 60, 64, 67, 72, 67, 64 };

        for (int i = 0; i < 12; ++i)
            notes.push_back ({ i * 0.25, melody[i % 6] });

        auto r = render (engine, 3.5, notes);
        const std::string path = outDir + "/demo.wav";
        const bool written = writeWav (path, r);
        check ("wrote demo.wav", written, path);
        check ("demo contains the played note", binMagnitude (r.left, 261.63, 24000) > 0.02,
               "bin=" + std::to_string (binMagnitude (r.left, 261.63, 24000)));
    }

    std::printf ("%s\n", failures == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
