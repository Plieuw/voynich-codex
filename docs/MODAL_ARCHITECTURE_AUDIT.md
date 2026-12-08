# MODAL ARCHITECTURE: Serge-style resonator network audit

## Existing implementation

MODAL ARCHITECTURE uses eight second-order resonant modes. Each mode has two state
values in the voice-local `ms[0..15]` array. The modes are calculated in series:
the previous mode's output contributes to the next mode's excitation. The final output
is a weighted sum of the eight modes.

The per-block setup interpolates between three ratio tables (harmonic, free-bar and bell),
calculates each mode's pole coefficients, and derives its decay from the DECAY control.
Modes above the current frequency ceiling are disabled.

## What is already sound in the design

- State is voice-local; one voice cannot directly overwrite another voice's resonator memory.
- `voice_t.model_id` now records which oscillator model owns the voice's shared model-state slots. A live folio change clears the old model state and starts the new model's strike, preventing stale ASTRA/MODAL state from crossing the boundary. This is source-level coverage; the regression test has not yet been run.
- The eight modes have independent two-sample histories.
- Pole radius is derived from a positive decay time and squared for the second-order
  recurrence.
- Resonator states are clamped to a bounded range.
- The coupling amount is bounded by the 7-bit control range.
- Modes above the configured frequency ceiling are silenced instead of being allowed
  to run at an unsuitable frequency.

## Architectural limitation

The current coupling is a forward cascade, not a reciprocal network. The previous mode
feeds the next mode, but later modes do not feed earlier ones. This creates a useful
spectral cascade, but it does not yet behave like a set of mutually interacting resonators.

Do not change this into unrestricted same-sample feedback. A reciprocal eight-node network
would need a deliberately chosen topology, bounded coefficients, and an energy/stability
argument. Naively summing all other modes into every mode can create excessive gain and
strong pitch-dependent instability.

## Recommended evolution

Preserve the current cascade as the low-cost baseline. Add a selectable network topology
only after a separate implementation and tests:

1. **Cascade:** existing mode n -> mode n+1 behaviour.
2. **Ring:** each mode feeds the next and the final mode feeds the first, with a bounded
   global coupling coefficient and explicit damping.
3. **Sparse cross-links:** a small fixed set of musically chosen links (for example,
   low-to-high and high-to-low pairs), rather than a dense all-to-all matrix.

Use a normalized coupling budget. The sum of absolute outgoing link gains for any mode
must remain below a conservative bound; retain damping margin and clamp internal state.
Do not use a knob value directly as an unconstrained feedback gain.

## Control and musical design

Keep the four controls musically distinct:

- STRUCTURE: morph the modal ratio family and spacing.
- COUPLING: move from isolated modes toward cascade/ring interaction, without changing
  the overall loudness unexpectedly.
- DECAY: control pole radius in a monotonic, predictable way.
- EXCITATION: control the initial strike/noise balance and brightness, not the network's
  stability.

A future fifth internal modulation source may animate selected link strengths slowly,
but should not be added until CPU and stability tests exist.

## Tests required before a reciprocal topology is merged

- Sweep all four controls over their complete range and all three ratio families.
- Test low, middle and high notes, including modes near the frequency cutoff.
- Test long sustain, repeated note-on, note-off, voice stealing and model reset.
- Measure peak state, output peak, DC offset, decay time and spectral peaks.
- Verify that coupling increases interaction without creating runaway energy or large
  loudness jumps.
- Compare one-core and two-core output, and profile worst-case polyphonic CPU.
- Run the existing host suite and add targeted deterministic tests for each topology.

## Decision

Keep the present cascade unchanged as the known baseline. The next meaningful DSP step
is a separately selectable, sparse reciprocal network—not a blanket all-to-all feedback
rewrite. This preserves the existing sound while opening a more organic, Serge-like
resonator field for later experiments.

This is a source-level design audit. It does not claim host-test, spectral-measurement,
CPU-profile or FM-1 hardware validation.
