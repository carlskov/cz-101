# CZ-101 agent instructions

- **At the start of every session, load the `caveman` and `ponytail` skills with the `skill` tool before any other work.**
- Work in `/Users/jesthuecarlskov/code/cz-101`; do not confuse this repo with the separate CZ-400 directories.
- Hardware accuracy is the priority. Preserve existing uncommitted work and do not commit unless explicitly asked.
- **Every turn, update `docs/HANDOFF.md` and every other `handoff.md` used by the session before finishing.** This applies to documentation-only and no-code-change turns too. Record the work performed, files changed, verification actually run (or explicitly not run), and the next steps or blockers so another agent can continue safely.
- The active build tree is `build-make`; use the existing screenshot and test tools for UI changes and inspect the rendered result, not just the source.
- **After every change that affects the plugin binary or its resources, rebuild AND install it before considering the work finished.** From the repo root, run `cmake --build build-make -j8`; this full build installs the VST3/AU. Targeted Standalone, screenshot, or test builds do **not** install. Verify that the installed binaries match the fresh build, record the install and verification in `docs/HANDOFF.md`, and do not claim the change is available in Bitwig until installation completes. Documentation-only changes do not require a plugin rebuild.
