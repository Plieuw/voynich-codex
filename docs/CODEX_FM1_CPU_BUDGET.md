# FM1 CPU plan — modular Voynich Codex

Status: implementation contract for the first bounded modular signal path.

## Hardware-first rule

The FM1 audio path is a fixed-point, fixed-capacity instrument, not a general Eurorack graph interpreter. The patch is compiled when a character/preset or its topology changes. The sample loop executes only the selected specialized stages in a fixed order.

## First module family

`OSC A/B -> CROSS-MOD -> FOLD -> RESONANCE`

- OSC A/B: phase accumulators and bounded phase increments.
- CROSS-MOD: one selected source-to-phase or source-to-fold connection. Do not calculate both paths unless the patch explicitly selects both.
- FOLD: one waveshaper stage using the existing tested fixed-point primitive; optional second stage only when selected.
- RESONANCE: one bounded state-variable or modal stage. Reuse an existing filter/resonator state only when its ownership and reset semantics are unambiguous.

The modules exchange Q15 audio samples and Q15 control values. Their state lives in the owning voice or effect state; no per-sample allocation, graph traversal, virtual dispatch, or mutable route pointers.

## CPU controls

1. **Compile topology outside the sample loop.** Resolve module IDs, route indices, knob scaling, ratios, coefficients, and active-stage flags at block setup.
2. **Skip inactive stages.** A bypassed module must cost one predictable branch at most, preferably be removed from the compiled stage mask.
3. **Bound work.** The first interactive voice patch has at most four serial audio stages and two audio-rate cross-links. More elaborate patches must replace a stage or run at control rate; they do not grow without limit.
4. **Control-rate modulation.** BLE CC, envelopes, LFOs, sequencer motion and slow feedback amounts are sampled/smoothed once per control block unless an explicitly audio-rate connection is selected.
5. **No expensive math in the sample loop.** No division, modulo, float, trigonometry, allocation, or 64-bit division. Use phase accumulators, lookup tables, shifts, bounded 32-bit multiplies and precomputed increments.
6. **Keep feedback stable.** Clamp each feedback coefficient below unity, add DC control where needed, and smooth coefficient changes. Do not allow arbitrary positive feedback sums.
7. **Preserve dual-core ownership.** A voice's state is written only by the core rendering that voice. Shared modulators use immutable previous-block snapshots or precomputed block values; never introduce same-block cross-core races.
8. **Reset cheaply.** Reset scalar state on note/model changes. Large delay/tube buffers should use valid-length or generation tags where feasible, rather than clearing every sample of memory on a note event.

## Cost tiers

- **Tier 0 — cheap:** phase taps, sign/comparator, gain, sum, ring multiply, simple rectification.
- **Tier 1 — medium:** one fold stage, phase distortion, slew, one-pole smoothing, a single SVF.
- **Tier 2 — expensive:** reciprocal cross-FM, multiple folds, multi-mode resonators, interpolated delay taps.
- **Tier 3 — exceptional:** long feedback networks, multiple delay heads, large modal banks.

A voice patch should normally contain one Tier 2 stage and no more than two Tier 1 stages, with Tier 0 links as needed. Tier 3 belongs in shared FX or an explicitly reduced-polyphony character. This is a starting budget, not a claim of measured cycle counts.

## Measurements required before expanding the graph

For every stage, measure target-toolchain cycles for one sample and one full audio block, plus state bytes per voice. Measure worst case at maximum active voices with both cores enabled and with the fallback single-core path. Record:
- cycles/sample and cycles/block;
- worst-case render time and audio deadline margin;
- static RAM and per-voice state;
- output bounds, silence/DC behavior, feedback stability;
- deterministic equivalence between split-core and single-core rendering.

Do not claim a CPU improvement from host timing. Use the FM1 target build and hardware timing instrumentation for final headroom.

## Visual contract

The visual language is the patch's living second grammar, not a literal patch-bay. A module fragment brightens when its signal is active; a braid thickens with modulation depth; a loop tightens with feedback; a resonant node blooms with energy. The image must be driven by the same compiled topology and block activity values as the sound. Keep the approved base UI and render this as its additional interlinear layer.

## First implementation sequence

1. Keep the current CI-green baseline intact.
2. Extract only the selected Serge cross-multiply and fold operations into small, independently tested primitives.
3. Add a fixed patch descriptor and compile it once per block/patch change.
4. Implement the four-stage path above with one route at a time.
5. Add stage-level tests and target cycle instrumentation before enabling more simultaneous modules.
