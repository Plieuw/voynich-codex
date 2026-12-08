# MODAL baseline: spectral measurements

Status: host-only diagnostic probe added; no measured values are claimed until the host test is built and run.

## Why this comes before a return path

The current MODAL model is eight two-pole resonators. All eight receive the same short pluck excitation; the output is a weighted sum. The forward interaction is a one-way chain: the previous resonator's output contributes to the next resonator's input.

The three STRUCTURE regions select/interpolate three different ratio families in `MODAL_R`:

- harmonic: integer multiples;
- free bar: inharmonic ratios;
- bell: a separate inharmonic family.

COUPLING is the model's MOTION dimension. In `osc_setup()`, it becomes `o->q[0] = k2 * 100`. The general `sys.coupling` value only mixes character dimensions through the character coupling matrix; it is not the MODAL resonator coupling control. MODAL's character matrix is neutral, so the test avoids setting that unrelated global control.

## Existing time-domain host probe

`modal_probe()` renders 256 blocks after note-on and records:

- maximum absolute stereo output sample;
- count of output samples exactly at the signed output limits;
- a deterministic hash of the rendered output.

The sweep covers STRUCTURE 0/64/127, COUPLING 0/127, DECAY 0/127, EXCITATION 0/127, and notes 36/84.

These checks are useful for basic audibility, output clipping and repeatability. They do **not** prove that the internal resonator states remain bounded, that the three structures have distinct spectra, or that the FM1 has enough CPU headroom at full polyphony. Output samples at the rails are not a substitute for internal-state telemetry.

## Current coarse spectral fingerprint

`modal_spectrum_probe()` adds a host-only overview without changing firmware DSP:

1. Reset the synth, select MODAL by scanning `CHARACTERS[ch].osc == OSC_MODAL`, set all four model dimensions, and trigger one note.
2. Capture 2048 mono frames from the stereo average immediately after the pluck. Apply a Hann window.
3. Evaluate 24 Goertzel probes at logarithmically spaced frequencies from 70 Hz to 10 kHz.
4. Normalize the sampled energies into a 24-bin profile. The reported “sampled-bin centroid” is the energy-weighted average of those probe frequencies.
5. Repeat one identical case and report the maximum per-bin repeat difference. The current tolerance is 0.5%.

This is deliberately a **coarse fingerprint**, not a full FFT spectrum, a precise spectral centroid, or a tracker for the eight actual resonant frequencies. The 24 probe points can miss narrow peaks between bins; the sampled-bin centroid is only a compact comparison statistic. The structure distance is descriptive only: there is no arbitrary minimum-distance assertion until real host measurements are available.

The diagnostic compares STRUCTURE 0 and 127 at note 60, COUPLING 64, DECAY 96 and EXCITATION 96, then repeats STRUCTURE 0. It is intended to expose gross changes and check repeatability, not to decide whether one structure sounds “correct”.

## A more precise follow-up measurement

If the coarse fingerprint shows useful differences, extend it with a targeted modal-frequency probe:

1. Capture a 4096-frame mono window (about 93 ms at 44.1 kHz) and apply a Hann window.
2. Derive the eight expected modal frequencies using the same integer interpolation of adjacent `MODAL_R` rows as `osc_setup()`, multiplied by the note's phase increment.
3. Exclude frequencies at or above Nyquist and compute Goertzel magnitudes at the remaining modal frequencies.
4. Normalize the eight magnitudes by their sum of squared magnitudes. Also record a conventional FFT-derived centroid and strongest peaks if a full spectral view is needed.
5. Repeat each case from reset before comparing parameter settings.

The expected outcome is not that every resonator peak is always equally visible: output summing, mode weighting, coupling and frequency collisions all affect the observed profile. Compare profiles across STRUCTURE regions and COUPLING 0/mid/max. A changed profile alone is not proof of musical improvement.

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
- The coarse fingerprint is not an alias measurement and does not resolve the eight exact modal frequencies.
- The existing probe checks output rails, not every internal resonator state.
- No host test, sanitizer run, FM1 build or hardware test is claimed by this document.
