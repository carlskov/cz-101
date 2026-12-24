#include "Chorus.h"
#include "Lfo.h"
#include "Voice.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace cz101
{
/** The CZ-101 engine: eight voices, the patch-wide stereo chorus and master
    level. Pure C++ (no JUCE) so it can be unit tested and rendered offline. */
class SynthEngine
{
public:
    static constexpr int numVoices = 8;

    struct Status
    {
        int activeVoices = 0;
        int heldNotes = 0;
        int lastNote = 60;
        float lastDcw = 0.0f;
        float peakLevel = 0.0f;
    };

    SynthEngine();

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Stores the patch and forwards it to all active voices, so parameter
        changes take effect on held notes (matching the real CZ-101, where the
        CPU continuously scans the panel and updates the sound chip registers). */
    void setPatch (const Patch& newPatch) noexcept;
    const Patch& getPatch() const noexcept { return patch; }

    void noteOn (int midiNote, float velocity) noexcept;
    void noteOff (int midiNote) noexcept;
    void allNotesOff() noexcept;

    /** Hard cut: silence all voices immediately with no release tail
        (PANIC button, MIDI All Sound Off CC 120). Also clears the chorus
        delay lines and DC blocker state so nothing rings on. */
    void panic() noexcept;

    /** Master level, 0..1 where 1 is the nominal output. */
    void setMasterLevel (float gain) noexcept { masterLevel = std::clamp (gain, 0.0f, 1.0f); }
    void setChorusAmount (float amount) noexcept { chorus.setAmount (amount); }

    /** Diagnostic raw mode: output the pure voice sum (hardware-absolute chip
        levels) with no DC blocker, polyphony gain, chorus, master smoothing
        or safety limiter. Used for sample-exact comparison against MAME. */
    void setRawMode (bool enabled) noexcept { rawMode = enabled; }

    /** Pitch bend offset in semitones (from MIDI pitch wheel + bend range).
        Forwarded to all active voices so held notes respond in real-time. */
    void setPitchBend (float semitones) noexcept;

    /** Portamento settings (hardware PORTAMENTO TIME + on/off). */
    void setPortamento (bool enabled, int timeSeconds) noexcept
    {
        portamentoEnabled = enabled;
        portamentoTime = timeSeconds;
    }

    void renderSample (float& left, float& right) noexcept;
    Status getStatus() const noexcept { return status; }

private:
    int findVoiceForNoteOn (int midiNote) const noexcept;

    std::array<Voice, numVoices> voices;
    Patch patch;
    Chorus chorus;
    Lfo vibratoLfo;     // shared hardware vibrato LFO (all voices, poly mode)
    double sampleRate = 48000.0;
    float masterLevel = 0.5f;
    float smoothedMaster = 0.5f;
    float smoothedMusic = 0.05f;
    bool rawMode = false;
    uint64_t noteCounter = 0;
    uint64_t lastTriggered = 0;
    float dcAvg = 0.0f;
    Status status;

    // Performance controls
    float pitchBendSemitones = 0.0f;
    bool portamentoEnabled = false;
    double portamentoTime = 0.0;       // seconds
    double lastNoteFrequency = 440.0;  // for portamento glide start
};

} // namespace cz101
