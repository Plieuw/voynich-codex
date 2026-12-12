# Voynich Codex — Modular Signal Network

Status: implementation direction for the Serge / Ensoniq expansion. The current UI remains the approved visual baseline; this document defines sound-engine behavior and how existing folio themes should reveal it without introducing a generic patch-cable screen.

## Design rule

Treat every sound source and processor as a node in one small, bounded signal graph. A folio is a *view* of that graph, not a separate synth architecture. The same modulation source can be routed to oscillator phase, fold amount, filter character, delay feedback, or reverb motion. Routes are musical relationships, not arbitrary unrestricted patching.

## Signal graph

- Sources: oscillator A/B/C, envelope, LFO, velocity, aftertouch/expression CC, sequencer motion, BLE CC 74 (Timbre), BLE CC 11 (Expression).
- Destinations: oscillator ratio/phase/fold, cross-mod depth, filter cutoff/shape, delay time/feedback, reverb density/size/modulation, output expression.
- Route controls: source, destination, amount, polarity/curve, slew. Limit active routes to a small fixed count; no heap allocation and no per-sample graph traversal.
- Compile routes into fixed-point destination accumulators at control rate. Audio-rate sources may use direct specialized paths; all amounts are clamped and smoothed.
- Protect note events: modulation routes never write note, gate, pitch, or voice-allocation state unless an explicit pitch destination is later designed and enabled.

## Folio views

### HERBARIUM — growth and branching
Show source-to-destination relationships as roots, stems and leaves. Roots represent sources; branches represent routes; leaf motion/brightness represents amount and activity. Useful pairings: oscillator A to fold, envelope to filter, BLE Timbre to spectral balance, BLE Expression to post-FX level.

### ASTRA — orbital coupling
Show oscillators and modulators as orbiting bodies. Orbit speed represents frequency/ratio; orbital pull represents cross-modulation depth; eccentricity represents phase modulation. Reverb modulation can appear as a slowly moving outer orbit.

### ROSETTES — nine-node topology
Show a compact nine-node network for oscillator, filter, delay and reverb relationships. The nine rosettes are not nine independent DSP engines: they are nine visual connection points into the same bounded graph. Selecting a node exposes its compatible routes using the existing controls.

### CODEX / alchemical transformations
Show the signal as a sequence of transformations: multiply, fold, rectify, resonate, diffuse, reflect. This view is suited to Serge waveshaping and Ensoniq-style delay/reverb feedback. It should communicate *what transforms what*, not expose raw engineering labels.

## Serge oscillator family

- Triplex: three phase-related cores, reciprocal FM and selectable sum/product/fold output relationships.
- Mirror: a carrier and phase-warped partner feeding mirrored folding curves.
- Future extensions: comparator / slope-family pulse shaping, variable symmetry, feedback FM, and cross-folding. Each should have a distinct signal path rather than another parameter preset over one shared oscillator.

## Ensoniq-inspired effects family

Build from the existing fixed-point delay lines, FDN, comb/allpass and interpolation primitives. Prioritize:
- Orbit Delay: multi-tap stereo delay with cross-feedback and tempo divisions.
- Transwave: modulated delay read heads for moving pitch/phase color (bounded, smoothed).
- Diffusion Reverb: input diffuser stages feeding a small FDN.
- Bloom Reverb: predelay + transient diffusion + slowly rising late-field density.
- Shimmer / Harmonic Reverb: pitch-shifted feedback path with strict feedback limiting and DC control.

Do not copy proprietary algorithms or claim exact hardware emulation; use the broad musical design vocabulary as inspiration.

## FM1 implementation constraints

- Fixed-size state, no dynamic allocation in audio processing.
- Prefer Q15/Q31 fixed-point; avoid floating point and 64-bit division in the sample loop.
- Bound every feedback path below unity and clamp internal state.
- Smooth parameter changes; avoid abrupt delay-head jumps.
- Reuse the current DSP primitives where they are correct; add new primitives only with isolated unit tests.
- Measure worst-case cycles and state RAM for every new model/effect.
- Add host tests for bounds, silence/DC behavior, stereo decorrelation, impulse response, parameter extremes and state reset.

## Acceptance and UI contract

- Do not replace or redesign the approved UI.
- New oscillator/effect entries should use the existing model/FX selection mechanisms and folio artwork conventions.
- Each folio view should reveal the same underlying route state; changing views must not change sound.
- UI screenshots and gallery tests must remain stable unless a deliberately approved new folio illustration is added.
- Hardware testing is required for BLE controller interoperability, subjective musical behavior, and final CPU headroom; host tests and CI must be exhausted first.
