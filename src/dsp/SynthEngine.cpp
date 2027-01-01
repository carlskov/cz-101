#include "SynthEngine.h"

namespace cz101
{
namespace
{
/** Output safety limiter: linear below `knee` (no distortion at normal
    levels), smooth tanh knee above, asymptotically bounded by `ceiling`. */
float softClip (float x) noexcept
{
    constexpr float knee = 0.75f;
    constexpr float ceiling = 0.95f;
    const float a = std::abs (x);
    if (a <= knee)
        return x;
    const float y = knee + (ceiling - knee) * std::tanh ((a - knee) / (ceiling - knee));
    return std::copysign (y, x);
}
}

SynthEngine::SynthEngine()
{
    prepare (48000.0);
}

void SynthEngine::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;

    for (auto& v : voices)
    {
        v.prepare (sampleRate);
        v.setPatch (patch);
    }

    chorus.prepare (sampleRate);
    vibratoLfo.setSampleRate (sampleRate);
    vibratoLfo.setPatch (patch.vibratoDelay, patch.vibratoRate,
                         patch.vibrato, patch.vibratoWave);
    dcAvg = 0.0f;
    smoothedMaster = masterLevel;
    smoothedMusic = 1.0f;
    status = Status {};
}

void SynthEngine::reset() noexcept
{
    for (auto& v : voices)
        v.prepare (sampleRate);

    chorus.reset();
    vibratoLfo.reset();
    noteCounter = 0;
    lastTriggered = 0;
    dcAvg = 0.0f;
    smoothedMaster = masterLevel;
    smoothedMusic = 1.0f;
    status = Status {};
}

void SynthEngine::setPatch (const Patch& newPatch) noexcept
{
    patch = newPatch;
    vibratoLfo.setPatch (patch.vibratoDelay, patch.vibratoRate,
                         patch.vibrato, patch.vibratoWave);

    // Forward to active voices so held notes respond to parameter changes,
    // matching the hardware's continuous panel scanning.
    for (auto& v : voices)
    {
        if (v.isActive() || v.isHeld())
        {
            // isHeld() also covers a voice whose old envelope has just become
            // idle during an ADSR/8-stage transition, so it can be recovered.
            v.setPatch (newPatch);
            v.setPitchBend (pitchBendSemitones);
        }
    }
}

int SynthEngine::findVoiceForNoteOn (int midiNote) const noexcept
{
    for (int i = 0; i < numVoices; ++i)
        if (! voices[(size_t) i].isActive())
            return i;                              // a free voice

    for (int i = 0; i < numVoices; ++i)
        if (voices[(size_t) i].isReleasing() && voices[(size_t) i].getNote() == midiNote)
            return i;                              // same note, still releasing

    int best = -1;
    uint64_t bestOrder = UINT64_MAX;

    for (int i = 0; i < numVoices; ++i)
    {
        const auto& v = voices[(size_t) i];

        if (v.isReleasing() && v.getStartOrder() < bestOrder)
        {
            bestOrder = v.getStartOrder();
            best = i;                              // oldest released voice
        }
    }

    if (best >= 0)
        return best;

    best = 0;

    for (int i = 1; i < numVoices; ++i)
        if (voices[(size_t) i].getStartOrder() < voices[(size_t) best].getStartOrder())
            best = i;                              // oldest voice overall

    return best;
}

void SynthEngine::setPitchBend (float semitones) noexcept
{
    pitchBendSemitones = semitones;
    for (auto& v : voices)
        if (v.isActive())
            v.setPitchBend (semitones);
}

void SynthEngine::noteOn (int midiNote, float velocity) noexcept
{
    const int index = findVoiceForNoteOn (midiNote);
    auto& v = voices[(size_t) index];
    v.setPatch (patch);
    v.setPitchBend (pitchBendSemitones);
    lastTriggered = ++noteCounter;

    // Portamento: if enabled and another note is currently held, glide
    // from the last note's frequency to the new note's frequency.
    double glideFromHz = 0.0;
    double glideTimeSec = 0.0;

    if (portamentoEnabled && portamentoTime > 0.0)
    {
        // Find a currently held note to glide from
        for (const auto& voice : voices)
        {
            if (voice.isActive() && voice.isHeld() && voice.getStartOrder() != lastTriggered)
            {
                glideFromHz = lastNoteFrequency;
                glideTimeSec = portamentoTime;
                break;
            }
        }
    }

    v.start (midiNote, velocity, lastTriggered, glideFromHz, glideTimeSec);
    lastNoteFrequency = pitchmath::noteToHz (midiNote);
    status.lastNote = midiNote;

    // Hardware restarts the shared vibrato LFO on every note-on.
    vibratoLfo.noteOn();
}

void SynthEngine::noteOff (int midiNote) noexcept
{
    for (auto& v : voices)
        if (v.isHeld() && v.getNote() == midiNote)
            v.release();
}

void SynthEngine::allNotesOff() noexcept
{
    for (auto& v : voices)
        if (v.isActive() || v.isHeld())
            v.release();
}

void SynthEngine::panic() noexcept
{
    for (auto& v : voices)
        v.kill();

    chorus.reset();
    dcAvg = 0.0f;
    smoothedMaster = masterLevel;
    smoothedMusic = 1.0f;
    status = Status {};
}

void SynthEngine::renderSample (float& left, float& right) noexcept
{
    float mono = 0.0f;
    int active = 0;
    int held = 0;
    float dcw = 0.0f;

    // Shared hardware vibrato LFO (one per instrument in poly mode).
    vibratoLfo.advance();
    const float vibratoSemitones = patch.vibrato > 0 ? vibratoLfo.semitones() : 0.0f;

    for (auto& v : voices)
    {
        if (! v.isActive())
            continue;

        v.renderInto (mono, vibratoSemitones);
        ++active;
        held += v.isHeld() ? 1 : 0;

        if (v.getStartOrder() == lastTriggered)
            dcw = v.getDcwValue();
    }

    // Diagnostic raw mode: pure hardware-absolute voice sum, nothing else.
    if (rawMode)
    {
        left = mono * masterLevel;
        right = left;
        status.activeVoices = active;
        status.heldNotes = held;
        status.lastDcw = dcw;
        const float absLevel = std::abs (left);
        status.peakLevel = std::max (absLevel, status.peakLevel * 0.9995f);
        return;
    }

    // Gentle DC blocker: ring modulation and the resonant shapes are not
    // always symmetric around zero. Tracks the DC component with a one-pole
    // average and subtracts it. Unlike a differentiator-style blocker this
    // has unity gain at audible frequencies and does not overshoot on fast
    // waveform edges (bright phase-distortion shapes have near-vertical
    // slopes that a first-difference term amplifies).
    dcAvg += 0.0005f * (mono - dcAvg);
    const float blocked = mono - dcAvg;

    // Output makeup gain: the voice sum is at hardware-absolute chip levels
    // (one note ~ -17 dBFS); the real CZ-101 has an analog output stage after
    // the chip that brings this up to line level. Approximated here with a
    // fixed +12 dB before the polyphony compensation and safety limiter.
    const float madeUp = blocked * 4.0f;

    // Loudness follows held polyphony: one note passes at unity and the gain
    // falls smoothly as notes join. Release tails must not duck a new note;
    // when nothing is held they retain their own active-count compensation.
    // Silence is unity, so a gap cannot fade in the next note.
    const int gainVoices = held > 0 ? held : active;
    const float targetMusic = gainVoices > 0
        ? 1.0f / (1.0f + 0.45f * (float) (gainVoices - 1))
        : 1.0f;
    smoothedMusic += 0.03f * (targetMusic - smoothedMusic);
    const float music = madeUp * smoothedMusic;

    float wetL = 0.0f;
    float wetR = 0.0f;
    chorus.process (music, wetL, wetR);

    smoothedMaster += 0.01f * (masterLevel - smoothedMaster);

    // Safety limiter, not a saturator: perfectly linear below the knee so
    // normal levels pass undistorted, smooth tanh knee above it, bounded
    // below full scale for chords and ring-mod peaks.
    left = softClip ((music + 1.5f * wetL) * smoothedMaster);
    right = softClip ((music + 1.5f * wetR) * smoothedMaster);

    status.activeVoices = active;
    status.heldNotes = held;
    status.lastDcw = dcw;
    const float absLevel = std::max (std::abs (left), std::abs (right));
    status.peakLevel = std::max (absLevel, status.peakLevel * 0.9995f);
}

} // namespace cz101
