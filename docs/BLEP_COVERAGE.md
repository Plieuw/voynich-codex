# BLEP coverage and DSP allocation

## Principle

BLEP is for true value discontinuities. Do not blanket-apply it to every oscillator or effect: that wastes FM-1 cycles and can change the intended sound. Smooth nonlinearities should be evaluated with ADAA or selective oversampling instead.

## Implemented

- `pr_saw()`: shared periodic PolyBLEP ramp.
- `pr_pulse()`: variable-width PolyBLEP pulse; `pr_sq()` delegates to 50% pulse.
- `pr_blep_step_q15()`: causal two-sample post-event residual.
- `OSC_ASTRA`: smooths each sample-and-hold level step, including the SUB blend (v0.3.6: synth.c `blep_step`, the
  two-sample residual at the step's sub-sample position; `pr_blep_step_q15` measured -19 dB against -31 dB).
- `OSC_BALNEA`: smooths the discontinuity when oscillator B is hard-reset by oscillator A (the same `blep_step`).

The one-off residual is post-event only, not a full pre-ringing MinBLEP. It is a low-cost first implementation; FFT validation will determine whether a compact MinBLEP table is worth the memory and CPU.

## Oscillator audit

| Oscillator | Signal type | BLEP decision |
|---|---|---|
| HERBARIUM | Sine partial bank | No; continuous |
| ASTRA | Clocked staircase / sample-and-hold | Yes; step residual implemented |
| ROSETTA | Modal sine sum | No; continuous |
| BALNEA | Piecewise triangle/sine morph, hard sync | Sync residual implemented; triangle corners are slope changes |
| VOYNICH COMPLEX | Sine pair, FM/PM, smooth fold matrix | No; ADAA/oversampling for nonlinear stages |
| PHYLLOTAXIS FOLD | Smooth sine-driven fold cascade | No; ADAA candidate |
| ROOT DISTORTION | Phase bend, asymmetric fold, saturation | No BLEP; ADAA candidate |
| BLOOM MULTIPLIER | Sine products and smooth folds | No |
| CHEBYSHEV BLOOM | Polynomial waveshaping | No BLEP; ADAA/oversampling candidate |
| ROOT CHAOS | Sine FM and smoothed feedback | No while phase remains continuous |
| ASTRA DUAL PHASE | Sine phase distortion and phase pull | No while phase remains continuous |
| ORBITAL FM | Sine FM | No |
| ZODIAC RINGMOD | Sine ring/sideband products | No |
| VECTOR PHASE TERRAIN | Continuous sine surface | No |
| ROSETTA HARMONIC FOLD | Sine partial sum and smooth folds | No BLEP |
| ROSETTA CROSS-MOD | Sine phase network and smoothed feedback | No |
| MODAL ARCHITECTURE | Damped resonant modes | No |
| FRACTAL PHASE | Recursive smooth phase/fold interaction | No BLEP |
| HYDROPHONE | Noise and coupled resonators | No periodic step waveform |
| TUBE NETWORK | Waveguides with lossy reflections | No; interpolation/damping are appropriate |
| MERIDIAN PULSE | Crossing-triggered noise excitation | No periodic pulse waveform; transient is intentional |

## FX and filter audit

| DSP area | Appropriate treatment |
|---|---|
| Delay / multi-tap / FDN | Fractional interpolation; no BLEP |
| Pitch shifter | Crossfaded taps and windowing; no BLEP |
| Granular FX | Windowed grains; no BLEP |
| FX formant / SVF | Stable recursive filtering; no BLEP |
| FX ORGANIC soft drive | Smooth polynomial clip; ADAA may help if FFT shows alias energy |
| Filter CASCADE / ORGANISM saturation | Smooth polynomial saturation; ADAA candidate, not BLEP |
| All-pass / linear filters | No BLEP |

## FM-1 constraints and validation

- No floating point, dynamic allocation, locks, or 64-bit division in the audio path.
- Run `tests/run_tests.sh` and the firmware workflow.
- FFT-compare ASTRA step and BALNEA sync before/after; separate intended harmonics from alias energy.
- Sweep high notes, clock rates, sync ratios, phase modulation and waveform morph.
- Measure worst-case cycles at eight voices on real FM-1 hardware.
- Only consider MinBLEP tables or oversampling if the measured audible gain justifies their memory and CPU cost.
