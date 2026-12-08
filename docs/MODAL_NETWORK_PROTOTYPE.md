# MODAL NETWORK PROTOTYPE: implementation sketch

This is a source-audit correction and a safer implementation plan. No production DSP change is made here.

## What the current code actually does

- Eight second-order resonators use `ms[0..15]`: two state values per mode.
- `ms[17]` is the pluck/strike countdown and must remain reserved.
- `ms[16]` is not a safe dedicated modal slot. ASTRA uses it for the SUB square-wave state (`synth.c`, ASTRA sample path).
- The voice state is shared by all oscillator models. `model_clear()` clears `ms[0..17]` only when a voice starts from silence or is killed; a character/model change does not itself call `model_clear()`.
- Therefore a modal return edge must not borrow `ms[16]`: a voice switching from ASTRA to MODAL could inherit stale state. Give the return edge an explicitly named `voice_t.modal_return` field (or another dedicated, resettable model-state member) and clear it in `model_clear()`.

### Correction to the earlier topology description

The current modal network is not a cascade at zero COUPLING. In `model_setup()`, `q[0] = k2 * 100`; in `model_sample()`, each mode receives the previous mode's output multiplied by `q[0]`. Thus:

- COUPLING 0 = eight independent resonators receiving the shared excitation.
- Increasing COUPLING = progressively stronger one-way cascade interaction.
- The existing output is the weighted sum of all eight modes.

Any new ring topology must preserve this actual baseline. Do not describe zero coupling as a cascade.

## Candidate topology: sparse return link

Keep the existing one-way interaction as the forward path:

`mode[n-1] -> mode[n]`

Add one optional delayed return:

`mode[7] (previous sample) -> mode[0]`

The return is local to each voice. Read the stored value before calculating mode 0, and update it only after mode 7 has been calculated. This makes the one-sample boundary explicit and avoids cross-core sharing or processing-order dependence.

Do not feed the raw state directly into mode 0. Scale it by a separately bounded return coefficient and the first mode's excitation gain. Keep the existing per-mode state clamp and output clamp.

## Control proposal

COUPLING remains the only control that changes network interaction. Preserve the current independent-resonator baseline at 0. At moderate values, retain the familiar forward cascade. At the upper end, smoothly introduce the sparse return while reducing forward coupling enough to avoid simply increasing the total feedback budget.

Do not steal STRUCTURE, DECAY or EXCITATION semantics. Do not reuse `q[0]` as an unscaled return gain. The exact coefficient curve is not yet selected: it must be based on measured peak state, output level and decay, not intuition alone.

## Deterministic host-test plan

The current harness already has `mt_play()`, fixed note setup, output RMS-like mean-absolute level, a sample hash and rail counting. Add modal-specific coverage before changing the topology:

1. Locate the MODAL character by `CHARACTERS[ch].osc == OSC_MODAL`; do not hard-code its character index.
2. Repeat identical note/control renders and require identical hashes.
3. Sweep all three STRUCTURE families at low, middle and high notes.
4. Sweep COUPLING at 0, middle and maximum, with DECAY and EXCITATION at low, middle and maximum.
5. Check audible output, rail count, and stable output level. Add dedicated signed-mean and peak-state instrumentation if the harness is extended to expose samples and modal state.
6. Exercise repeated note strikes, note stealing, voice reset, and switching ASTRA -> MODAL on a held voice. Confirm the dedicated return state cannot inherit ASTRA's SUB state.
7. Compare the independent-resonator baseline, the existing forward interaction, and the sparse-return prototype using the same seeds and render windows.

A time-domain rail test is not an alias measurement. Spectral/DFT measurements and target CPU profiling remain separate acceptance requirements.

## Implementation gate

Do not merge the ring edge until:
- the dedicated state field and reset semantics are explicit;
- the baseline tests above pass unchanged;
- the prototype stays bounded for all three structure families and the full control range;
- loudness and decay changes are musically controlled;
- the full host suite, sanitizers and FM1 target CPU profile have been run.

This document is a design/test correction only. It does not claim that the prototype has been implemented or validated.
