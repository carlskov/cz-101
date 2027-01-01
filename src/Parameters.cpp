#include "Parameters.h"

namespace cz101
{
namespace
{
struct ParamInfo
{
    int id;
    const char* name;
    int minValue;
    int maxValue;
    int defaultValue;
};

// The CZ-101 parameter blocks. Levels and times keep the printed 0-99 ranges;
// the waveform switches use their own choice lists (see switchText()).
constexpr ParamInfo paramInfo[] =
{
    { pid::line1Wave,     "Line 1 Wave",    0,   7,  0 },
    { pid::line1Wave2,    "Line 1 Wave 2",  0,   8,  0 },
    { pid::line1Window,   "Line 1 Window",  0,   7,  0 },
    { pid::line2Wave,     "Line 2 Wave",    0,   7,  1 },
    { pid::line2Wave2,    "Line 2 Wave 2",  0,   8,  0 },
    { pid::line2Window,   "Line 2 Window",  0,   7,  0 },
    { pid::resonance,     "Resonance",      0,   1,  0 },
    { pid::oscMode,       "Osc Mode",       0,   1,  1 },
    { pid::dcaAttack,     "DCA Attack",     0,  99, 99 },
    { pid::dcaDecay,      "DCA Decay",      0,  99, 69 },
    { pid::dcaSustain,    "DCA Sustain",    0,  99, 60 },
    { pid::dcaRelease,    "DCA Release",    0,  99, 59 },
    { pid::dcwValue,      "DCW",            0,  99, 99 },
    { pid::dcwAttack,     "DCW Attack",     0,  99, 99 },
    { pid::dcwDecay,      "DCW Decay",      0,  99, 39 },
    { pid::dcwSustain,    "DCW Sustain",    0,  99, 20 },
    { pid::dcwRelease,    "DCW Release",    0,  99, 59 },
    { pid::dcwKeyFollow,  "DCW Key Follow", 0,   9,  0 },
    { pid::dcwEnd,        "DCW End",        0,  99,  0 },
    { pid::dcaKeyFollow,  "DCA Key Follow", 0,   9,  0 },
    { pid::dcaVelocity,   "DCA Velocity",   0,   3,  1 },
    { pid::vibrato,       "Vibrato",        0,  99,  0 },
    { pid::vibratoRate,   "Vibrato Rate",   0,  99, 60 },
    { pid::vibratoDelay,  "Vibrato Delay",  0,  99, 30 },
    { pid::vibratoWave,   "Vibrato Wave",   0,   3,  0 },
    { pid::pitchEnv,      "Pitch Env",      0,  99,  0 },
    { pid::pitchEnvDir,   "Pitch Env Dir",  0,   1,  0 },
    { pid::pitchEnvRate,  "Pitch Rate",     0,  99,  0 },
    { pid::modLevel,      "Mod",            0,  99,  0 },
    { pid::noiseLevel,    "Noise",          0,  99,  0 },
    { pid::detunePol,     "Detune +/-",     0,   1,  0 },
    { pid::detuneOct,     "Detune Oct",     0,   3,  0 },
    { pid::detuneNote,    "Detune Note",    0,  11,  0 },
    { pid::detuneFine,    "Detune Fine",    0,  60,  0 },
    { pid::octaveRange,   "Octave Range",   0,   2,  1 },
    { pid::lineSelect,    "Line Select",    0,   3,  3 },
    { pid::bendRange,     "Bend Range",     0,  12,  2 },
    { pid::portamentoTime, "Portamento",    0,  99,  0 },
    { pid::portamentoOn,  "Porta On/Off",   0,   1,  0 },
    { pid::chorus,        "Chorus",         0,  99, 40 },
    { pid::outputLevel,   "Output",         0, 100, 40 },
};

const ParamInfo& info (int id)
{
    return paramInfo[(size_t) id];
}

bool isChoiceParameter (int id) noexcept
{
    return id == pid::line1Wave || id == pid::line2Wave
        || id == pid::line1Wave2 || id == pid::line2Wave2
        || id == pid::resonance
        || id == pid::oscMode || id == pid::vibratoWave || id == pid::pitchEnvDir
        || id == pid::line1Window || id == pid::line2Window
        || id == pid::octaveRange || id == pid::lineSelect
        || id == pid::portamentoOn || id == pid::detunePol;
}

juce::String choiceText (int id, int value)
{
    switch (id)
    {
        case pid::line1Wave:
        case pid::line2Wave:
        {
            static const char* names[] = { "SAW", "SQR", "PLS", "DBL", "S/P", "RES1", "RES2", "RES3" };
            return names[juce::jlimit (0, 7, value)];
        }
        case pid::line1Window:
        case pid::line2Window:
        {
            static const char* names[] = { "---", "RAMP", "TRI", "2ND", "1ST", "ITRI", "ITR2", "ITR3" };
            return names[juce::jlimit (0, 7, value)];
        }
        case pid::line1Wave2:
        case pid::line2Wave2:
        {
            // "---" = no alternation; 1-8 = the second waveform (hardware
            // WAVE FORM SECOND drives the cycle-alternation bit).
            static const char* names[] = { "---", "SAW", "SQR", "PLS", "DBL", "S/P", "RES1", "RES2", "RES3" };
            return names[juce::jlimit (0, 8, value)];
        }
        case pid::resonance:     return value == 0 ? "OFF" : "ON";
        case pid::oscMode:       return value == 0 ? "MATH" : "uPD933";
        case pid::vibratoWave:
        {
            static const char* shapes[] = { "TRI", "SQR", "SAWU", "SAWD" };
            return shapes[juce::jlimit (0, 3, value)];
        }
        case pid::pitchEnvDir:   return value == 0 ? "DOWN" : "UP";
        case pid::detunePol:     return value == 0 ? "+" : "-";
        case pid::octaveRange:
        {
            static const char* names[] = { "-1", "0", "+1" };
            return names[juce::jlimit (0, 2, value)];
        }
        case pid::lineSelect:
        {
            static const char* names[] = { "1", "2", "1+1'", "1+2'" };
            return names[juce::jlimit (0, 3, value)];
        }
        case pid::portamentoOn:  return value == 0 ? "OFF" : "ON";
        default:                 return {};
    }
}

} // namespace

juce::String Parameters::paramId (int id)
{
    switch (id)
    {
        case pid::line1Wave:     return "line1_wave";
        case pid::line1Wave2:    return "line1_wave2";
        case pid::line1Window:   return "line1_window";
        case pid::line2Wave:     return "line2_wave";
        case pid::line2Wave2:    return "line2_wave2";
        case pid::line2Window:   return "line2_window";
        case pid::resonance:     return "resonance";
        case pid::oscMode:       return "osc_mode";
        case pid::dcaAttack:     return "dca_attack";
        case pid::dcaDecay:      return "dca_decay";
        case pid::dcaSustain:    return "dca_sustain";
        case pid::dcaRelease:    return "dca_release";
        case pid::dcwValue:      return "dcw_value";
        case pid::dcwAttack:     return "dcw_attack";
        case pid::dcwDecay:      return "dcw_decay";
        case pid::dcwSustain:    return "dcw_sustain";
        case pid::dcwRelease:    return "dcw_release";
        case pid::dcwKeyFollow:  return "dcw_key_follow";
        case pid::dcwEnd:        return "dcw_end";
        case pid::dcaKeyFollow:  return "dca_key_follow";
        case pid::dcaVelocity:   return "dca_velocity";
        case pid::vibrato:       return "vibrato";
        case pid::vibratoRate:   return "vibrato_rate";
        case pid::vibratoDelay:  return "vibrato_delay";
        case pid::vibratoWave:   return "vibrato_wave";
        case pid::pitchEnv:      return "pitch_env";
        case pid::pitchEnvDir:   return "pitch_env_dir";
        case pid::pitchEnvRate:  return "pitch_env_rate";
        case pid::modLevel:      return "mod_level";
        case pid::noiseLevel:    return "noise_level";
        case pid::detunePol:     return "detune_pol";
        case pid::detuneOct:     return "detune_oct";
        case pid::detuneNote:    return "detune_note";
        case pid::detuneFine:    return "detune_fine";
        case pid::octaveRange:   return "octave_range";
        case pid::lineSelect:    return "line_select";
        case pid::bendRange:     return "bend_range";
        case pid::portamentoTime: return "portamento_time";
        case pid::portamentoOn:  return "portamento_on";
        case pid::chorus:        return "chorus";
        case pid::outputLevel:   return "output";
        default:                 return {};
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& p : paramInfo)
    {
        const juce::String id = Parameters::paramId (p.id);
        const juce::String name = p.name;

        if (isChoiceParameter (p.id))
        {
            juce::StringArray choices;

            for (int v = p.minValue; v <= p.maxValue; ++v)
                choices.add (choiceText (p.id, v));

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { id, 1 }, name, choices, p.defaultValue));
        }
        else
        {
            // Discrete integer parameter: every step is meaningful, so hosts
            // and MIDI learn show the same numbers as the instrument.
            layout.add (std::make_unique<juce::AudioParameterInt> (
                juce::ParameterID { id, 1 }, name, p.minValue, p.maxValue, p.defaultValue));
        }
    }

    return layout;
}

juce::String Parameters::valueText (int id, int value)
{
    const auto special = choiceText (id, value);

    if (special.isNotEmpty())
        return special;

    switch (id)
    {
        case pid::dcwSustain:
        case pid::dcaVelocity:
        case pid::modLevel:
        case pid::noiseLevel:
        case pid::vibrato:
            return value == 0 ? "OFF" : juce::String (value);
        case pid::pitchEnv:
        {
            // Show the hardware depth in semitones (66 = +1 octave).
            if (value == 0) return "OFF";
            const double st = pitchmath::dcoLevelToSemitones (value);
            return juce::String (st, st == (double) (int) st ? 0 : 1) + " st";
        }
        default:
            return juce::String (value);
    }
}

int Parameters::getInt (const juce::AudioProcessorValueTreeState& state, int id)
{
    if (const auto* value = state.getRawParameterValue (Parameters::paramId (id)))
        return (int) std::lround (value->load());

    return info (id).defaultValue;
}

Patch Parameters::readPatch (const juce::AudioProcessorValueTreeState& state)
{
    Patch p;
    p.line1.wave    = getInt (state, pid::line1Wave);
    p.line1.window  = getInt (state, pid::line1Window);
    p.line2.wave    = getInt (state, pid::line2Wave);
    p.line2.window  = getInt (state, pid::line2Window);
    // Second waveform + cycle alternation (hardware WAVE FORM SECOND):
    // the choice is "---" (off) or one of the 8 waves; off keeps wave2 =
    // the line's primary wave (sonically irrelevant when not present).
    const int line1Wave2Ui = getInt (state, pid::line1Wave2);
    p.line1.wave2 = line1Wave2Ui > 0 ? line1Wave2Ui - 1 : p.line1.wave;
    p.line1.wave2Present = line1Wave2Ui > 0;
    const int line2Wave2Ui = getInt (state, pid::line2Wave2);
    p.line2.wave2 = line2Wave2Ui > 0 ? line2Wave2Ui - 1 : p.line2.wave;
    p.line2.wave2Present = line2Wave2Ui > 0;
    p.resonance     = getInt (state, pid::resonance) != 0;
    p.useUpd933     = getInt (state, pid::oscMode) != 0;
    p.dcaAttack     = getInt (state, pid::dcaAttack);
    p.dcaDecay      = getInt (state, pid::dcaDecay);
    p.dcaSustain    = getInt (state, pid::dcaSustain);
    p.dcaRelease    = getInt (state, pid::dcaRelease);
    p.dcwValue      = getInt (state, pid::dcwValue);
    p.dcwAttack     = getInt (state, pid::dcwAttack);
    p.dcwDecay      = getInt (state, pid::dcwDecay);
    p.dcwSustain    = getInt (state, pid::dcwSustain);
    p.dcwRelease    = getInt (state, pid::dcwRelease);
    p.dcwKeyFollow  = getInt (state, pid::dcwKeyFollow);
    p.dcwEnd        = getInt (state, pid::dcwEnd);
    p.dcaKeyFollow  = getInt (state, pid::dcaKeyFollow);
    p.dcaVelocity   = getInt (state, pid::dcaVelocity);
    p.vibrato       = getInt (state, pid::vibrato);
    p.vibratoRate   = getInt (state, pid::vibratoRate);
    p.vibratoDelay  = getInt (state, pid::vibratoDelay);
    p.vibratoWave   = getInt (state, pid::vibratoWave);
    p.pitchEnv      = getInt (state, pid::pitchEnv);
    p.pitchEnvDir   = getInt (state, pid::pitchEnvDir);
    p.pitchEnvRate  = getInt (state, pid::pitchEnvRate);
    p.modLevel      = getInt (state, pid::modLevel);
    p.noiseLevel    = getInt (state, pid::noiseLevel);
    // Detune: the hardware UI fields (polarity, OCT 0-3, NOTE 0-11, FINE
    // 0-60) encode to signed 8.8-fixed semitones — byte3 = oct*12 + note,
    // byte2 = serialise(fine) << 2 (firmware ui_detune_modified_fine_
    // serialise_2bfb). serialise adds 1/2/3 above 15/30/45, so the byte
    // values 16/32/48 never occur; audio fine = byte2/256 semitones.
    const int detuneSign = getInt (state, pid::detunePol) ? -1 : 1;
    const int detuneFineUi = getInt (state, pid::detuneFine);
    int detuneSerialised = detuneFineUi;
    if (detuneFineUi > 15) ++detuneSerialised;
    if (detuneFineUi > 30) ++detuneSerialised;
    if (detuneFineUi > 45) ++detuneSerialised;
    p.detuneCoarse = detuneSign * (getInt (state, pid::detuneOct) * 12
                                   + getInt (state, pid::detuneNote));
    p.detuneFineSemis = (float) (detuneSign * (detuneSerialised * 4) / 256.0);
    // Modulation bits derive from the UI knobs (ring / noise); this covers
    // every factory preset (ring 0x20, pitch-mod+noise 0x18).
    p.line1Mod      = (p.modLevel > 0 ? 0x20 : 0) | (p.noiseLevel > 0 ? 0x18 : 0);
    p.octaveRange   = getInt (state, pid::octaveRange) - 1;  // 0,1,2 -> -1,0,+1
    p.lineSelect    = getInt (state, pid::lineSelect);

    // ---- 8-stage envelope data (stored as ValueTree child node) -------
    readEnvelope8 (state, p);

    return p;
}

namespace
{
    constexpr const char* env8NodeName = "env8";

    void writeEnv8Node (juce::ValueTree& parent, const char* name, const Patch::Envelope8Data& env)
    {
        juce::ValueTree node (name);
        node.setProperty ("enabled", env.enabled, nullptr);
        node.setProperty ("endStep", env.endStep, nullptr);
        node.setProperty ("sustainStep", env.sustainStep, nullptr);
        node.setProperty ("keyFollowScale", env.keyFollowScale, nullptr);
        node.setProperty ("kind", env.kind, nullptr);

        for (int i = 0; i < 8; ++i)
        {
            node.setProperty ("rate" + juce::String (i), env.steps[i].rate, nullptr);
            node.setProperty ("level" + juce::String (i), env.steps[i].level, nullptr);
            node.setProperty ("dir" + juce::String (i), env.steps[i].directionDown, nullptr);
        }

        // Replace existing child or add new one.
        auto existing = parent.getChildWithName (name);
        if (existing.isValid())
            parent.removeChild (existing, nullptr);
        parent.addChild (node, -1, nullptr);
    }

    void readEnv8Node (const juce::ValueTree& parent, const char* name, Patch::Envelope8Data& env)
    {
        auto node = parent.getChildWithName (name);
        if (! node.isValid())
        {
            env.enabled = false;
            return;
        }

        env.enabled = (bool) node.getProperty ("enabled", false);
        env.endStep = (int) node.getProperty ("endStep", 7);
        env.sustainStep = (int) node.getProperty ("sustainStep", -1);
        env.keyFollowScale = (int) node.getProperty ("keyFollowScale", 0);
        env.kind = (int) node.getProperty ("kind", 0);

        for (int i = 0; i < 8; ++i)
        {
            env.steps[i].rate  = (int) node.getProperty ("rate" + juce::String (i), 0);
            env.steps[i].level = (int) node.getProperty ("level" + juce::String (i), 0);
            env.steps[i].directionDown = (bool) node.getProperty ("dir" + juce::String (i), false);
        }
    }
}

void Parameters::readEnvelope8 (const juce::AudioProcessorValueTreeState& state, Patch& p)
{
    auto env8 = state.state.getChildWithName (env8NodeName);
    if (! env8.isValid())
    {
        p.use8StageEnvelopes = false;
        return;
    }

    p.use8StageEnvelopes = (bool) env8.getProperty ("use8Stage", false);
    readEnv8Node (env8, "dca", p.dcaEnv8);
    readEnv8Node (env8, "dcw", p.dcwEnv8);
    readEnv8Node (env8, "dco", p.dcoEnv8);
    readEnv8Node (env8, "dca2", p.dcaEnv8Line2);
    readEnv8Node (env8, "dcw2", p.dcwEnv8Line2);
    readEnv8Node (env8, "dco2", p.dcoEnv8Line2);
}

void Parameters::writeEnvelope8 (juce::AudioProcessorValueTreeState& state, const Patch& p)
{
    auto env8 = state.state.getChildWithName (env8NodeName);
    if (! env8.isValid())
    {
        env8 = juce::ValueTree (env8NodeName);
        state.state.addChild (env8, -1, nullptr);
    }

    env8.setProperty ("use8Stage", p.use8StageEnvelopes, nullptr);
    writeEnv8Node (env8, "dca", p.dcaEnv8);
    writeEnv8Node (env8, "dcw", p.dcwEnv8);
    writeEnv8Node (env8, "dco", p.dcoEnv8);
    writeEnv8Node (env8, "dca2", p.dcaEnv8Line2);
    writeEnv8Node (env8, "dcw2", p.dcwEnv8Line2);
    writeEnv8Node (env8, "dco2", p.dcoEnv8Line2);
}

void Parameters::applyPatch (juce::AudioProcessorValueTreeState& state, const Patch& p)
{
    // Guard: prevent the processor's parameterChanged listener from
    // auto-disabling 8-stage envelopes when we set ADSR values programmatically.
    state.state.setProperty ("isLoadingPreset", true, nullptr);

    const auto set = [&state] (int id, int value)
    {
        if (auto* param = state.getParameter (paramId (id)))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) value));
    };

    set (pid::line1Wave, p.line1.wave);
    set (pid::line1Window, p.line1.window);
    set (pid::line2Wave, p.line2.wave);
    set (pid::line2Window, p.line2.window);
    set (pid::line1Wave2, p.line1.wave2Present ? p.line1.wave2 + 1 : 0);
    set (pid::line2Wave2, p.line2.wave2Present ? p.line2.wave2 + 1 : 0);
    set (pid::resonance, p.resonance ? 1 : 0);
    set (pid::oscMode, p.useUpd933 ? 1 : 0);
    set (pid::dcaAttack, p.dcaAttack);
    set (pid::dcaDecay, p.dcaDecay);
    set (pid::dcaSustain, p.dcaSustain);
    set (pid::dcaRelease, p.dcaRelease);
    set (pid::dcwValue, p.dcwValue);
    set (pid::dcwAttack, p.dcwAttack);
    set (pid::dcwDecay, p.dcwDecay);
    set (pid::dcwSustain, p.dcwSustain);
    set (pid::dcwRelease, p.dcwRelease);
    set (pid::dcwKeyFollow, p.dcwKeyFollow);
    set (pid::dcwEnd, p.dcwEnd);
    set (pid::dcaKeyFollow, p.dcaKeyFollow);
    set (pid::dcaVelocity, p.dcaVelocity);
    set (pid::vibrato, p.vibrato);
    set (pid::vibratoRate, p.vibratoRate);
    set (pid::vibratoDelay, p.vibratoDelay);
    set (pid::vibratoWave, p.vibratoWave);
    set (pid::pitchEnv, p.pitchEnv);
    set (pid::pitchEnvDir, p.pitchEnvDir);
    set (pid::pitchEnvRate, p.pitchEnvRate);
    set (pid::modLevel, p.modLevel);
    set (pid::noiseLevel, p.noiseLevel);
    // Derive the hardware detune UI fields from the patch's signed
    // semitones — the inverse of readPatch's encoding (firmware
    // ui_detune_convert_fine_value_2c0d). Fine values whose serialized
    // form would be 16/32/48 are not hardware-representable and snap to
    // the nearest representable step, exactly like turning the knob.
    {
        const double totalSemis = (double) p.detuneCoarse + (double) p.detuneFineSemis;
        const bool negative = totalSemis < 0.0;
        const double absTotal = std::abs (totalSemis);
        const double floorAbs = std::floor (absTotal);
        const int notes = std::min (47, (int) floorAbs);
        const int serialised = std::clamp ((int) std::lround ((absTotal - floorAbs) * 64.0), 0, 63);
        int fine = serialised;
        if (serialised > 15) --fine;
        if (serialised > 31) --fine;
        if (serialised > 47) --fine;
        set (pid::detunePol, negative ? 1 : 0);
        set (pid::detuneOct, std::min (3, notes / 12));
        set (pid::detuneNote, notes % 12);
        set (pid::detuneFine, std::clamp (fine, 0, 60));
    }
    set (pid::octaveRange, p.octaveRange + 1);  // -1,0,+1 -> 0,1,2
    set (pid::lineSelect, p.lineSelect);

    // Persist 8-stage envelope data in the ValueTree.
    writeEnvelope8 (state, p);

    state.state.removeProperty ("isLoadingPreset", nullptr);
}

Parameters::Parameters (juce::AudioProcessor& processor)
    : apvts (processor, nullptr, "CZ101", createParameterLayout())
{
}

const char* Parameters::paramName (int id) { return info (id).name; }
int Parameters::minValue (int id) { return info (id).minValue; }
int Parameters::maxValue (int id) { return info (id).maxValue; }
int Parameters::defaultValue (int id) { return info (id).defaultValue; }

} // namespace cz101
