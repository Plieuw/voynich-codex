# Serge-inspired design language across the oscillator models

Status: design specification for the experimental `experiment/serge-cross-multiply` branch.
This document does not claim that every model is a Serge circuit emulation. Serge is the
shared *design language*: nonlinear functions, signal relationships, feedback and modulation
are treated as playable building blocks. Each folio keeps its own topology, time behaviour
and musical identity.

## The shared vocabulary

The following ideas may be shared as small DSP primitives, where they are mathematically
appropriate:

- **Fold / shape:** sine folding, wave multiplication, asymmetric shaping, wrap, phase
  distortion and spectral shaping.
- **Cross-multiply:** keep carrier and modulator as separate signals; fold the modulator, then
  multiply it with the carrier. Use a continuous dry-to-multiplied morph where the model's
  existing control assignment permits it.
- **Multiply / combine:** ring multiplication, amplitude multiplication, sum/difference,
  rectification and cross-domain multiplication.
- **Modulate:** phase modulation, frequency modulation, sync, dynamic fold-depth modulation
  and audio-rate parameter modulation.
- **Couple / feedback:** one process influences another; feedback must have bounded gain,
  explicit state, and a defined reset behaviour.
- **Move between relationships:** continuous morphing between meaningful signal paths rather
  than switching between unrelated presets.

A primitive is shared only when its input/output contract and numerical behaviour are genuinely
the same. Do not force every model through one generic oscillator core.

## Model-by-model interpretation

| Model | Serge-related principle | Preserve as its own identity |
| --- | --- | --- |
| VOYNICH COMPLEX | Two independent oscillators, asymmetric A↔B phase/frequency coupling, crossed folding, ring and Serge cross-multiplication | The two-way coupled instrument and its seven-position output matrix |
| PHYLLOTAXIS FOLD | Cascaded nonlinear stages; each stage modulates the next stage's depth and K4 morphs each stage from folding toward two-signal Serge cross-multiplication with the preceding stage | Parallel/serial leaf growth and stage-spacing behaviour |
| ROOT DISTORTION | Phase bending, asymmetric fold and a sub-octave control signal | The root-driven curve movement; do not turn it into a generic fold stack |
| BLOOM MULTIPLIER | Repeated wave multiplication with evolving drive | Note-triggered bloom envelope and staged accumulation |
| CHEBYSHEV BLOOM | Polynomial waveshaping followed by folding | Harmonic weighting and odd/even control |
| ROOT CHAOS | Mutual frequency modulation and nonlinear feedback | Its bounded, slowly tamed chaotic orbit; keep stability controls explicit |
| ASTRA DUAL PHASE | Cross-phase modulation and sync between two phase orbits | Difference-driven phase terrain and orbit relationship |
| ORBITAL FM | Ratio-based FM with feedback and continuous ratio drift | The transition between locked partials and drifting inharmonic motion |
| ZODIAC RINGMOD | Ring multiplication, AM balance and sideband selection | Tempo-stepped scale ratios and musical/in-harmonic progression |
| VECTOR PHASE TERRAIN | Two phase sources address a shared nonlinear surface | The two-dimensional terrain and its orbit/motion controls |
| ROSETTA HARMONIC FOLD | Multiple partial groups folded and recombined | The 24-partial architecture, phase offsets and group symmetry |
| ROSETTA CROSS-MOD | Multi-operator phase coupling and feedback | The eight-way network; avoid collapsing it into a two-oscillator template |
| MODAL ARCHITECTURE | Coupled resonant operators and nonlinear excitation | Modal ratios, decay, excitation and physical-resonance character |
| FRACTAL PHASE | Recursive phase distortion at multiple scales | Its iterative, evolving time structure |
| HYDROPHONE | Coupled resonant paths, nonlinear feedback and pressure-driven excitation | Breath/noise source and fluid-like resonant movement |
| TUBE NETWORK | Cross-coupled delay/waveguide paths with controlled reflection | Propagation time, reflection and tube-length behaviour |
| MERIDIAN PULSE | Intersecting phase orbits trigger resonant events | The figure-eight crossing and pulse/resonator relationship |

## Architecture rules

1. **Keep identity before uniformity.** The model's topology and musical behaviour are primary.
2. **Share mathematics, not whole signal chains.** Reuse a primitive only when it represents the
   same operation. Keep model-specific ordering, scaling and state local.
3. **Make modulation a first-class signal.** Prefer explicit audio-rate routes over hidden
   parameter side effects. Keep block-rate controls distinct from sample-rate modulation.
4. **Bound every feedback loop.** Document gain, clamp phase increments where necessary, and
   ensure state cannot overflow or run away at extreme knob settings.
5. **Make state ownership explicit.** Each model must document its use of voice state slots,
   clear all required state on voice reuse, and never alias two simultaneously live memories.
6. **Keep alias control selective.** ADAA or oversampling belongs on measured nonlinear paths,
   not automatically on every model. Compare against an oversampled reference and profile
   target CPU before adopting it broadly.
7. **Preserve four-knob musical coherence.** Shared concepts may have familiar meanings, but
   each model may assign them differently when that supports its identity. UI labels and visual
   feedback must explain the local meaning.
8. **FM-1 constraints remain binding.** Bounded loops, fixed memory, predictable per-voice cost,
   and no unmeasured increase in polyphonic CPU load.

## Implementation sequence

1. Treat the current VOYNICH COMPLEX Serge path as the reference experiment, not as a universal
   template.
2. Audit each model for its signal graph, modulation direction, feedback bound, state ownership,
   alias risk and worst-case operations per sample.
3. Extract only proven common primitives into `dsp_prim.h`; keep model orchestration in
   `osc_models.c`.
4. Add one model adaptation at a time with deterministic host tests and spectral comparisons.
5. Measure FM-1 CPU and memory before enabling expensive paths across multiple voices.

## Explicit non-goals

- No blanket conversion of every model into a Serge wave multiplier.
- No replacement of modal, waveguide, polynomial or phase-terrain synthesis with a generic
  folder.
- No claim that a Serge-inspired mathematical primitive is an exact historical circuit model.
- No broad ADAA/oversampling rollout without spectral evidence and target profiling.
