# CZ-101 Plugin — Session Handoff

> Last updated: 2027-01-01 (working tree based on commit `36c7d28`)
> Status: 93/93 tests green; `upd933_mame_compare` formula gate green (182,784
> checks). `mame_chip_compare` is diagnostic-only and always exits 0. The full
> VST3/AU build and install completed on 2026-12-26; installed binaries are
> byte-identical to the fresh build and pass strict codesignature verification.
> Standalone/tools
> are built in `build-make`.
> Section 1 now has a full-width L1/L2/MIX waveform inspector; its duplicate
> left DCW envelope graph is removed. Solo views use independent per-line DCW,
> MIX follows line routing/sharing, and the lower 8-stage editor remains the
> envelope visualization/editor. That editor now has shared DSP/UI timing,
> duration-proportional finite segments, LCD-ink labels, explicit sustain/release
> paths, key follow, and extreme-duration handling. Rate/Level are rotary knobs
> in both compact and EXPAND layouts. LCD lettering is bright Casio yellow-green;
> traces retain the original green. Explicit preset/session/sysex loads now hard-cut
> old voices; mixed ADSR/env8 startup and release are consistent, and release tails
> no longer change a new held note's steady level. Interactive Bitwig validation is
> still pending.
> Working tree: uncommitted banked/tagged presets + user preset library +
> promoted step-cell 8-stage editor + time-based envelope graph + compact rotary
> controls + continuous uPD933 noise depth + bright LCD lettering + Casio-blue UI
> + section-heading cleanup + waveform inspector + voice/preset lifecycle and
> gain-history fixes + root AGENTS.md + commercial/UI docs + repo-local MAME workflow.
> Full builds install VST3/AU automatically; Standalone is built at
> `build-make/CZ101_artefacts/Release/Standalone/CZ101.app` with no separate
> install step. Targeted screenshot/test builds do not install. Plugin-affecting
> changes require the full rebuild+install before finishing; documentation-only
> changes are exempt. 41 host parameters: 24 current strips + 15 automatic-legacy
> strips + chorus + output. Env8 editors
> remain ValueTree controls; PROTO and the user-facing ADSR switch are removed.

## Session Log

- 2027-01-01: Ran `/find-skills caveman`. Searched the public registry with
  `npx --yes skills find caveman`, checked skills.sh results, and verified
  GitHub metadata for `JuliusBrussee/caveman` and `mattpocock/skills`. A local
  `caveman` skill is already available, so no skill was installed. Files
  changed: `docs/HANDOFF.md` only. No plugin code or resources changed; no
  rebuild, install, or test suite was run. Next step: activate the local skill
  with `/caveman` if desired. Existing plugin validation and next steps are
  unchanged.
- 2027-01-01: Ran `/find-skills ponytail`. Checked web leaderboard results and
  ran `npx --yes skills find ponytail`; verified the `DietrichGebert/ponytail`
  GitHub metadata and README. Found the main skill (188.4K installs), review
  (105.1K), and audit (88.4K) variants. No local ponytail skill was present,
  and nothing was installed. Files changed: `docs/HANDOFF.md` only. No plugin
  code or resources changed; no rebuild, install, or test suite was run. Next
  step: the user may install `dietrichgebert/ponytail@ponytail`. Existing
  plugin validation and next steps are unchanged.
- 2027-01-01: Installed `dietrichgebert/ponytail@ponytail` globally at the
  user's request with `npx --yes skills add dietrichgebert/ponytail@ponytail
  -g -y`. The CLI exited 0 and reported installation complete; verified that
  `~/.agents/skills/ponytail/SKILL.md` exists. Files changed: the global
  `~/.agents/skills/ponytail/` installation and `docs/HANDOFF.md`. The skill
  was not loaded or executed, and no plugin code/resources changed; no plugin
  rebuild or tests were run. Next step: reload/restart the agent session if
  `ponytail` is not yet exposed in the current skill catalog. Existing plugin
  validation and next steps are unchanged.
- 2027-01-01: Ran `/find-skills install skill`, treating the words as a registry
  search query. Checked web leaderboard results and ran
  `npx --yes skills find "install skill"`. Verified
  `openai/skills@skill-installer` (4.4K installs; source repo 30,949 stars) and
  `vercel-labs/skills@find-skills` (5M installs; source repo 46,013 stars).
  Local `find-skills` and `ponytail` are installed; `skill-installer` is not.
  Nothing new was installed. Files changed: `docs/HANDOFF.md` only. No plugin
  code/resources changed; no rebuild or tests were run. Next step: the user may
  install `skill-installer` if they want OpenAI's curated-catalog workflow; the
  existing Skills CLI already handles general installation. Existing plugin
  validation and next steps are unchanged.
- 2027-01-01: Checked the request to load `caveman` and `ponytail` from session
  start. Verified both global `SKILL.md` files exist and parsed
  `~/.vibe/config.toml`: `enabled_skills = []`, `disabled_skills = []`, and
  `skill_paths = []`. With no filters or project/agent overrides, Vibe already
  discovers and enables both alongside the other user-level skills, so no config
  change was necessary. Files changed: `docs/HANDOFF.md` only. No plugin
  code/resources changed; no rebuild or tests were run. Next step: run `/reload`
  in the current Vibe session to pick up the newly installed `ponytail`; future
  sessions load both by default. Existing plugin validation and next steps are
  unchanged.
- 2027-01-01: The user clarified that the startup skill request should be
  implemented in this repo's `AGENTS.md`. Added an instruction requiring the
  `skill` tool to load both `caveman` and `ponytail` at the start of every
  session, before any other work. Files changed: `AGENTS.md` and
  `docs/HANDOFF.md`. Verification: read `AGENTS.md` back and inspected
  `git diff -- AGENTS.md`, which shows the single added instruction. No plugin
  code/resources changed; no rebuild or tests were run. Next step: reload or
  restart Vibe so the updated repo instructions are read and the skills load at
  session start. Existing plugin validation and next steps are unchanged.

Related documents:
- `AGENTS.md` — repo-local instructions. Every turn must update `docs/HANDOFF.md`
  and any other used `handoff.md`, including documentation-only/no-code-change turns.
- `docs/COMMERCIAL.md` — commercial/release risks and recommended clean path;
  risk guidance, not legal advice.
- `docs/UI_DIRECTION.md` — overall Hardware/Editor proposal plus the promoted
  8-stage editor, retained EXPAND layout, and Casio-blue palette.

## Project Goal

Build a faithful Casio CZ-101 emulation as a macOS VST3/AU plugin using JUCE.
The CZ-101 is a 1984 phase-distortion synthesizer: 8 voices, 2 lines per
patch, 8-stage Rate/Level envelopes (not ADSR), uPD933 sound chip.
Hardware accuracy is the top priority; MAME (mame0285) is the reference
emulator, the firmware disassembly and ROM dump are the ground truth.

## Repo Location

`/Users/jesthuecarlskov/code/cz-101/`

**Do not confuse with:**
- `/Users/jesthuecarlskov/code/cz-400/` — separate CZ-400 project
- `/Users/jesthuecarlskov/code/CZ-400 ` (trailing space) — RE data for CZ-400

## Build & Test

```bash
cd /Users/jesthuecarlskov/code/cz-101
cmake --build build-make -j8                    # full build + INSTALLS VST3/AU
./build-make/tests/cz101_tests                  # 93/93 passing
./build-make/tests/upd933_mame_compare          # chip math vs MAME: 182784 checks, 0 errors
./build-make/tests/mame_chip_compare            # diagnostic only: always exits 0
./build-make/cz101_screenshot out.png 1180 720  # headless UI render (default size 1180x720)
./build-make/cz101_render /tmp                  # offline render + sanity checks (takes a DIRECTORY)
```

Installs to `~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` and
`~/Library/Audio/Plug-Ins/Components/CZ101.component` automatically.
Active build tree is `build-make` (Unix Makefiles); `build/` (Xcode) is stale.

## Current State

### What Works

| Area | Status |
|------|--------|
| uPD933 oscillator | Chip-exact from MAME reference — 8 raw waveform cases (including undocumented cases 3/7), 8 windows, dual-wave cycle alternation. Default mode; mathematical approximation kept as `oscMode` option |
| ROM factory presets | All 16 real presets from the firmware ROM dump, correct names from the operation manual, embedded via `FactorySysexData.h`; bank `HW Factory`, tags `HW`/`ROM`/`Factory`; read-only library entries and HW identity saves are rejected |
| MAME audio validation | All 16 presets rendered and correlated against MAME capture: 14/16 >= 0.977 (see below) |
| Sysex parser/writer | 264-byte CZ-101 format both directions; LOAD imports `.syx`; SAVE dialog retains **Export .syx**; plugin round-trip tested. Vibrato export uses simplified single-byte fields; MOD/NOISE export is on/off with ring precedence |
| 8-stage envelopes | Hardware-faithful Rate/Level envelopes (DCA/DCW/DCO, both lines). Promoted ENVELOPES editor has target/line tabs, eight step cells, a shared-DSP-time graph with proportional finite widths and LCD-ink labels, explicit sustain/release paths, key follow, rotary Rate/Level controls in both compact and EXPAND layouts, END/SUSTAIN/DIRECTION, context menus and keyboard editing |
| Legacy ADSR sessions | No user-facing ADSR/8-STAGE or PROTO switch. Current sessions hide 15 fallback-only strips; a session already saved with `env8.use8Stage=false` automatically opens the legacy page so its sound does not change silently. Legacy DSP/APVTS data remains intact |
| Detune | Full hardware quad: polarity +/-, OCT 0-3, NOTE 0-11, FINE 0-60 (commit `355333e`) |
| Wave2 alternation | Per-line WAVE 2 choice knobs ("---" + 8 waves) driving the hardware cycle-alternation bit (commit `06efa34`) |
| Pitch env | Current UI uses the full DCO 8-stage editor. The earlier one-shot LEVEL/RATE/DIR strips remain only in the automatic legacy page and APVTS for compatibility (commit `6737a52`) |
| PANIC button | Hard cut — instant silence, no release tail (commit `6ce9559`); MIDI CC 120 = hard cut, CC 123 = soft release |
| Real-time param response | Held notes respond to knob changes (patch re-read every block). Processor-level legacy mode transitions explicitly start the new contour on live voices; regression-tested in both directions |
| Voice lifecycle / output gain | Explicit program, session-restore, and sysex loads hard-cut old voices instead of forwarding a wholesale new patch into them. Mixed ADSR/env8 targets start and release the paths rendering uses. Held-note gain ignores release tails, silence restores unity gain, and held-polyphony compensation remains active |
| State persistence | Full patch state via APVTS + `env8` ValueTree node, including the legacy mode flag used for automatic page selection; EXPAND is UI-only and not persisted |
| Preset selection | Clickable dropdown groups 16 stable HW indexes followed by user presets under bank headings; LCD shows active bank/tags; menu, previous/next, INIT and host selection stay synchronized |
| User preset library | SAVE captures Name/Bank/Tags-label and writes full APVTS + env8 XML to `~/Library/Application Support/CZ101/Presets`; exact Name + Bank user matches overwrite, either different half creates a new file, HW matches are rejected; atomic writes and filename-collision protection |
| UI | Charcoal/Casio-blue/bright yellow-green LCD lettering with original green traces, 3 panels + keyboard, full-width L1/L2/MIX waveform inspector and promoted six-envelope editor. Solo inspector views use independent per-line DCW (with a MUTED label when routing mutes that line); MIX respects line-select routing and `1+1'` sharing. Current layout has 24 strips in clean 960x600 rows; EXPAND gives the editor the full body; `1+1'` locks editing to shared line 1 |
| Envelope layout | EXPAND/COLLAPSE is a UI-only full-body toggle passed explicitly to the editor, so normal layouts stay compact even at 1700x1000. PROTO is removed; 22 earlier timing renders plus 8 final rotary/LCD-ink renders were checked at 960x600, 1180x720, and 1700x1000, including release, instant, and extreme fixtures; 7 additional LCD-contrast renders checked in compact, expanded, legacy, and extreme/instant layouts |

### MAME validation scores (all-16, 40 kHz, C4, 1.5 s notes)

The capture, engine-render, and correlation tools plus exact commands are in
`tools/mame/README.md`; generated WAVs remain outside the repo.

Repo-local workflow verified 2026-12-25: the 55-second MAME capture logged all
16 note-ons, and the new renderer was byte-identical to all 16 previous engine
renders. A fresh capture gave Brass Ens 1 0.9993, Synth. Bass 0.9147, and Steel
Drum 0.2579 in the comparator. Fresh MAME captures are not byte-identical, so
these scores are diagnostic rather than golden-file assertions.

Elec. Piano 1.0000, Funky Clavi. 0.9999, Brass Ens 2 0.9998, Brass Ens 1
0.9994, String Ens 1 0.9986, Fantastic Sound 0.9983, Carillon 0.9975,
Fantastic Piano 0.9964, Vibraphone 0.9943, Crispy Xylophone 0.9931,
Elec. Organ 0.9903, Fantastic Sound 2 0.9882, Trumpet 0.9869,
Synth. Strings 0.9774 — then two settled deviations:

- **Synth. Bass 0.9146** — DECIDED: keep the correct envelope model. MAME
  loses the DCW step-arrival interrupt when it collides with the DCA IRQ
  (edge-sensitive INT1); probably a MAME artifact, not hardware behavior.
  Do not emulate the IRQ-loss rule. Settle only with a real recording.
- **Steel Drum 0.2620** — inherent: the preset's pitch-mod noise source
  uses MAME's global PRNG (a placeholder, not a hardware model). Our white
  noise has the same distribution, different sequence. Unmatchable without
  fitting to the emulator.

Correct preset names (manual order = ROM order): Brass Ens 1, Trumpet,
Fantastic Piano, String Ens 1, Elec. Piano, Elec. Organ, Fantastic Sound,
Synth. Bass, Brass Ens 2, Vibraphone, Crispy Xylophone, Synth. Strings,
Funky Clavi., Carillon, Fantastic Sound 2, Steel Drum.

## Architecture Map

```
src/dsp/            engine, plain C++ (no JUCE), unit tested
                    Patch.h (parameter model + pitchmath helpers),
                    Upd933Oscillator, PhaseDistortionOscillator,
                    EnvelopeGenerator (ADSR), EnvelopeGenerator8 (8-stage),
                    Voice, SynthEngine, Chorus, Lfo, WhiteNoise
src/                JUCE glue: Parameters (APVTS; paramInfo table is indexed
                    by pid enum — enum and table MUST stay in sync),
                    PresetManager (16 embedded ROM programs plus the per-user
                    .cz101preset XML library; bank/tags are plugin metadata,
                    not sysex fields; full APVTS/env8 user-state restore),
                    PluginProcessor, PluginEditor, SysexParser, SysexWriter
src/ui/             LookAndFeel, Controls (SectionPanel, ParameterStrip),
                    LegendButton (buttons + bank-grouped ProgramSelector),
                    ScopeComponent, WaveformDisplay, DcaEnvelopeDisplay
                    (automatic legacy page only), Envelope8Renderer,
                    Envelope8Editor (promoted six-target step-cell page)
tests/              cz101_tests (DSP + plugin layer + headless editor tests),
                    upd933_mame_compare, mame_chip_compare
tools/              render.cpp, screenshot.cpp, mame/ (all-16 Lua capture,
                    engine renderer, correlation comparator, exact workflow)
docs/               HANDOFF.md (current state), COMMERCIAL.md (release risks),
                    UI_DIRECTION.md (proposed views), PLAN_CONTROL_FIDELITY.md
                    and REPO_STATE.md (archived history), reference/ (manuals,
                    sysex specs, ROM)
```

Key mechanisms:
- `processBlock` calls `Parameters::readPatch` + `engine.setPatch` EVERY
  block — knob changes reach held notes with no listener wiring. The
  parameter-listener lists in the processor exist ONLY for the 8-stage
  auto-disable logic in `parameterChanged`.
- Wholesale patch loads are different from panel edits: `setCurrentProgram`,
  valid `setStateInformation`, and successful editor sysex import call `panic()`
  before applying the new state. The atomic request is consumed at the next
  `processBlock`, cutting held notes and release tails before the new patch is
  rendered. Ordinary `Parameters::applyPatch`/knob edits do not call `panic()`.
- `CZ101Processor::setEnvelopeMode` writes `env8.use8Stage` for compatibility.
  The editor no longer calls it from a button: current pages follow the flag,
  and legacy ADSR state opens its old page automatically. Explicitly selecting
  8-Stage through the processor API still re-enables all six nodes.
  `Envelope8Editor` edits those same nodes, not a parallel preset representation.
  These controls are not host-automatable APVTS params.
- `Voice::start()` resets all generators on a reused voice, then starts each
  DCA/DCW/DCO target through the same master-flag + per-target-enabled path that
  `renderInto()` and `isActive()` use. `Voice::release()` releases every ADSR and
  env8 generator (inactive ones no-op), so a previously selected path cannot stay
  frozen. `SynthEngine::noteOff` matches held notes without an `isActive()` gate;
  `allNotesOff()` covers active or held voices.
- `Voice::setPatch` still detects a master-mode change on a live voice and starts
  the newly selected generator path; `SynthEngine::setPatch` also forwards to held
  voices whose old envelope became idle. This preserves ordinary live edits and
  compatibility mode switches; it is not used as a preset-load cut.
- Output polyphony gain uses held-voice count while any note is held, so release
  tails do not duck new notes. With nothing held it uses active release-tail count;
  with no active voices the target is unity rather than zero. `prepare`, `reset`,
  and `panic` restore neutral gain history. Raw MAME-comparison mode is unchanged.
- Message-thread → audio-thread signals (PANIC) go through an
  `std::atomic<bool>` consumed at the top of `processBlock`. Never touch
  `engine` from the message thread.
- `patchesEqual` (tests) + `factory_presets_survive_the_plugin_parameter_
  round_trip` guard every sound-affecting Patch field through the
  parse → applyPatch → readPatch path. Any new Patch field MUST be added
  to both, or presets silently lose it in the plugin path (this exact bug
  happened with wave2 alternation, commit `ba782a8`).
- User presets are separate from the immutable `factoryPrograms()` vector.
  HW indexes remain 0-15 and user indexes are appended. `saveUserPreset`
  writes complete APVTS state as `.cz101preset` XML; user `loadProgram` uses
  `preset.state.createCopy()` before `replaceState` with the same
  `isLoadingPreset` listener guard as session restore. The deep copy is
  mandatory: ValueTree's ordinary copy constructor shares the live tree and
  would let edits mutate the file-backed snapshot. Name + Bank is exact after
  trimming (case-sensitive), tags are not identity, blank bank becomes `User`,
  and HW name/bank matches are rejected. Exact user matches replace atomically;
  sanitized filename collisions choose a nonexistent sibling rather than
  overwriting another identity.
- Session-only `currentPresetName`/`currentPresetBank` properties synchronize
  the selected index after `setStateInformation`; they are removed from preset
  files. Unresolved identities never positional-clamp into another user preset:
  `selectionValid` becomes false, the selector shows UNMATCHED LIVE STATE, and
  SAVE starts with a blank name. The dropdown guard explicitly permits index 0
  while unmatched so the first HW preset remains selectable. The marker is retained for recovery if the file
  reappears. Sysex import calls `markSelectionUnmatched()` and clears that marker
  so an imported sound cannot inherit the previous preset's overwrite identity.
  Delayed LOAD/SAVE/EXPORT button resets use `Component::SafePointer`.
  External edits are rescanned before saving and on editor construction, but
  already-open selectors do not continuously watch Finder/other-instance changes.

## Key Hardware Facts (verified — do not re-derive)

- Chip tuning: A4 = note 62 = 442 Hz; chip note = MIDI − 7; pitch word 7.9
  fixed (NOTE_SHIFT = 9); phase counters zeroed at note-on.
- Line select (PFLAG LS): `00=1`, `01=2`, `10=1+1'`, `11=1+2'`; plugin indexes
  0-3 match those modes. Single modes solo their line. `1+1'` shares line 1's
  wave/window/envelope data with the detuned second line; `1+2'` uses independent
  line data and is the default. The apostrophe is part of Casio's notation.
- Volume: no per-line level exists. Gain = 2^(13i/511 − 12) from the DCA
  envelope current value only (chip-exact, tested over 512 steps).
- Detune (patch bytes 1-3): byte1 bit0 = polarity; byte3 = oct*12+note
  (&0x7F); byte2 = serialise(fine)<<2 with serialise(L) = L+(L>15)+(L>30)+
  (L>45), inverse convert(S) = S−(S>15)−(S>31)−(S>47). Serialized values
  16/32/48 never occur. Audio = sign*(byte3 + byte2/256) semitones.
- DCO envelope LEVEL (UI 0-99) → pitch offset: below 64 fine units
  (level/16 semitones, 6.25 cents each); from 64 coarse units
  ((level−60)*2 semitones, so 66 = +1 octave, 72 = +2). Stored byte:
  u<64 ? u : u+4, bit 6 = coarse flag. RATE 0-99 is a slope angle:
  0 = slow/flat, 99 = fast/vertical (same for all envelopes).
- Patch layout (128 bytes) and envelope byte offsets: see `SysexParser.cpp`,
  `Patch.h` and `docs/reference/`; level byte bit7 = sustain marker, rate byte
  bit7 = direction. `PLAN_CONTROL_FIDELITY.md` is archived history.
- Waveform word: wave1 = bits 7-5, wave2 code = bits 4-2, wave2Present =
  bit 1, window = bit 0 + byte15 bits 7-6; modulation bits byte15 5-2
  (ring 0x20, PM 0x10, noise-src 0x08, mute 0x04).

## Known Limitations / Deviations (documented, decided)

1. **Pitch env** (`6737a52`): the earlier one-shot LEVEL/RATE/DIR knobs had
   hardware value semantics but a simplified sweep. They are now hidden from
   current sessions; the promoted full DCO 8-stage editor is the current UI.
   The old parameters remain in the automatic legacy page and APVTS.
2. **~~Wave2 alternation had no UI knob~~ RESOLVED** (`06efa34`).
3. **Raw chip cases / window functions**: all 8 raw waveform cases and 8 windows
   are exposed, including undocumented silent case 3 and double-pulse case 7.
   Window bits are encoded in patch bytes 14-15; this is broader than the
   documented front-panel set, and combination rules are not fully enforced.
4. **modLevel/noiseLevel** expose 0-99 although hardware uses on/off bits
   per line. MOD uses fixed ring gain for any nonzero paired-line uPD933 value;
   continuous ring depth applies only in mathematical mode. NOISE has continuous
   depth in both modes: uPD933 paired lines scale random pitch jumps every 8 samples by
   `(level/99)^1.5` (99 preserves +32 semitones), while mathematical mode adds
   scaled white noise. Single-line modes remain unmodulated. Plugin presets retain
   both values; `.syx` export is on/off and ring takes precedence over noise.
   **dcaVelocity** — CZ-101 has no velocity (extension). **chorus/outputLevel** —
   no chorus on hardware; volume is a physical knob (extensions).
5. **Resonance toggle** — hardware carries resonance in waveforms 6-8
   (extension). Hardware UI combination rules (FIRST 6-8 restrict SECOND)
   are not enforced.
6. **Missing hardware performance functions**: Tone Mix, Solo, Key
   Transpose, Compare/Recall paradigm (host DAW covers most).
7. **~~Hand-made presets~~ REMOVED** (2026-12-24): the 19 baseline-plugin
   approximations (tuned for the old simplified engine, never validated,
   misleading names) are gone; the embedded factory list is the 16 real HW
   presets, with user presets stored separately.
8. **Envelope editor automation**: the Rate/Level controls are plugin-side
   ValueTree controls, not host-automatable parameters. The legacy mode flag is
   retained only for automatic old-session page selection; there is no UI mode
   toggle. Processor-level mode switches restart the selected contour on live
   voices as a compatibility convenience, not claimed hardware behavior. ADSR
   and the mode flag are not CZ-101 sysex fields; Export .syx serializes stored
   env8 data, while user-preset SAVE stores the complete APVTS state.
9. **Preset-library edge cases**: Name + Bank matching is case-sensitive after
   trimming. Duplicate identities use the first sorted file and later duplicates
   are ignored; corrupt/version-mismatched files are skipped silently. There is
   no delete/rename UI or continuous folder watch. Host program queries and
   library mutation are expected to stay on the message thread; cross-thread
   locking is not currently provided. An unmatched live state can still report
   host index 0 for compatibility while the selector correctly shows no match.

10. **Waveform inspector scope**: section 1 is a static diagnostic preview, not
    live audio or a complete voice render. It uses a fixed ~187.5 Hz, shows only
    the first cycle, peak-normalizes the plot, and omits key follow, odd-cycle
    WAVE 2 alternation, DCA/DCO, detune, modulation, chorus, and output processing.
    L1/L2 are solo inspection views even when patch routing mutes that line;
    MIX alone applies line-select muting/sharing. Legacy preview DCW uses
    `dcwValue + (dcwEnd-dcwValue) * dcwSustain/99`. At the minimum legacy layout
    the preview hides rather than overlap compatibility controls.
11. **~~Mixed-envelope `Voice::start()` / release issue~~ RESOLVED** (2026-12-26):
    startup was previously keyed on `use8StageEnvelopes && dcaEnv8.enabled`, while
    rendering selected DCA/DCW paths independently; `release()` branched on the
    master flag alone. Mixed states reachable through ADSR auto-disable could
    therefore leave DCW unstarted or an ADSR DCA sustaining forever. Startup now
    mirrors each render path, reused voices reset all generators, note-off releases
    every path, and regressions cover both mixed DCA/DCW directions plus note-off.

12. **Time-based envelope graph scope**: finite segments share one exact duration
    scale (82% of the plot when a sustain is present). The effective sustain hold
    is an explicitly non-timed 18% gap, not a fake duration. Post-sustain release
    segments are timed and dashed. `EARLY OFF>END` marks note-off before sustain
    arrival, but an arbitrary mid-segment early-release fall is not drawn as a
    second fixed-width path. Y remains in edited UI-level units, so DCO coarse
    target jumps affect time rather than receiving a new Y scale. Sub-pixel
    segments remain editable through step cells and the selected-time label.
13. **Pre-existing engine-status threading**: `SynthEngine::status` is a plain
    struct written on the audio thread and read by UI timers. `ScopeComponent`
    already read it this way; the new key-follow graph also reads `lastNote`.
    This was not redesigned incidentally in the timing task. An atomic status
    snapshot is a separate follow-up if thread-sanitizer cleanliness is required.
14. **Sysex export limitations**: vibrato delay/rate/depth use simplified
    single-byte encoding (`src/SysexWriter.h`). Plugin round-trip is tested, but
    real-hardware compatibility of those exported fields is not guaranteed.
    MOD/NOISE export is on/off, with ring taking precedence and omitting noise
    when both are enabled; continuous values are retained only in plugin presets.

## Working-tree Change Log (history — not current state)

Entries below retain their original test counts, hashes, and behavior descriptions;
older entries may be superseded and are not normalized. Use **Current State** and
**Known Limitations** above for current behavior, the newest install entry below
for current binary hashes, and **Next Steps** for current work.

- Added the time-based 8-stage envelope visualization. `EnvelopeGenerator8`
  now exposes `rateToMs()` and `computeTiming()`; both DSP `writeStep()` and the
  UI resolve targets/rates through the same `resolveStep()` helper. The formula
  computes ceil in the output-sample domain with the fractional increment
  `rate * 40000 / sampleRate`, including one-sample zero-distance/non-held and
  wrong-direction arrivals and zero samples only for an already-held target.
  Note-on stops at an effective sustain before END; release contains the
  post-sustain path. Early note-off before sustain is separately marked as a
  jump to END. DCA key-follow rate/clamps, DCW level/resonance/END behavior,
  DCO coarse targets, and sustain-at-END marked-versus-effective state are shared.
- `Envelope8Renderer` now consumes that timeline: finite widths are proportional
  to duration, ms/s and ON/REL labels are drawn, an effective sustain gets a
  non-timed 18% hold gap, post-sustain release is dashed, and extreme/sub-pixel
  segments retain selected-step labels and step-cell editing. Y stays in UI-level
  units. `Envelope8Editor` and `DcaEnvelopeDisplay` pass last-note, host-sample-
  rate, and resonance context to drawing and hit-testing; repaint hashes include
  note, key follow, resonance, direction, and sample rate. Drawing and hit-testing
  share `plotArea()` and screen-space mapping; actual 0 ms segments get a 1.5 px
  priority radius without capturing neighboring nonzero sub-pixel segments.
- `CZ101Processor::prepareToPlay()` now calls `setRateAndBufferSizeDetails()` and
  drops its unused shadow sample-rate field. Previously the UI's `getSampleRate()`
  stayed at the base default and timing silently fell back to 40 kHz; screenshot
  verification at 48 kHz caught this. The processor regression and instant render
  now confirm the real host rate reaches the display.
- Timing work touched `src/dsp/EnvelopeGenerator8.h`,
  `src/ui/Envelope8Renderer.h`, `src/ui/Envelope8Editor.{h,cpp}`,
  `src/ui/DcaEnvelopeDisplay.{h,cpp}`, `src/PluginProcessor.{h,cpp}`,
  `tests/plugin_tests.cpp`, and `tools/screenshot.cpp`. Nine regressions bring
  the suite from 73 to 82, comparing displayed timing with actual DSP at 40,
  44.1, and 48 kHz plus sustain/release, mid-segment early release, key follow,
  resonance, wrong direction, zero distance, END-at-zero, and a 10,223,616-sample
  extreme DCO segment. Screenshot-only `--note=N` and `--env8-case` fixtures
  (`release`, `instant`, `extreme`, `sustain-end`, `keyfollow`) were added. `README.md` and
  `docs/UI_DIRECTION.md` document the contract and flags.
- Replaced section 1's duplicated left DCW envelope and reduced right preview
  with one full-width `WaveformDisplay` waveform inspector. L1/L2/MIX tabs are
  UI-only and default to MIX. L1/L2 solo their respective lines with independent
  effective DCW and a MUTED indicator when routing mutes the soloed line; MIX
  respects line-only routing and `1+1'` wave/window/DCW sharing. MATH mode renders
  shaped/gained L1 plus the L2 carrier; uPD933 mode uses the chip waveform path.
  Env8 held DCW now matches engine sustain/END behavior, firmware UI-to-stored
  quantization (`stored * 99/127`), resonance-wave END level 7, and disabled or
  legacy line-2 fallback to line 1. One patch snapshot drives both plot and label;
  hidden displays skip timer rendering and refresh when shown again.
- Inspector implementation touched `src/ui/WaveformDisplay.{h,cpp}`,
  `src/dsp/EnvelopeGenerator8.h` (UI helper only; generator behavior unchanged),
  `src/PluginEditor.{h,cpp}`, `tests/plugin_tests.cpp`, and `tools/screenshot.cpp`.
  `README.md` and `docs/UI_DIRECTION.md` document the inspector and screenshot
  flags. Six regressions bring the suite from 67 to 73 tests.
- Added a per-user preset library at `~/Library/Application Support/CZ101/Presets`
  using the existing Name/Bank/Tags metadata model selected by the user. SAVE
  opens a dialog for those fields (tags are the labels, e.g. HW); **Export .syx**
  remains available in that dialog and LOAD still imports sysex.
- `PresetManager` now scans `.cz101preset` XML files containing complete APVTS
  state, appends them after the 16 HW programs, restores them through a deep
  ValueTree copy with the APVTS listener guard, and rescan-before-save handles
  external library changes.
  Name + Bank alone controls overwrite: exact user matches replace atomically,
  either different half creates a new file, HW matches are rejected, and
  sanitized filename collisions never replace an unrelated identity.
- `CZ101Processor` exposes the combined host program count/names, accepts an
  optional preset directory, and restores the session's Name/Bank selection
  marker without reapplying the sound. `ProgramSelector` rebuilds its
  bank-grouped menu after saves, and editor construction rescans the library.
  Missing identities and sysex imports use the explicit unmatched state rather
  than inheriting another preset. HW entries remain read-only library data,
  while loading and tweaking them remains allowed as requested.
- Added isolated test storage through `CZ101_PRESET_DIR` plus temporary
  directories. New regressions cover full APVTS/env8 round trips, metadata,
  exact identity overwrite, either-half-different creation, HW rejection,
  filename collisions, user selector loading, load/navigate/reload snapshot
  isolation, session program-index restoration, editor-reopen external refresh,
  missing-file non-repointing/recovery, sysex-import identity clearing, and
  loading dropdown index 0 from the unmatched state. Suite is now 67/67.
- Audited the rendered section headings against the visible controls. The top
  panel still said `1 TONE / DCW / DCA` after its DCW/DCA fallback strips were
  hidden; it is now `1 TONE / WAVEFORMS`. `2 ENVELOPES` and
  `3 VIBRATO / MOD / TUNE` remain because they describe both the current and
  automatic-legacy pages. No layout, DSP, patch, or sysex behavior changed.
- Added root `AGENTS.md`, including the mandatory rule that every turn update
  `docs/HANDOFF.md` and any other used `handoff.md`, even without code changes.
- Promoted the accepted step-cell prototype into `src/ui/Envelope8Editor.{h,cpp}`
  and deleted `Envelope8EditorPrototype.{h,cpp}`. PROTO and the user-facing
  8-STAGE/ADSR button are gone. EXPAND/COLLAPSE remains UI-only and is not
  persisted. The editor keeps target/line tabs, eight R/L/direction/S/E cells,
  persistent graph, compact horizontal or expanded rotary inspectors, context
  menus, keyboard editing, and AFTER END/BYPASSED/shared-status cues.
- Current sessions hide 15 fallback-only DCA/DCW/DCO strips. DCA velocity moved
  to Mod/Tune because it affects both DSP paths. The current UI has 24 strips
  plus chorus/output; all 41 APVTS parameters and the 39 total strip components
  remain for compatibility. `layoutStrips` skips hidden strips, and Mod now uses
  two balanced eight-column rows at 960x600 with the detune quad together.
- Legacy sessions already saved with `env8.use8Stage=false` automatically open
  the old page; there is no mode button and no silent ADSR-to-8-stage migration.
  This UI promotion did not change DSP behavior, patch data, or sysex serialization.
- Replaced the shared red spot colors with Casio blue: accent `#2468a8`, dark
  accent `#173b63`, and button face `#1f4e79`. This covers buttons, value bars,
  graphs, selection cells, and keyboard overlays.
- Added `docs/COMMERCIAL.md` and refreshed `docs/UI_DIRECTION.md`, `README.md`,
  and this handoff. The overall Hardware/Editor split remains a proposal.
- Added `tools/mame/` with the final all-16 Lua capture, 40 kHz engine renderer,
  and correlation comparator. Added the `cz101_mame_render` CMake target and
  exact external MAME/ROM requirements in `tools/mame/README.md`. The inspected
  MAME 0.285 source tree was clean upstream `f379cd0`; no source tree or custom
  driver patch was copied into this repo.
- `FactoryProgram` carries `bank` + `tags`; all ROM presets use bank `HW Factory`
  and tags `HW`/`ROM`/`Factory`. `ProgramSelector` groups its menu under bank
  headings and paints bank/tags in the LCD. Item IDs remain program index + 1.
- Earlier uncommitted envelope work remains: six env8 nodes, processor-level
  `setEnvelopeMode` compatibility API, auto-disable listener for legacy host
  automation, and live-voice mode-transition handling in `Voice`/`SynthEngine`.
- Updated headless coverage for the single promoted editor, all six target/line
  pairs, keyboard/editing/layout behavior, absence of ADSR/PROTO buttons,
  automatic legacy-page restoration, and the blue palette. Later preset-library
  regressions bring the suite to 67/67.
  Current screenshot flags include `--tree`, `--env8-expanded`, `--wave-l1`,
  `--wave-l2`, `--wave-mix`, `--line-select=N`, and `--legacy`.

Final verification (2026-12-25 user preset library):
`cmake --build build-make --target CZ101_Standalone cz101_screenshot cz101_tests upd933_mame_compare mame_chip_compare -j8`
succeeded. `ctest --test-dir build-make --output-on-failure` passed 3/3 targets;
`cz101_tests` passed 67/67. Regressions prove full APVTS-state equivalence after
disk reload, exact Name + Bank user overwrite, new files when either identity
half differs, HW rejection without factory mutation, filename-collision
preservation, user selector loading, snapshot isolation across navigation,
session index restoration, editor-reopen external refresh, missing-file
non-repointing/recovery, sysex-import identity clearing, and dropdown index 0
loading from UNMATCHED. Fresh isolated-library renders
`/tmp/cz101-preset-ui-{960,1180}.png` were inspected with no layout regression.
`git diff --check` passes. Independent read-only reviews identified state
aliasing, stale-identity fallback, and unmatched-index-0 issues; all were fixed
with regressions, and the final focused review confirmed the last fix.

Full rebuild/install (2026-12-26): `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and installed
`~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` and
`~/Library/Audio/Plug-Ins/Components/CZ101.component`; only the expected ad-hoc
codesigning warnings appeared, and both installed bundles pass
`codesign --verify --strict`. `ctest --test-dir build-make --output-on-failure`
passed 3/3 targets and the direct `cz101_tests` run passed 67/67. `cmp` confirmed
both installed `Contents/MacOS/CZ101` binaries are byte-identical to the fresh
build. VST3 SHA-256:
`425777b3a5a2939c0a3127dbb637f88492be9fb6632cd1d2d82c99d932242c17`;
AU SHA-256: `9589a88ceb7bf42fecd483795c57cadda9f201876873ab193a1254f38e2f8606`.
`git diff --check` passes. That rebuild/install turn changed only
`docs/HANDOFF.md`; no source, DSP, or preset data changed. Current Standalone is
built at `build-make/CZ101_artefacts/Release/Standalone/CZ101.app` with no
separate install step. Interactive SAVE-dialog and Bitwig validation remain
outstanding. No commit was created.

Documentation-only follow-up (2026-12-26): root `AGENTS.md` now explicitly
requires a full `cmake --build build-make -j8` rebuild+install after every change
affecting the plugin binary/resources, with installed-binary verification before
claiming availability in Bitwig. Targeted Standalone/screenshot/test builds are
explicitly called out as non-installing; documentation-only changes are exempt.
This turn changed only `AGENTS.md` and `docs/HANDOFF.md`. No plugin
source/resources changed, so no rebuild/install or tests were run for this edit;
the previous verified install remains current. Verification: documentation
read-back and `git diff --check`. Next step remains interactive Bitwig validation
of the installed user-preset library. No commit was created.

Documentation-only UI clarification (2026-12-26): the bottom display in section
1 is one `WaveformDisplay` split 45/55. The left pane shows DCW amount over time:
in current 8-stage mode it is the line-1 `dcw` Rate/Level contour with step
numbers, sustain/end markers, and interactive step editing; legacy sessions show
the ADSR-style DCW fallback. The right pane is a simplified static one-cycle
waveform preview at sustain-step DCW (end-step if no sustain), summing preview
oscillators for lines 1+2 in uPD933 mode; it is not live audio or a complete voice
render. The separate top-right `ScopeComponent` shows the latest 50 ms of actual
output plus voice count and last DCW. Traced through `PluginEditor.cpp`,
`WaveformDisplay.{h,cpp}`, `Envelope8Renderer.h`, and `ScopeComponent.cpp`.
This turn changed only `docs/HANDOFF.md`; no build/install or tests were run.
Next step remains interactive Bitwig validation. No commit was created.

Per-line DCW follow-up (2026-12-26): the previous UI clarification needs an
important qualification—the section 1 display is not faithful when line DCWs
differ. `Voice.cpp` computes independent `amount1`/`amount2` and passes separate
`dcwNorm1`/`dcwNorm2` to the chip. Line 2 falls back to line 1 only for legacy or
disabled line-2 envelopes; `1+1'` explicitly copies line-1 envelopes to line 2.
In contrast, `WaveformDisplay.cpp` reads only line-1 `dcwEnv8`, derives one DCW
value, and passes the same `dcwNorm` to both preview oscillators. It does not read
`dcwEnv8Line2` and also does not respect line-select muting in its mixed preview.
Thus the DSP behavior is independent as expected; the UI preview is simplified
and potentially misleading. Recommended fix: an L1/L2 selector synchronized with
`Envelope8Editor`, showing the selected line's envelope and waveform, with `1+1'`
showing shared line-1 behavior. A dual-line/mixed alternative must use independent
DCW values and respect line-select muting. This turn changed only
`docs/HANDOFF.md`; verification was source inspection and `git diff --check`, with
no build/install or tests run. Recommended next step is the per-line UI correction,
followed by the mandatory full rebuild+install and screenshot/regression checks.
No commit was created.

UI redundancy follow-up (2026-12-26): the user correctly observed that the lower
`Envelope8Editor` already provides a persistent graph and step editing for the
currently selected DCA/DCW/DCO target and L1/L2 line (`Envelope8Editor.cpp:97`,
`:583`, `:625`). Section 1's left pane adds only an always-visible line-1 DCW
reference while the lower editor shows another target/line; it is redundant when
DCW L1 is selected below and is not a unique per-line capability. The distinct
displays are the lower selected-envelope editor, section 1's right static
waveform preview, and the top-right live output scope. This supersedes the earlier
recommendation to add another synchronized L1/L2 selector to section 1. Preferred
simplification: remove the left duplicate and either remove the whole section 1
display or retain a full-width waveform preview with explicit L1/L2/MIX behavior,
independent per-line DCW values, and line-select muting. If the paired
envelope-to-waveform explanation is considered valuable, retain the pair with an
explicit selected line instead. This turn changed only `docs/HANDOFF.md`;
verification was source inspection and `git diff --check`, with no build/install
or tests run. Next step is to choose the simplification before UI implementation;
any plugin change then requires the mandatory full rebuild+install. No commit was
created.

Terminology clarification (2026-12-26): “explicit L1/L2/MIX behavior and correct
independent DCW handling” was a proposal, not current functionality. L1/L2/MIX
would be a display-view selector, separate from the hardware `lineSelect` routing
control. L1 would solo the line-1 preview using `dcwEnv8`; L2 would solo line 2
using `dcwEnv8Line2`; MIX would show the combined preview while respecting the
patch's line routing. Correct DCW handling means using each line's own sustain/end
value: for example, DCW1=20 and DCW2=80 gives L1 at 20, L2 at 80, and a `1+2'`
MIX of line1@20 plus line2@80—not both at 20 as the current display does.
Exceptions must mirror `Voice.cpp`: `1+1'` shares line-1 envelope/wave data,
legacy or disabled line-2 envelopes fall back to line-1 DCW, and line-only modes
mute the appropriate line in MIX. Solo inspection of a muted line could remain
available with a muted indicator, but that UI semantic has not been decided.
This would remain a static sustain/end-point preview, not a live scope or complete
voice render. This turn changed only `docs/HANDOFF.md`; no build/install or tests
were run. Next step is choosing whether to keep a preview and its exact solo/mute
semantics before implementation. No commit was created.

Full-width waveform inspector verification (2026-12-26): the old section-1
left envelope pane is removed; the lower `Envelope8Editor` remains the envelope
visualization/editor. The new inspector's sustain rule holds only when
`0 <= sustainStep < endStep`; otherwise END applies stored level 0, or stored
level 7 for resonance waves. `sustainStep == endStep` therefore does not sustain.
Firmware UI-to-stored quantization is applied and effective UI DCW is
`stored * 99/127`; resonance detection matches `Voice` (wave 6 or alternating
wave 6). Direct `EnvelopeGenerator8` comparisons and bit-identical quantization
across all 128 stored levels were reviewed. An independent read-only review
initially caught an incorrect raw-END-level rule; after correction, follow-up
review reported no new issues in the changed regions. The reviewer could not
execute shell commands, so the main agent ran the builds/tests.

All 12 final headless renders were inspected at 960x600 and 1180x720: L1, L2,
MIX, shared/independent routing, muted solo, line-only MIX, expanded editor,
and legacy layouts. No overlap or clipping remained. Evidence and hashes are in
`build-make/visual-evidence/visual-evidence.json` (build artifact, not source).
Manual integrity verification passed for 9 source hashes, 14 image hashes, and
12 viewport dimensions. The optional integrity script returned `ok:false`
because it accepts only web/iOS/Android platforms and rejects nonempty
unresolved checks; this macOS-native receipt intentionally retains unresolved
Bitwig/preview limitations. Do not represent that optional script as passing.

Final full rebuild/install: `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and installed both
`~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` and
`~/Library/Audio/Plug-Ins/Components/CZ101.component`; only the existing ad-hoc
codesignature messages appeared. `ctest --test-dir build-make --output-on-failure`
passed 3/3 and direct `build-make/tests/cz101_tests` passed 73/73 with 0 failed
checks. `cmp` confirmed both installed `Contents/MacOS/CZ101` binaries are
byte-identical to the fresh build. VST3 SHA-256:
`0b7b1b8ec7285f5f50d8eaad42a7f090f970dfd565308ae20cda2608f8fc941f`;
AU SHA-256: `16495764f14087133eac0dc03cafcdeac17a46f03092b173247aa678c638b9ff`.
Both installed bundles pass `codesign --verify --strict --verbose=2`, and
`git diff --check` passes. The existing unrelated warning at
`tests/dsp_tests.cpp:579` (`unused variable 'patch'`) remains. No source changed
after the evidence captures. Interactive Bitwig validation remains outstanding;
no commit was created.

CLI command clarification (2026-12-26): the user entered `/agents list`. The
Vibe CLI built-in is `/agent` (singular), which lists agent profiles;
`/agent <name>` switches the session to one. `/agents list` is not a built-in
Vibe CLI command. This turn changed only `docs/HANDOFF.md`; no plugin code or
resources changed, so no rebuild/install or tests were run. The previous
verified install remains current, interactive Bitwig validation remains the
next project step, and no commit was created.

Time-based envelope verification (2026-12-26): 22 PNGs in
`build-make/timing-evidence/` were inspected at 960x600 and 1180x720, covering
compact, expanded, and legacy layouts plus release, instant, extreme-duration,
sustain-at-END, and key-follow fixtures. No new overlap or clipping was found.
After the review-driven hit-test refactor, all 22 regenerated files in
`build-make/timing-evidence-final/` were byte-identical to the inspected set.
The instant fixture confirmed 0.021 ms steps and 0.17 ms total at 48 kHz after
the processor sample-rate fix. Independent reviews confirmed the output-domain
formula and override ordering, then identified early-release and hit-testing
gaps. Fixes include shared draw/hit-test plot mapping, a 1.5 px radius only for
actual 0 ms segments, real in-plot boundary regressions, and fractional
mid-segment release checks at three sample rates. The final focused re-review
reported no remaining blockers; the reviewer could not execute shell commands,
so the main agent ran the 82/82 suite, renders, full build/install, and binary
checks recorded here.

Time-based envelope full rebuild/install: `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 at 2026-12-26T12:18Z
and installed both plugin bundles; only the existing ad-hoc codesignature
messages appeared. `ctest --test-dir build-make --output-on-failure` passed 3/3
and direct `build-make/tests/cz101_tests` passed 82/82 with 0 failed checks.
`cmp` confirmed both installed `Contents/MacOS/CZ101` binaries are byte-identical
to the fresh build. VST3 SHA-256:
`6322ae3d22f7984c941b0d018b41b838d39f1c3b87d146c663dc8959360181e3`;
AU SHA-256: `7ca90641e0a60c559218f47f997f88ae3926e6c87c82420221edc9d36fd28b21`.
Both installed bundles pass `codesign --verify --strict --verbose=2`. The existing
unrelated warning at `tests/dsp_tests.cpp:579` (`unused variable 'patch'`) remains.
Only documentation changed after the build. Interactive Bitwig validation remains
outstanding; no commit was created.

Install status recheck (2026-12-26): the user asked whether the previous turn
rebuilt and installed the plugin. No rebuild was run during this
documentation-only status turn. `shasum -a 256` reconfirmed that both installed
`Contents/MacOS/CZ101` executables still have the exact VST3/AU hashes recorded
above, and `codesign --verify --strict --verbose=2` passed both installed bundles.
This recheck did not relaunch Bitwig or perform interactive host validation.

Compact rotary editor follow-up (2026-12-26): Rate/Level now use
`RotaryHorizontalVerticalDrag` with value boxes below in both compact and EXPAND
layouts. Compact places the two knobs beside Direction and retains typed values
and double-click-to-zero. `CZ101Editor` passes its actual EXPAND state through
`Envelope8Editor::setExpanded()` instead of inferring layout from height; this
fixes the normal 1700x1000 layout, where the old threshold reduced the knobs to
3-pixel-high remnants. `Envelope8Renderer` now draws segment times, HOLD,
selected-time, EARLY OFF>END, and ON/REL/TOTAL indicators with the existing
Casio LCD ink (`colours::lcdText`); blue selection markers are unchanged.
Files changed: `src/ui/Envelope8Editor.{h,cpp}`, `src/PluginEditor.cpp`,
`src/ui/Envelope8Renderer.h`, `tests/plugin_tests.cpp`, `README.md`,
`docs/UI_DIRECTION.md`, and this handoff. No DSP, patch, preset, or sysex behavior
changed. Regressions check rotary style, value-box placement, minimum control
height, and separation from Direction in compact, expanded, collapsed, and
maximum-size normal layouts.

Final UI evidence is in `build-make/knob-ui-final/`: eight PNGs covering normal
and EXPAND layouts at 960x600, 1180x720, and 1700x1000, plus compact extreme and
instant fixtures. Seven final files were byte-identical to the preceding
inspected set; the changed normal-1700 render was inspected separately. The
inspected renders show both knobs and their value boxes without overlap or
clipping, and the small graph indicators use LCD ink rather than blue.

Compact rotary editor full rebuild/install: `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and installed both
bundles; the log is `build-make/knob-ui-final/full-build.log`. Verification
completed at 2026-12-26T12:31:40Z. Direct `build-make/tests/cz101_tests` passed
82/82 with 0 failed checks after the final code change, and
`ctest --test-dir build-make --output-on-failure` passed 3/3 after the full build.
`git diff --check` passed. `cmp` confirmed both installed `Contents/MacOS/CZ101`
executables are byte-identical to the fresh build. VST3 SHA-256:
`ca94de6afb8d93d85bf85b9c019ac19bb6b93c6f9f75aa81bdb411141aaa1533`;
AU SHA-256: `1c85cdad6dabc2d9b10f9d614472108df6f8fc0eeac424bb868053c4d6631f86`.
Both installed bundles pass `codesign --verify --strict --verbose=2`. Only
documentation changed after this build. Interactive Bitwig validation remains
outstanding; no commit was created.

Segment-width/Level explanation follow-up: the user asked why changing LEVEL
changes segment widths. This is intentional hardware behavior, not a rendering
bug. RATE is a slope, not an independent duration: `rateToMs()` computes
`ceil(distance / increment)` in output samples, so a larger level distance takes
longer at the same rate. Editing one step also changes the starting level of the
following segment, affecting both adjacent durations. Additionally, the renderer
normalizes all finite segments to 82% of the plot when a sustain hold is shown,
or 100% otherwise; changing total duration therefore rescales the other segment
widths even when their own durations are unchanged. The ms/s labels show the
actual shared-DSP durations. This turn was explanation/documentation only: no
code changed, no tests or rebuild were run, and the latest verified install
remains current. Interactive Bitwig validation is still outstanding.

Noise-slider explanation follow-up (pre-change history; superseded below): the UI exposes `noise_level` as 0-99 (0 is
OFF), but its behavior depends on oscillator mode. In default uPD933 mode, any
nonzero value sets modulation bits 0x18; values 1-99 therefore have the same
depth. In paired line modes (`1+1'` or `1+2'`), a per-voice white-noise source
randomly selects 0 or +32 semitones every 8 samples and applies that offset to
the modulated line-2 voice. Single-line modes force modulation off, so the
slider has no effect there. In mathematical mode, the slider instead adds white
noise directly with gain `0.3 * (level/99)^1.5`, scaled by the smoothed line-1
DCA gain. Real hardware has an on/off NOISE function, not a continuous level;
the continuous mathematical-mode behavior is an extension. This turn was
explanation/documentation only: no code changed, no tests or rebuild were run,
and the latest verified install remains current.

The user then confirmed that the slider behaves as on/off despite its 0-99
readout (pre-change history; superseded below). That numeric presentation is misleading in default uPD933 mode: only
zero versus nonzero matters there. No fix has been requested or implemented yet.
The design choice is between a hardware-faithful OFF/ON control for uPD933 and
deliberately making 1-99 control depth as a plugin extension; the latter would
require a defined modulation/noise-depth model rather than the current fixed
0/+32-semitone random pitch jumps.

Continuous uPD933 noise depth (2026-12-26): the user chose the continuous-depth
extension. `Voice::renderInto()` now multiplies the random positive pitch jump by
the existing `mixGain(noiseLevel)` curve, so paired-line uPD933 mode produces
`0 or +32 * (level/99)^1.5` semitones every 8 samples. Thus 1 is about 0.0325
semitones, 50 about 11.486, and 99 exactly preserves the former +32 maximum.
Single-line modes remain unmodulated, and mathematical-mode additive noise is
unchanged. Existing user presets with intermediate values intentionally change
sound; plugin presets retain the new depth, while `.syx` remains on/off only.
Files changed: `src/dsp/Voice.{cpp,h}`, `tests/dsp_tests.cpp`, `README.md`,
`docs/UI_DIRECTION.md`, and this handoff.

The new `engine_upd933_noise_slider_scales_pitch_modulation_depth` regression
checks distinct OFF/low/mid/high renders, deterministic output, and unchanged
single-line routing. Direct `build-make/tests/cz101_tests` passed 83/83 with 0
failed checks. All 16 ROM factory-preset WAVs rendered before the change in
`build-make/noise-depth-before/` and afterward in `build-make/noise-depth-after/`
are byte-identical, proving that level-99 factory behavior did not change.

Continuous noise-depth full rebuild/install: `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and installed both
bundles; the log is `build-make/noise-depth-after/full-build.log`. Verification
completed at 2026-12-26T12:56:32Z. `ctest --test-dir build-make
--output-on-failure` passed 3/3 and `git diff --check` passed. `cmp` confirmed
both installed `Contents/MacOS/CZ101` executables match the fresh build. VST3
SHA-256: `645a64dcdccc22e5f494ac6a7f262506d1e7728728e41507516edf6de2839f1b`;
AU SHA-256: `5dc5689b9156742168a87f86506552e58aeb47b1f97455f0deadf236833f9c82`.
Both installed bundles pass `codesign --verify --strict --verbose=2`. The existing
unrelated unused-variable warning moved to `tests/dsp_tests.cpp:619`. Only
documentation changed after this build. Interactive Bitwig validation, including
audible NOISE-depth tweaks, remains outstanding; no commit was created.

Documentation audit (2026-12-26): an independent read-only audit plus direct
source comparison corrected the README layout, MATH volume description, raw chip
wave names, MOD/NOISE behavior, sysex export limitations, and diagnostic-test
guidance; removed the resolved 960x600 overlap from `docs/COMMERCIAL.md`; fixed
the 264-byte sysex map, reference-file inventory, and raw-case/window documentation
in `docs/reference/README.md`; and clarified `tools/mame/README.md`. The handoff
now distinguishes fixed uPD933 MOD from continuous NOISE, documents window bits
and ring-over-noise export precedence, and marks the working-tree log as history.
`PLAN_CONTROL_FIDELITY.md` and `REPO_STATE.md` were already marked archived.
Audit files changed: `README.md`, `docs/COMMERCIAL.md`, `docs/UI_DIRECTION.md`,
`docs/reference/README.md`, `tools/mame/README.md`, this handoff, and comment-only
corrections in `tests/mame_chip_compare.cpp` and `tests/dsp_tests.cpp`.

Audit verification: all local Markdown links resolve, documentation consistency
assertions and `git diff --check` passed, direct tests passed 83/83 at audit time,
and `upd933_mame_compare` reported 182,784 checks with 0 errors. The diagnostic
`mame_chip_compare` reported 23 passed / 0 low-correlation and exited 0; its log is
`build-make/documentation-audit-mame-chip.log`. Installed binaries still matched
the then-current build. No plugin rebuild was needed for the documentation-only
audit; the LCD change below required a new build.

Bright LCD lettering (2026-12-26): `colours::lcdText` is now bright Casio
yellow-green `#c0f760`; `colours::lcdTrace` preserves the original `#70d890` for
waveforms, fills, and the preset arrow. Secondary lettering uses 95% opacity and
small graph labels 90%, replacing dim 55-70% text. Updated `LookAndFeel.h`,
`LegendButton.cpp`, `ScopeComponent.cpp`, `WaveformDisplay.cpp`,
`Envelope8Editor.cpp`, `DcaEnvelopeDisplay.cpp`, and `Envelope8Renderer.h`.
Contrast against the LCD background increased from 10.149 to 14.238 at full ink,
from 3.919 to 11.674 for the former 55% small labels versus new 90% labels, and
from 5.562 to 12.917 for former 70% secondary labels versus new 95% labels.
Trace contrast is unchanged at 10.149.

The new contrast regression passes; direct tests are now 84/84. Seven renders in
`build-make/lcd-ink-after/` were inspected: compact 960x600, 1180x720 and
1700x1000, expanded 1180x720, legacy 960x600, and extreme/instant 960x600.
Lettering is brighter with no new overlap or clipping, and traces retain their
original color. `tests/plugin_tests.cpp` pins both colors and blended contrast.

Latest full rebuild/install (bright LCD lettering): `cmake --build
/Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and installed both
bundles; the log is `build-make/lcd-ink-after/full-build.log`. Verification
completed at 2026-12-26T21:03:24Z. CTest passed 3/3 (two real gates plus the
diagnostic-only target), and `git diff --check` passed. `cmp` confirmed both
installed executables match the fresh build. VST3 SHA-256:
`8dafc34b2c1bba863c5e91cf769a444ec02150c4120feeec6623c0ff0ad8223b`;
AU SHA-256: `a2b56e3d76474d3f301735c9fd97bd6ec36b17e89fdc604d5a086da767702cfe`.
Both installed bundles pass strict codesignature verification. Only documentation
changed after this build. Interactive Bitwig validation remains outstanding; no
commit was created.

Line-select documentation follow-up: the user asked whether LINE SELECT should
include `1+2`. The hardware label is `1+2'` (with apostrophe), and the plugin
already includes it as the default independent-two-line mode. The four modes are
`1`, `2`, `1+1'`, and `1+2'`; no separate plain `1+2` mode is missing. Confirmed
against `docs/reference/sysex-format/sysex.md` and Casio's official CZ overview
(https://web.casio.com/app/en/cz/). Added the explicit mapping to `README.md`,
`docs/reference/README.md`, and Key Hardware Facts above. Documentation-only
turn: no code changed, no tests or rebuild were run, and the latest verified
install remains current.

Voice lifecycle and level-history fix (2026-12-26): the user reported inconsistent
level for the same pattern and a perpetual sustain tone after preset changes.
Failing-first regressions reproduced both symptoms before DSP/processor changes:
the final pre-fix run was 84/92 with 16 failed checks, while all original 84 tests
passed. The release-history case measured 0.021335 RMS versus 0.088502 for the
same full-level note; factory/user preset changes and state restore left active
audio; mixed-envelope note-off stayed active; both mixed DCW startup directions
failed.

Root causes and fixes:
- Program loads, session restoration, and sysex import replaced patch state without
  an engine lifecycle notification, so active/held/release voices could inherit the
  new envelope definitions. These explicit loads now request `panic()` before the
  next block. Ordinary live knob edits still use `setPatch` and are not cut.
- Mixed master/per-target envelope flags made startup, rendering, lifetime, and
  release disagree. `Voice::start()` now resets reused-voice generators and starts
  each target through its actual render path. `Voice::release()` releases all ADSR
  and env8 generators; note-off no longer requires `isActive()`, and lifetime
  queries mirror mixed line-1/line-2 path selection.
- Polyphony gain counted release tails as new-note polyphony and decayed toward
  zero in silence. Gain now uses held count while notes are held, active tails only
  when nothing is held, and unity in silence. `prepare`/`reset`/`panic` restore
  neutral history. The existing compensation formula and raw MAME mode remain.

Files changed: `src/PluginProcessor.cpp`, `src/PluginEditor.cpp`,
`src/dsp/SynthEngine.{cpp,h}`, `src/dsp/Voice.{cpp,h}`, `tests/dsp_tests.cpp`,
`tests/plugin_tests.cpp`, `README.md`, `docs/UI_DIRECTION.md`,
`docs/COMMERCIAL.md`, and this handoff. No commit was created.

Final verification: direct `cz101_tests` passed **93/93, 0 failed checks**. The
release-history level is now 0.088539 versus 0.088502 reference (within 0.05%);
silent-gap attack is 0.038393 in both cases. Eight coherent unison voices measure
0.170606 versus 0.088502 for one (1.93x, not an uncompensated 8x), pinning that
polyphony compensation was retained. CTest passed 3/3; `upd933_mame_compare`
reported 182,784 checks / 0 errors; diagnostic-only `mame_chip_compare` reported
23 passed / 0 low-correlation. Logs are `build-make/voice-bugs-before-final.log`,
`build-make/voice-bugs-after-final-tests.log`, `build-make/voice-lifecycle-ctest.log`,
`build-make/voice-lifecycle-upd933.log`, and `build-make/voice-lifecycle-mame-chip.log`.
The existing unrelated unused-variable warning remains at `tests/dsp_tests.cpp:619`.

Full rebuild/install completed at 2026-12-26T21:41:13Z with
`cmake --build /Users/jesthuecarlskov/code/cz-101/build-make -j8`; log:
`build-make/voice-lifecycle-full-build.log`. `cmp` confirmed both installed
executables match the fresh build, both bundles pass
`codesign --verify --strict --verbose=2`, and `git diff --check` passes. VST3 SHA-256:
`e1cb12a42c2889f9731d7ac2917e89f905de2b4dff6d387335fc577c409fc06b`;
AU SHA-256: `9038ed891ce31a23ced401bf2e1728536459b965936fd6ddfdb2e5c23dbfdfa3`.
Only documentation changed after this build. Interactive Bitwig listening is still
required: rescan/restart, repeat the same pattern across different release/gap
histories, change HW/user presets while holding notes and during tails, and confirm
ordinary held-note knob response remains live. No interactive host test was performed.

## Recent Commits (newest first)

- `36c7d28` Removed 19 hand-made presets; program list is 16 ROM presets only
- `dc6d8c3` HANDOFF.md marked pitch env + wave2 knob items resolved
- `06efa34` Wave2/alternation choice knobs per line (+ legacy migration)
- `6737a52` Pitch env knobs use hardware DCO LEVEL/RATE semantics
- `c70cadb` HANDOFF.md rewritten to current state
- `6ce9559` PANIC is a hard cut (Voice::kill + SynthEngine::panic + atomic flag)
- `355333e` Detune split into hardware OCT/NOTE/FINE/polarity + session migration
- `ba782a8` CRITICAL: factory presets lost dual-wave alternation in plugin path
- `b71637b` Removed non-hardware Line Level knobs
- `6714f7c` Phase reset, modulation routing, 1+1' envelope sharing
- `bbc5968` Chip-exact ring mod / pitch mod / noise PM
- `b8dae7d` Hardware-faithful vibrato LFO decoded from firmware

## Next Steps (priority order)

1. Reload the newly installed VST3/AU in Bitwig (restart/rescan the host if it
   caches plugin binaries). First repeat the same pattern after different chord,
   release-tail, and silent-gap histories; level should remain consistent. Change
   HW and user presets while holding notes and during release tails: the old sound
   must cut from the next block, with no perpetual tone, while ordinary knob edits
   during a held note must still respond live. Then verify SAVE metadata, exact
   user Name + Bank overwrite, new-file behavior when either identity half differs,
   HW collision rejection, full-state user recall, and Export .syx. Check the promoted
   editor: all six DCA/DCW/DCO line/target pairs, step cells, END/SUSTAIN,
   keyboard/context-menu editing, compact versus EXPAND/COLLAPSE, live held-note
   response, and the Casio-blue palette at 960x600 and 1180x720. At those sizes
   and 1700x1000, tweak both compact rotary controls, type values, double-click
   to zero, and confirm bright yellow-green lettering, original green traces,
   and no overlap or clipping.
   Confirm there is no PROTO or ADSR/8-STAGE button and that the top heading is
   `TONE / WAVEFORMS`. Exercise the new L1/L2/MIX inspector: MIX is the default,
   solo views show independent DCW and MUTED where appropriate, MIX follows
   line-only and `1+1'` routing, and the old duplicate left envelope is gone.
   Check the time graph at the host's real sample rate: proportional segment
   widths, ms/s and ON/REL labels, HOLD/NOTE OFF, dashed post-sustain release,
   EARLY OFF>END, last-note key follow, instant steps, and extreme durations.
   Recheck HW Factory bank/tags, host program sync, detune, PANIC hard cut, and
   WAVE 2 alternation presets. Tweak uPD933 NOISE at low/mid/99 in paired line
   modes to confirm audible depth scaling, and verify single-line modes stay dry.
2. If legacy-session compatibility matters, interactively test a session saved
   with `env8.use8Stage=false`: it should open the old page automatically with
   unchanged sound and no mode button. Loading a ROM preset returns to the
   promoted editor. At the minimum legacy size the inspector hides rather than
   overlapping controls. The old compatibility page is not the current layout target.
3. Optional: expose env8 as host-automatable parameters (requires a larger
   APVTS/state design); DCO note-cap table (ROM 0x044f); hardware performance
   functions (Tone Mix, Solo, Key Transpose); enforce hardware wave-combination
   rules in the WAVE 2 choice lists.
4. Optional: add real community CZ-101 sysex dumps only after checking
   provenance/licensing. The embedded factory list otherwise intentionally
   remains the 16 read-only ROM presets; user presets are a separate library.
   `REPO_STATE.md` and `PLAN_CONTROL_FIDELITY.md` are archived history.
5. If ADSR should also be removed from the DSP/state model, design a migration
   first. Do not simply force the master flag on: pre-env8 sessions have no
   hardware steps, and the existing create path can materialize zeroed envelopes.
   The current request removed the UI option while preserving old-session sound.

## Gotchas

- `paramInfo` table in Parameters.cpp is indexed directly by pid enum
  value — enum order and table rows MUST match exactly (the controlSpec
  test enforces count, not order).
- APVTS parameter IDs are string-based, so enum renumbering does not
  break state recall; orphaned old properties are harmless unless read
  (migrate and remove them in `setStateInformation`).
- Env8 node names are `dca`/`dcw`/`dco` for line 1 and `dca2`/`dcw2`/`dco2`
  for line 2. Step properties are `rate0..7`, `level0..7`, `dir0..7`; envelope
  nodes also carry `enabled`, `endStep`, `sustainStep`, `keyFollowScale`, `kind`.
  The master mode is `env8.use8Stage`; the editor follows it only to choose the
  promoted page or automatic legacy page. There is no UI mode button. Do not
  create a second store for the UI.
- Envelope timing must go through `EnvelopeGenerator8::computeTiming()` /
  `rateToMs()` and the shared `resolveStep()` path, not a UI-only rate curve.
  Rate is a slope: distance, direction, held state, key follow, END overrides,
  and output sample rate all affect duration. Compute ceil in the output-sample
  domain with the fractional increment, not in the 40 kHz domain followed by
  rescaling. `checkDcaSegmentAgainstDsp` is intentionally DCA-only because
  DCW/DCO held END arrivals have no step/active/holding transition. Draw and
  hit-test must keep using the shared `Envelope8Renderer::plotArea()` mapping.
- Promoted `Envelope8Editor` headless tests find two ComboBoxes (end, sustain),
  two Sliders (rate, level), and six ToggleButtons (three targets, two lines,
  direction) in add order. Keep that order in sync if restructuring the page.
  EXPAND is independent of patch/DSP state. Key comparisons must use
  `KeyPress::isKeyCode` so Shift+Up/Down remains available for Rate.
- `FactoryProgram` and `UserPreset` bank/tags are plugin-library metadata, not
  CZ-101 sysex fields. ComboBox headings/separators do not count as items; item
  IDs are global program index + 1, with HW indexes 0-15 stable and users
  appended. User files use root `CZ101Preset`, version 1, extension
  `.cz101preset`, and a complete APVTS-state child. `CZ101_PRESET_DIR` overrides
  the library path; `tests/test_main.cpp` always isolates it to a temporary
  directory. `findChildFiles` appends to the destination array — clear it
  before reusing it in tests.
- `layoutStrips` skips hidden strips, clamps strip height to [48, 68], and
  centers strips in their cells — too many rows still causes OVERLAP. Current
  Mod uses eight columns/two rows; automatic legacy Mod uses seven columns.
  Verify changes with `cz101_screenshot`. Latest preset-library renders are
  `/tmp/cz101-preset-ui-{960,1180}.png` (temporary, isolated empty library).
- `AudioParameterChoice::choices` is a public member (JUCE 9) — no getter.
- `Button::getButtonText()` not `getText()`; `triggerClick()` is async —
  pump with `MessageManager::runDispatchLoopUntil` in headless tests. Processor
  mode changes are polled by the editor's 10 Hz timer, so page tests pump 150 ms.
- `processBlock` injects keyboard-state events into the caller's
  MidiBuffer — clear it every block in audio tests.
- Test framework (tests/Test.h) has only TEST_CASE/CHECK/CHECK_NEAR
  (no REQUIRE/INFO).
- The CZ-101 operation manual PDF in docs/reference/manuals/ is
  image-scanned (no text layer) — use web search for manual content.
- The final all-16 scripts were recovered into `tools/mame/` on 2026-12-25.
  Generated WAVs, the full MAME source tree, and firmware disassembly remain
  external `/tmp` artifacts and are NOT reboot-safe. MAME binary:
  `~/Downloads/mame0285-arm64/mame` (its parent is a directory). See
  `tools/mame/README.md` for the reproducible capture/compare workflow.

## Session note (status check turn)
- User asked for uncommitted-files status. Report only; no code changes, no
  builds, no tests run.
- Working tree: 32 modified files (+5467/-1123), untracked: AGENTS.md,
  docs/COMMERCIAL.md, docs/UI_DIRECTION.md, src/ui/Envelope8Editor.{cpp,h},
  tools/mame/. Large uncommitted preset/DSP/UI work sits on top of commit
  36c7d28. Preserved as-is; nothing committed.

## Session note (commit-grouping analysis turn)
- User asked which uncommitted files should be committed. Analysis only; no
  files staged or committed.
- Used an explore subagent to propose theme groups; it could not run git
  commands (approval policy), so its diff-based claims were re-verified
  directly: `tests/plugin_tests.cpp` includes `ui/Envelope8Editor.h`, pins
  `colours::lcdText`, and calls `saveUserPreset` (couples editor + palette +
  preset-library themes); `CMakeLists.txt` adds both `Envelope8Editor.cpp`
  and `tools/mame/render_all16.cpp` targets; `tests/test_main.cpp` isolates
  `CZ101_PRESET_DIR` (required by preset-library tests);
  `src/PluginProcessor.cpp` mixes user-preset APIs with lifecycle fixes
  (`panic()`, `prepareToPlay`).
- Conclusion reported to user: changes are too intertwined for clean
  per-theme commits without `git add -p` hunk staging; recommended 1-3
  area commits instead. No commit performed.

## Session note (commit turn)
- User chose single-commit option. Committed entire working tree as
  `2b539a1` "Preset library, 8-stage editor, waveform inspector, DSP fixes,
  MAME workflow" (41 files, +7295/-1123), including all previously untracked
  files (AGENTS.md, docs/COMMERCIAL.md, docs/UI_DIRECTION.md,
  src/ui/Envelope8Editor.*, tools/mame/). No code changes made in this turn;
  no rebuild, install, or test run — commit only. Tests were last reported
  green (93/93) in the pre-commit HANDOFF state. This HANDOFF.md update is
  intentionally left uncommitted per the every-turn update rule.

## Session note (CLAP build turn, 2027-01-01T14:00Z)
- User requested a CLAP version. Added `CZ101_CLAP` using the pinned
  `free-audio/clap-juce-extensions` FetchContent dependency and its CLAP
  headers. Reuses the existing `CZ101` processor/editor; CLAP ID is
  `com.cz101audio.cz101.clap`, features are `instrument synthesizer`, and
  `CLAP_USE_JUCE_PARAMETER_RANGES ALL` preserves all 41 native parameter ranges.
  No DSP or UI source changed.
- Added macOS post-build ad-hoc re-signing and reinstall after the adapter copies
  bundle resources. This fixes the initial strict-signature failure and ensures
  the installed CLAP matches the signed build bundle.
- Files changed: `CMakeLists.txt`, `README.md`, and this `docs/HANDOFF.md`.
  Existing uncommitted HANDOFF notes above were preserved; no commit created.
- Verification run: CMake configure and full
  `cmake --build /Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0.
  Full build installed VST3, AU, and CLAP. `cmp` confirmed all three installed
  executables match the fresh build; strict `codesign --verify` passed all three
  installed bundles. CLAP Info.plist lint and `_clap_entry` symbol checks passed.
  A minimal external CLAP host loaded the installed bundle, reported one plugin
  (`com.cz101audio.cz101.clap`, `CZ101`) and 41 parameters, and passed
  init/activate/deactivate/destroy. `ctest --test-dir build-make
  --output-on-failure` passed 3/3 (including the diagnostic MAME target), direct
  `build-make/tests/cz101_tests` passed 93/93, and `git diff --check` passed.
- Not run: interactive Bitwig/DAW GUI and audio audition; no full CLAP validator
  was installed. Next step: load the installed CLAP in a DAW and verify MIDI,
  editor, presets, and audible output there.

## Session note (VST3 install turn, 2027-01-01T14:05Z)
- User asked to install VST3 after CLAP succeeded. The first full build was up to
  date and did not rerun its install step, so the generated build-tree VST3
  bundle was removed and the full `cmake --build
  /Users/jesthuecarlskov/code/cz-101/build-make -j8` was rerun. It relinked and
  installed `~/Library/Audio/Plug-Ins/VST3/CZ101.vst3` successfully.
- Files changed: this `docs/HANDOFF.md` only. No source changes and no commit.
- Verification run: installed VST3 executable matches the fresh build with
  `cmp`; strict `codesign --verify` and `plutil -lint` passed; `git diff --check`
  passed. Tests were not rerun this turn; no source changed after the previous
  93/93 direct-test and 3/3 CTest runs. Next step: load the installed VST3 in a
  DAW; interactive VST3 GUI/audio validation was not run.

## Session note (commit turn, 2027-01-01T14:08Z)
- User asked to commit after CLAP and VST3 installs succeeded. Committing the
  current three-file change set (`CMakeLists.txt`, `README.md`, and this
  HANDOFF) with message `Add CLAP plugin support`; the pre-existing uncommitted
  commit-turn handoff note is included rather than discarded.
- No source changes were made during this commit turn. Verification remains the
  full build/install, CLAP host smoke test, 93/93 direct tests, 3/3 CTest, and
  VST3 binary/signature/plist checks recorded above. Tests were not rerun for
  this commit-only turn. DAW GUI/audio validation remains pending.

## Session note (Output default turn, 2027-01-01T14:12Z)
- User reported possible clipping at default Output and asked for 10% headroom.
  The previous default was already 80/100 (20% linear headroom). Set the new
  default to 90/100 to match the literal requested 10% headroom. The processor
  maps this value directly to master gain (`value / 100`), so new instances
  default to 0.9. Saved sessions and presets retain their stored Output values.
- Files changed: `src/Parameters.cpp`, `tests/plugin_tests.cpp`, and this
  `docs/HANDOFF.md`. Regressions pin the audited default and the actual editor
  slider's initial value at 90.
- Verification run: direct `cz101_tests` passed 93/93; full
  `cmake --build /Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and
  installed VST3, AU, and CLAP. CTest passed 3/3. `cmp` confirmed all installed
  executables match the fresh build, and strict codesign verification passed all
  three bundles. `build-make/output-default.png` was rendered and inspected;
  the Output slider displays 90. `git diff --check` passed.
- Caveat: changing the previous 80 default to 90 raises default gain, so this
  does not establish a clipping fix. Interactive DAW audio validation was not
  run. If the intent was additional headroom rather than exactly 10%, the
  default should be lowered instead.

## Session note (Output audio regression turn, 2027-01-01T14:15Z)
- Supersedes the 90-default experiment above. Added
  `default_output_avoids_soft_clipping_across_factory_presets`: all 16 HW factory
  presets, an eight-note chord at 48 kHz, attack and release, and the processor's
  actual default Output. Peak must stay at or below the engine's 0.75 soft-clip
  knee, so the tanh limiter is not engaged.
- Failing-first result at default 90: 10 presets exceeded the knee; worst was
  Brass Ens 1 at 0.949491, with 93/94 test cases passing and 10 failed checks.
  Lowered the default to 40/100 and updated the audited default and slider
  regression. Final worst peak is Brass Ens 1 at 0.629573; all 94/94 test cases
  pass with zero failed checks.
- Files changed: `src/Parameters.cpp`, `tests/plugin_tests.cpp`, and this
  `docs/HANDOFF.md`. Saved sessions and presets retain their stored Output values.
- Verification run: direct tests passed 94/94 (log:
  `build-make/output-audio-tests.log`); full
  `cmake --build /Users/jesthuecarlskov/code/cz-101/build-make -j8` exited 0 and
  installed VST3, AU, and CLAP. CTest passed 3/3, `cmp` confirmed all installed
  executables match the fresh build, and strict codesign verification passed all
  three bundles. `build-make/output-default-40.png` was rendered and inspected;
  Output displays 40. `git diff --check` passed.
- Scope: the regression covers default settings with factory-preset chords, not
  every user patch or chorus setting. Interactive DAW audio validation was not
  run. No commit created.
