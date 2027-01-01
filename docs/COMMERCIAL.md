# Commercial and release assessment

> Documentation snapshot: 2026-12-26. This is engineering risk guidance, not
> legal advice. Licensing terms and intellectual-property law must be checked
> again before any public or commercial release.

## Recommendation

The current build is suitable for private development and listening tests. It
is **not ready to sell as-is**. A public beta or commercial release should first
use an IP-clean preset bank and branding, include the required license notices,
and pass the release checks below. Calling a release a "beta" does not remove
redistribution risk.

## Main blockers

### 1. Embedded Casio ROM presets

The 16 programs in `src/FactorySysexData.h` are exact data extracted from
`docs/reference/sysex/rom-factory/preset_patch_rom.bin`, sourced from
`ajxs/casio_cz101_rom_disassembly`.

- The upstream disassembly repository does not grant a clear license to the
  underlying Casio ROM or patch data.
- Reverse engineering may permit analysis in some jurisdictions, but it does
  not automatically permit commercial redistribution of exact extracted
  patches.
- Retyping the same values into another file does not change the underlying
  IP question.
- Supporting user-imported sysex files is technically straightforward, but a
  release should not embed or redistribute Casio's data without permission or
  a specific legal review.

**Preferred clean path:** replace the embedded bank with original presets
created and validated in this project, or obtain written permission. Keep the
ROM data only as a private development reference where legally permitted.

### 2. JUCE 9 license

JUCE 9 is dual-licensed under AGPLv3 and JUCE's commercial terms. The current
[JUCE 9 EULA](https://juce.com/legal/juce-9-licence/) describes a free Starter
tier with a **$20,000 rolling annual revenue/funding limit**; higher tiers and
seat/revenue conditions apply above that. Verify the current terms before
choosing a route and before revenue or funding approaches the limit.

Whichever route is chosen, ship the required license text and keep a record of
the decision.

### 3. MAME / synthcores reference code

`docs/reference/upd933_ref.{cpp,h}` carries BSD-3-Clause and Devin Acker
copyright headers. The oscillator work also used synthcores material with
MIT/BSD notices. Commercial use may be permitted under those licenses, but
copyright and license notices must be preserved and shipped as required.

As of this snapshot, the repository root has no project license, EULA, or
consolidated third-party notices file. Add and review these before distribution;
do not invent a license for other people's code.

Useful notice reference:
[synthcores CZ-101 NOTICE](https://github.com/gmcnaught/synthcores/blob/main/cores/cz101/NOTICE).

### 4. Casio branding and trade dress

The current README, bundle name, and "Casio CZ-101 clone" positioning need
trademark and trade-dress review. A commercial release should use an
independent product name, no Casio logos or copied trade dress, and a clear
non-endorsement disclaimer. A disclaimer alone does not cure every possible
trademark or trade-dress issue.

### 5. macOS distribution hygiene

Installed bundles currently identify as `com.cz101audio.cz101`, with
`Signature=adhoc` and `TeamIdentifier=not set`. A public release needs an
intentional bundle ID, Apple Developer signing, notarization where required,
and testing of the signed VST3, AU, and Standalone artifacts.

## Recommended path to a sellable release

1. Replace the ROM bank with original validated presets, or clear the rights
   to distribute the existing data.
2. Choose and document the JUCE licensing route; add the project EULA/license
   and complete third-party notices.
3. Rebrand the plugin and review all product copy, icons, and faceplate artwork.
4. Close the engineering release gaps in `docs/HANDOFF.md`, especially pending
   Bitwig validation of preset-change voice cutting and repeated-note level
   consistency, plus any hardware features the product claims to support. The
   former 960x600 overlap and mixed-envelope startup/release issue are resolved
   and are not current release blockers.
5. Sign and notarize release builds, then validate those exact artifacts in
   supported DAWs and against real hardware where possible.

## Engineering status is not legal clearance

Passing DSP tests and matching MAME establishes technical behavior only. It
does not establish rights to distribute ROM data, use branding, or ship
third-party code. Keep those reviews explicit and separate.
