# VOYNICH CODEX — agent work briefs (2026-12-13)

Base: `beta/0.4.1`  
Preparation branch: `agents/ui-review-briefs-2026-12-13`  
Repository: [Plieuw/voynich-codex](https://github.com/Plieuw/voynich-codex)

This document splits the next UI/interaction review into independent tasks. It is a coordination brief, not a firmware change. Agents should work in separate branches and open draft PRs against `beta/0.4.1`. Do not merge directly into the beta branch.

## Ground truth and branch choice

Use `beta/0.4.1` as the code baseline for this review. The branch `experiment/serge-cross-multiply` is an earlier divergent snapshot: its `ui.c`, `keys.c` and model UI do not contain the later beta feature set. Do not use it as the integration base or cherry-pick from it without an explicit code comparison.

Relevant files on the baseline:

- `firmware/src/panel.c` — physical FM-1 button/encoder mapping.
- `firmware/src/ui.c` — page state, navigation, matrix, HAND, LED feedback and screen rendering.
- `firmware/src/keys.c` — keyboard, MIDI note handling and generated ARP/SEQ playback.
- `firmware/src/folio_ui.c` and `firmware/src/folio_models_ui.c` — manuscript-inspired visuals.
- `docs/HANDLEIDING.md` — current Dutch operating manual.
- `CLAUDE.md` — mandatory platform and recovery constraints.

## Non-negotiable project constraints

1. Preserve the existing FM-1 physical mapping in `panel.c`; do not assume a generic MIDI controller layout.
2. Keep the whole-screen, living-folio visual language. No generic synth dashboard, conventional parameter bars, generic overlay, or V-shaped cone overlay.
3. Preserve individual model identities and the distinctions between folding, waveshaping, phase interaction, cross-multiplication and cross-modulation. Do not homogenize oscillator models.
4. The Voynich manuscript is visual/structural inspiration only. Do not claim to translate or decipher its text.
5. Use actual folio references and compare composition, marginalia, plant/rosette geometry and page layout against Beinecke MS 408 scans. Do not invent manuscript meanings.
6. No platform, boot, USB, BLE-stack, flash, memory-map or interrupt-placement changes in this UI review.
7. Do not claim FM-1 hardware validation from host tests. Any beta installation requires a Transporter available for recovery and a clearly stated hardware-test status.
8. Keep DSP/audio-thread work out of UI-only tasks. Main-loop drawing and interaction must not add work to the audio interrupt.
9. Keep tasks isolated. One agent owns each listed file scope; request coordination before touching another task's files.

## Agent A — Matrix interaction correctness

**Owns:** `firmware/src/ui.c` matrix-input section and directly related host tests only.

Verified starting point:
- In MATRIX LOGIC view, K3 and K4 use `(d & 1)` to decide whether to toggle inversion flags.
- Encoder acceleration can produce an even `d`; in that case a valid turn is ignored. The same issue exists for both toggles.
- Route amount and some page parameters use `d * 2`, so their resolution/acceleration should be reviewed separately from binary toggles.

Deliver:
- Fix binary toggles so every non-zero encoder movement causes exactly one toggle per intended detent/gesture, independent of accelerated delta magnitude.
- Define and test the desired encoder acceleration contract for continuous values; do not silently change every page's feel.
- Add host tests for positive/negative, odd/even accelerated deltas, wraparound and repeated turns.
- Report any ambiguity rather than changing LOGIC semantics.

Do not:
- Redesign the matrix artwork or module navigation.
- Change DSP logic profiles, source/destination enumerations, saved-settings layout or MIDI mappings.

Acceptance:
- A binary toggle responds to +1, +2, -1 and -2 movement.
- One physical gesture cannot accidentally toggle multiple times because of acceleration.
- Existing route/profile behaviour remains unchanged except for the interaction bug.

## Agent B — Physical controls and page-navigation UX audit

**Owns:** design/specification only. Do not edit `ui.c`, `panel.c` or rendering code.

Audit the actual FM-1 control layout and current behaviour:
- SELECT cycles the module pages.
- Dedicated buttons open ENV/SEQ/ARP/LFO/FX/EDIT; SCL cycles FILTER/ORGANISM; ENV cycles ADSR/SLOPE; FX cycles FX/REVERB.
- HOME returns from a module to the folio, and a short HOME press on the folio opens/closes the VOYNICH MATRIX; holding HOME with ALGORITHM changes tempo.
- PRESETS selects composed patches; ALGORITHM selects the model (and context-sensitive algorithms on module pages).

Deliver a short interaction specification with:
- A state/transition table for every physical button and encoder in each page context.
- Conflicts, hidden subpages, accidental double-press requirements and discoverability problems.
- At least two alternative navigation patterns that preserve direct-access buttons and the existing physical mapping.
- LED and on-screen feedback recommendations that remain usable without adding numeric parameter readouts to the living folio.
- A recommendation with trade-offs and a migration plan.

Do not implement the redesign. Agent A owns matrix code; Agent C owns folio artwork.

## Agent C — Manuscript-grounded folio and Matrix visual research

**Owns:** visual research and mockup/spec only; no DSP or input-state changes. If a later implementation is approved, keep changes to `folio_ui.c` / `folio_models_ui.c` and coordinate first.

Research actual Beinecke MS 408 page scans and prepare a visual reference sheet:
- f1v and related herbal folios: plant silhouette, root/stem/leaf organization and marginal annotations.
- f68r and zodiac/astronomical folios f70v–f73v: circular divisions, rings, labels and figure placement.
- f85v–f86r: nine-rosette foldout, connecting causeways and marginal structure.
- f75r–f84v: bathing figures, pools, tubes and connected water structures.
- f103r–f116r: recipe/text pages and marginal stars/markers.

Deliver:
- Exact folio/page references with links to the original Beinecke MS 408 scans.
- A side-by-side reference sheet and a concise visual grammar for each relevant synth page.
- A Matrix concept based on the nine-rosette foldout: nine DSP regions and explicit signal/modulation connections. Treat this as a proposed UI metaphor, not as the manuscript's historical meaning.
- Keep existing folio-specific silhouettes and hand-drawn glyphs. No generic cone/V overlay, no generic knob dashboard, no fake Voynich translation.

Do not:
- Change navigation, matrix routing semantics, DSP, oscillator code or MIDI.
- Replace the existing four folio identities with a single shared illustration.

## Agent D — Test and hardware-readiness audit

**Owns:** test plans, CI/build evidence and documentation findings only. No platform or firmware source edits.

Audit:
- Host tests and build warnings for the beta baseline.
- UI rendering at the FM-1's actual 240 x 240 screen dimensions, clipping, dirty-region/update cost and frame timing.
- CPU/stack/RAM observations already available in the repository; distinguish measured values from assumptions.
- The manual against the real code paths for button presses, subpages, encoder direction/range, MIDI and HAND behaviour.
- The explicit gap between host validation and physical FM-1 validation.

Deliver:
- A reproducible host-test checklist with exact commands from `BUILDING.md`.
- A page-by-page screenshot/render checklist and evidence table.
- A hardware test card for one FM-1 with a Transporter available; do not perform or imply a flash.
- A list of manual mismatches, each linked to the exact code location and proposed wording.

Do not:
- Change startup, BLE role, USB, flash, memory layout, IRQ or DSP scheduling.
- Publish a release or change the web installer.

## Shared completion format

Every agent reports:
1. Baseline commit SHA and branch.
2. Files inspected/changed.
3. Exact tests/commands and pass/fail output.
4. Screenshots or manuscript source links where relevant.
5. Known limitations and whether real FM-1 hardware was tested.
6. A draft PR targeting `beta/0.4.1`; no direct pushes to the beta branch.

## Known verified interaction findings to investigate

- Continuous parameter edits in `ui.c` commonly apply `d * 2`; determine whether this is intentional sensitivity or a resolution defect before changing it.
- MATRIX LOGIC inversion toggles currently gate on `(d & 1)`; even accelerated deltas are ignored. Agent A owns this correction.
- Navigation uses repeated presses for FX/REVERB, ENV/ADSR/SLOPE and SCL/FILTER/ORGANISM. Agent B should assess discoverability without assuming that more buttons or a new display layout are available.
- The manual and source comments must be checked against the exact beta code; do not carry over descriptions from the older experiment branch.

