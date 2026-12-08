# MODAL baseline: spectral measurements

Status: measurement protocol only. No spectral values are claimed until the host test is built and run.

## Why this comes before a return path

The current MODAL model is eight two-pole resonators. All eight receive the same short pluck excitation; the output is a weighted sum. The forward interaction is a one-way chain: the previous resonator's output contributes to the next resonator's input.

The three STRUCTURE regions select/interpolate three different ratio families in `MODAL_R`:

- harmonic: integer multiples;
- free bar: inharmonic ratios;
- bell: a separate inharmonic family.

COUPLING is the model's MOTION dimension. In `osc_setup()`, it becomes `o->q[0] = k2 * 100`. The general `sys.coupling` value only mixes character dimensions through the character coupling matrix; it is not the MODAL resonator coupling control. MODAL's character matrix is neutral, so the test now avoids setting that unrelated global control.

## What the current host probe proves

`modal_probe()` renders 256 blocks after note-on and records:

- maximum absolute stereo output sample;
- count of output samples exactly at the signed output limits;
- a deterministic hash of the rendered output.

The sweep covers STRUCTURE 0/64/127, COUPLING 0/127, DECAY 0/127, EXCITATION 0/127, and notes 36/84.

These checks are useful for basic audibility, output clipping and repeatability. They do **not** prove that the internal resonator states remain bounded, that the three structures have distinct spectra, or that the FM1 has enough CPU headroom at full polyphony. Output samples at the rails are not a substitute for internal-state telemetry.

## Proposed spectral probe

Add a host-only spectral measurement without changing firmware DSP:

1. Reset the synth, select MODAL by scanning `CHARACTERS[ch].osc == OSC_MODAL`, set all four model dimensions, and trigger one note.
2. Capture a fixed 4096-frame mono window from the stereo sum immediately after the pluck. Apply a Hann window before analysis. The 4096-frame window is about 93 ms at 44.1 kHz and includes the initial excitation and early resonant decay.
3. Compute a small set of Goertzel magnitudes at the eight expected modal frequencies. Derive each frequency using the same integer interpolation as `osc_setup()`: interpolate the appropriate adjacent `MODAL_R` rows from the STRUCTURE control, then multiply the note's phase increment by the interpolated ratio. Exclude frequencies at or above Nyquist.
4. Normalize the eight magnitudes by their sum of squared magnitudes. Also record spectral centroid and the strongest measured modal frequencies. Keep raw peak and rail counts alongside these values.
5. Repeat each case from a reset state. Require deterministic repeat measurements before comparing different parameter settings.

The expected outcome is not that every resonator peak is always equally visible: the output sum, mode weighting, coupling and frequency collisions all affect the observed profile. Instead, compare profiles across the three STRUCTURE regions and across COUPLING 0/mid/max. A structure sweep that produces identical normalized profiles would warrant investigation; a changed profile alone is not proof of musical improvement.

## Minimum comparison matrix

- Notes: 36, 60 and 84 (low, middle and high registers).
- STRUCTURE: 0, 64 and 127.
- COUPLING: 0, 64 and 127.
- DECAY: 0, 64 and 127.
- EXCITATION: 32, 96 and 127.

Start with a reduced matrix that changes one dimension at a time. Expand to the full cross-product only after the measurements are stable and the host runtime is acceptable.

## Acceptance gates before a sparse return prototype

- Repeated identical cases produce identical hashes and spectral measurements.
- The three STRUCTURE families produce explainably different modal profiles at notes where their partials are below Nyquist.
- COUPLING changes the profile progressively without unexpected output rails or runaway energy.
- DECAY changes the measured decay envelope without silently changing the intended STRUCTURE or COUPLING semantics.
- Note stealing, voice reset and switching into MODAL do not inherit stale resonator state.
- Host sanitizer tests pass; target-device CPU and memory are measured separately at the intended voice count.

Only after these baselines are available should a delayed mode-7-to-mode-0 return be prototyped. Keep that return in dedicated model-owned state, preserve the zero-coupling independent-resonator baseline, and measure its stability and CPU cost against the same cases.

## Current limitations

- No spectral measurements are recorded in this document.
- The existing probe checks output rails, not every internal resonator state.
- No host test, sanitizer run, FM1 build or hardware test is claimed by this document.
