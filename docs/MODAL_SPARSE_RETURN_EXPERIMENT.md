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
