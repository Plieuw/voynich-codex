# AHAE — Adaptive Hybrid Anti-Aliasing Engine

Status: **scaffold and host unit test only**. Not yet connected to the audio render path and not approved for FM-1 installation.

## Repository fit

The current branch already contains useful primitives in `firmware/src/dsp_prim.h`:

- `pr_saw()`: PolyBLEP-style saw transition correction.
- `pr_sq()`: square wave built from the corrected saw.
- `pf_sine_adaa()`: first-order ADAA sine-fold path.
- `pf_serge_cross_adaa()`: ADAA applied to the independently folded modulator of the two-input Serge-style multiplier.

AHAE must reuse and validate these primitives rather than introduce a parallel C++ floating-point DSP layer. The firmware is C and uses Q15/fixed-point conventions; the FM-1 target also has constraints around 64-bit arithmetic and code generation.

## Initial scaffold

`firmware/src/ahae.h` provides:

1. A fixed-point spectral-activity heuristic (carrier, modulation, nonlinear activity).
2. A four-level quality vocabulary.
3. A per-module measured-cost profile.
4. A budget chooser that never silently violates a module's minimum quality.
5. Two-block hysteresis for quality reductions.

The estimator is deliberately a heuristic. It is not an FFT, does not measure alias energy, and cannot prove that a signal is band-limited. Its inputs must be derived by each module; arbitrary knob values should not be treated as calibrated spectral measurements.

## Scheduler contract

- Call the selector at a safe audio-block boundary, not per sample.
- Supply costs measured on the actual FM-1 target, per module and quality profile.
- Keep all buffers statically allocated.
- Do not allocate, lock, wait, or perform I/O in the audio path.
- Quality transitions must preserve phase/state and avoid discontinuities; this header does not implement transitions or oversampling filters.
- If the configured minimum quality does not fit the remaining budget, the chooser reports `budget_overrun`. The caller must handle this explicitly; it must not silently lower the module below its minimum.
- The scheduler must ultimately consider all active modules together. This initial helper makes a local decision from a supplied remaining-cycle budget and is not yet a global optimizer.

## Quality levels

Q0–Q3 are abstract module profiles, not fixed oversampling factors. A BLEP oscillator, an ADAA folder, and a wavetable oscillator need different processing paths. Do not equate Q1/Q2/Q3 with 2x/4x/8x oversampling globally.

## Required validation before integration

1. **Primitive correctness:** test PolyBLEP at low/high pitch, pulse-width extremes, and pitch modulation. Check phase continuity and bounded output.
2. **ADAA spectral comparison:** compare the existing fixed-point ADAA path with an oversampled, low-pass-filtered reference using identical input, level, phase, and duration. Report alias-band energy separately from harmonic energy.
3. **Wavefolder stress:** sweep drive, input amplitude, and modulation rate; include rapid parameter changes and voice resets.
4. **CPU profiling:** measure worst-case cycles per block on the FM-1 for each profile. Host timings are not target timings.
5. **Polyphony:** test 1–8 active voices and combined nonlinear modules; preserve audio deadline headroom.
6. **Transition testing:** switch quality at block boundaries and measure discontinuity, latency, phase, and envelope continuity.

## Integration plan

1. Validate existing `dsp_prim.h` primitives and establish baseline spectral captures.
2. Add target-measured cost profiles for each module.
3. Add a global resource allocator across active voices and modules.
4. Implement only the oversampling filters and ADAA variants that measurements justify.
5. Integrate one module at a time, beginning with the Serge cross-multiply/wavefolder path.
6. Run `tests/run_tests.sh`, firmware build, and FM-1 hardware tests before enabling the scheduler by default.

## Host test

`tests/ahae_test.c` checks the fixed-point estimator, quality selection, hysteresis, and minimum-quality overrun behavior. It does not test audio spectra or hardware timing.

## BLEP coverage

BLEP is applied only to actual step discontinuities. The shared primitives in
`dsp_prim.h` provide PolyBLEP ramp and variable-width pulse correction plus a
causal two-sample residual for a one-off reset. The ASTRA sample-and-hold
staircase and BALNEA hard-sync reset use that residual. Smooth sine/FM/PM
models, modal oscillators, filters, and delay-based effects do not receive
blanket BLEP processing. Their nonlinear stages are candidates for ADAA or
selective oversampling, while delay/grain/pitch-shift paths use interpolation
and crossfaded windows.

The one-off residual is intentionally a small causal approximation, not a
full MinBLEP. Its spectral benefit and CPU cost still require FFT and FM-1
measurement before release.
