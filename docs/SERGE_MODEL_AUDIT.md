# Oscillator model audit — first pass

Branch: `experiment/serge-cross-multiply`

This is a source-level audit, not a claim of completed host or FM-1 hardware validation.
The first pass checked the model setup and sample paths in `firmware/src/osc_models.c`,
the shared fixed-point primitives, and the host test harness.

## Confirmed correction

### MERIDIAN PULSE: bound resonator frequency coefficients

The two SVF frequency coefficients were previously assigned as twice the sine of the
oscillator phase increment, without a clamp. The same file's HYDROPHONE model already
bounds its corresponding coefficients to 50..20000. Since `mo_svf()` consumes these
values as a Q15-like frequency coefficient, allowing values near 65534 can push the
filter outside the intended range and risks unstable or harsh behaviour.

Both MERIDIAN PULSE coefficients are now clamped to 50..20000, matching the established
HYDROPHONE range. This preserves the model's two-orbit excitation and resonator topology;
it does not convert it into another model.

## Other source-level observations to investigate

- **VOYNICH COMPLEX:** the seven-way output matrix is interpolated continuously. Its
  cross-ADAA history uses `ms[2]`; A/B waveform memories remain in `ms[0]` and
  `ms[1]`. Keep this state separation.
- **PHYLLOTAXIS FOLD:** the stage count is bounded to 1..6 and the stage sum is safely
  averaged. Measure the per-sample cost at six stages before increasing complexity.
- **ROSETTA HARMONIC FOLD:** up to sixteen partials are accumulated in three groups and
  folded again. This is a prime candidate for a spectral test; the recurrence and group
  summation should be compared against a high-resolution reference.
- **ROSETTA CROSS-MOD:** it reads the shared previous-block `xbus`. Confirm block
  ordering and whether the intended cross-modulation latency is one block; do not silently
  change this into same-sample feedback.
- **MODAL ARCHITECTURE:** eight resonator states occupy `ms[0..15]`; ensure future
  state-slot changes remain model-local and that note reset clears the full set.
- **TUBE NETWORK:** three delay lines use fixed `TUBE_LEN` storage per voice. Its RAM
  footprint and clear-time cost deserve explicit accounting on the FM-1.
- **ROOT CHAOS / HYDROPHONE / MODAL:** each uses nonlinear or recursive state. Stress
  extreme knob combinations and long sustained notes under sanitizers before expanding
  feedback or coupling.

## Next validation work

1. Add targeted tests for MERIDIAN PULSE at low, middle and high notes and extreme knob
   values; check finite/bounded output and filter-state bounds.
2. Add deterministic spectral diagnostics for VOYNICH COMPLEX, ROSETTA HARMONIC FOLD
   and PHYLLOTAXIS FOLD.
3. Confirm `xbus` production/consumption order for ROSETTA CROSS-MOD.
4. Measure worst-case render time and RAM use for all 17 models on the FM-1 target.

No spectral, timing or physical-hardware measurements are claimed by this document.
