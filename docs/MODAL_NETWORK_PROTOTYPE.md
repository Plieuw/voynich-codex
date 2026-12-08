# MODAL NETWORK PROTOTYPE: implementation sketch

This document narrows the next experiment without changing the existing sound engine.

## Timing and state budget

- Audio rate: nominal 44,100 Hz.
- Render block: 32 frames, therefore 32 / 44100 = 0.7256 ms nominal.
- The eight resonators already use `ms[0..15]` (two state values per mode).
- `ms[16]` is currently unused by MODAL ARCHITECTURE and is cleared by `model_clear()`.
- `ms[17]` is the existing pluck/strike countdown and must remain reserved.

The candidate ring link can therefore retain one previous-sample value in `ms[16]`
without allocating memory or sharing state across voices. The state must be read before
the mode loop and updated only after mode 7 has been calculated.

## Candidate topology: sparse return link

Keep the existing cascade exactly as the baseline:

`mode[n-1] -> mode[n]`

Add one optional return edge:

`mode[7] (previous sample) -> mode[0]`

This is deliberately a sparse loop, not an all-to-all matrix. The one-sample state boundary
makes the update order explicit and avoids reading a value that has not yet been calculated.
It is local to one voice, so it does not introduce cross-core races.

The return edge should be independently bounded and lower than the forward cascade at
maximum settings. Do not feed the raw state directly into the first resonator; scale it
by a normalized coefficient and the first mode's excitation gain. Keep the existing
per-mode state clamp and output clamp.

## Control proposal

Do not steal STRUCTURE, DECAY or EXCITATION semantics. COUPLING remains the only control
that changes network interaction. Its lower range preserves the existing cascade; its
upper range gradually introduces the sparse return edge while keeping the forward link
from increasing at the same time. This gives a continuous transition from a chain to a
loop, rather than a sudden hidden mode switch.

The precise coefficient curve must be tuned from measured output and state peaks. The
existing `q[0] = k2 * 100` must not simply be reused as an unscaled return gain.

## Test design

Add a deterministic modal-only host test that renders fixed note/control combinations
with fixed random seeds. Compare:

- cascade baseline at zero coupling;
- cascade at moderate and maximum coupling;
- sparse-return prototype at the same settings.

Record output peak, maximum absolute modal state, RMS, DC mean and decay envelope.
Test all three structure families, low/middle/high notes, repeated strikes and note reset.
The new topology is acceptable only if it remains bounded and does not create large
uncompensated loudness jumps.

Also run the full `tests/run_tests.sh` suite and measure worst-case CPU on target hardware.
Do not infer alias performance from a time-domain rail test; use spectral measurements.

## Decision

This is an implementation sketch, not merged DSP code. It uses existing voice-local state
and preserves the baseline. Implement only after a deterministic test can distinguish
the new feedback edge from the current cascade and quantify its stability.
