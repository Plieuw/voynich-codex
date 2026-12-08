# MODAL sparse return: experimental implementation

This branch now contains a first DSP prototype of the sparse return link. It is
not yet accepted as a production topology and has not been host-tested or profiled
on the FM1 target.

## Signal path

The existing eight two-pole resonators remain in place. The forward cascade is
preserved, and one voice-local delayed link has been added:

`mode[7] at sample n-1 -> mode[0] at sample n`

The link uses `voice_t.modal_return`, not one of the shared `ms[]` slots.
`model_clear()` resets it. The value is published only after mode 7 has been
calculated, so there is no same-sample circular dependency and no dependence
on voice scheduling across the two cores.

## Control law

COUPLING still starts with the independent-resonator baseline at zero. The
return is introduced only above 96:

- `ring = (k2 - 96)^2 * 4096 / 31^2` for k2 > 96, otherwise zero.
- Forward gain is `k2 * 100 - ring`.
- Return gain is `ring`.

This trades some forward-cascade gain for the return link. At maximum COUPLING
the two coefficients sum to approximately the former maximum forward gain,
rather than adding a second unrestricted feedback budget. The transition is
quadratic, so the new path emerges gradually.

The return is multiplied by the first mode's squared sine gain, like the
existing forward link. Both coupling products use 64-bit intermediates before
scaling; this avoids overflowing a 32-bit intermediate at high modal state.

## Host-test coverage added on the experiment branch

The host harness checks the control law for every COUPLING value from 0
through 127: the return is zero through 96, monotonic thereafter, and the
forward-plus-return coefficient budget remains exactly `k2 * 100`. It also
checks that DECAY's resonator pole radius is monotonic, that higher modes remain
more damped, and that EXCITATION maps independently from network coupling.
Paired renders at 96 and 127 record deterministic output hashes, peak delayed-
return state, peak resonator state, output peak, and rail hits. A high-note case
checks that the delayed return clears when mode 7 is disabled. A coarse spectral
sweep now compares coupling 0/64/127 at notes 36/60/84, reporting normalized
profile distances and sampled-bin centroids without imposing an unmeasured
"better sound" threshold. These are acceptance probes, not measured results
until the workflow's host-test step completes successfully.

The firmware workflow now includes `experiment/**` branches in its push
trigger so this work can receive the same build and host-test checks as main
and beta branches. It does not publish experimental branches to the installer
site or create releases.

## What this does not establish

- No claim is made that the new network is stable at all controls/notes.
- No spectral, alias, decay, loudness, or CPU measurements have been run.
- Existing state clamps remain safety boundaries, not proof of stability.
- The current test suite has not been executed for this commit.
- FM1 hardware behaviour and polyphonic cost remain unknown.

## Acceptance checks still required

1. Run the full host suite and sanitizers.
2. Sweep all three STRUCTURE families, full COUPLING range, low/mid/high notes,
   and DECAY/EXCITATION extremes.
3. Record peak modal state, output peak, DC offset, decay envelope and normalized
   spectral profiles; compare with the no-return baseline.
4. Test repeated strikes, held-note folio changes, voice stealing and reset.
5. Profile worst-case polyphonic CPU and memory on the FM1 target.
6. Listen for useful interaction rather than requiring exact reproduction of a
   historical circuit or reference recording.

Until those checks pass, treat this as an experimental branch-only sound
exploration. `main` is unchanged.
