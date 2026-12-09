# DSP development notes

This branch is an isolated experiment based on VOYNICH CODEX v0.1.8. It changes no FM-1 platform,
USB, BLE, storage, loader, or boot code.

## Implemented in this branch

### Two-input Serge-style multiplier

- `pf_serge()` remains unchanged for existing models.
- `pf_serge_cross(carrier, modulator, drive)` folds the modulator independently and multiplies it
  with the carrier in Q15.
- VOYNICH COMPLEX matrix position 4 now uses the new primitive. Matrix interpolation remains continuous.
- Host tests cover zero-input behaviour, bounded output over a carrier/modulator/drive sweep,
  distinction from the existing self-folding primitive, and odd symmetry with modulator polarity.

This is a new cross-domain interaction, not a claim of a complete hardware Serge wave-multiplier emulation.
The matrix's Serge position uses first-order ADAA on the folded B signal before multiplying by A.
Its previous-input history uses the VOYNICH COMPLEX voice's otherwise-unused `ms[2]` slot, which
`model_clear()` resets on voice start. The A/B waveform memories remain in `ms[0]` and `ms[1]`; ADAA history is isolated in `ms[2]`. The drive is block-rate; the carrier remains instantaneous.
This is selective antialiasing of one nonlinear path, not a claim that the full oscillator is alias-free.
Spectral/alias measurements and FM-1 CPU profiling are still required.

## VOYNICH COMPLEX: two-way oscillator coupling

The current implementation deliberately uses two different coupling domains rather than a symmetric
cross-modulation formula:

- **B → A:** the previous sample of B's folded output offsets A's phase. The phase excursion is
  bounded by the signed Q15 signal and the shared coupling amount.
- **A → B:** A's current output changes B's phase increment through `pr_fm_step()`. This is
  signed, proportional to B's base increment (so the depth behaves as a ratio), and clamped to
  `1 .. 0x7fffffff` before it is added to the phase accumulator.
- **K2 / MOD:** currently controls both directions. The response is intentionally asymmetric:
  B→A is phase modulation; A→B is ratio-scaled frequency modulation. Separate depths would need
  another control source or a carefully designed modulation assignment, not a hidden extra knob.
- **K3 / FOLD:** drives the two cross-controlled fold curves.
- **K4 / MATRIX:** interpolates among the seven output relationships, including the independent
  Serge-style multiplier and phase-warp path.

This preserves the four-knob contract while allowing the two oscillators to behave differently.
The next musical evaluation should compare slow beating, stable harmonic intervals, and high-index
metallic spectra across the ratio range. The phase-increment clamp is a safety bound, not an
anti-aliasing filter; spectral measurements are still required.

## Next engineering steps

1. **Spectral validation:** capture identical, level-matched renders for matrix positions 3–5 over
   the supported note range and fold-drive settings, using the same phase starts and note lengths.
   Compare this branch with the unmodified v0.1.8 build. Record sample rate, note, ratio, drive, matrix
   position, peak/RMS, and FFT window/size with every capture.
2. **ADAA acceptance test:** compare the instantaneous and ADAA Serge paths against an oversampled
   reference of the same continuous input, low-pass filtered before decimation. Report the residual
   error and folded-bin energy separately; a lower total harmonic level alone is not proof of reduced
   aliasing. Include low, middle, and high notes plus slow and fast modulator sweeps. The current host
   primitive tests check bounds/history only; they do not establish spectral improvement.
3. **CPU budget:** measure cycles or render time per sample for both paths, then multiply by the intended
   maximum simultaneous voice count. Keep ADAA only if its audible alias reduction is meaningful and
   the worst-case polyphonic load leaves headroom. Do not extrapolate host timings to the FM-1 target.
   Evaluate other nonlinear paths one at a time; do not oversample every oscillator by default.
3. **Oscillator interaction:** consider separate A-to-B and B-to-A phase/frequency modulation depths,
   with bounded feedback and stable knob interpolation.
4. **Filter interaction:** prototype a selectable audio-rate route from ORGANISM/filter B to oscillator
   phase or fold depth. Keep it opt-in and per-voice.
5. **Voice-start cost:** profile tube/filter state clearing before considering lazy clearing. Any replacement
   must prevent stale delay-line contents from reappearing after voice reuse.
6. **Hardware validation:** host tests are necessary but insufficient. This branch is not approved for
   installation until audio load, RAM, startup, BLE/USB coexistence, and recovery have been checked on
   an FM-1 with a Transporter available.

## Test

Run `tests/run_tests.sh` on a configured host build. The current environment could not reach GitHub
from the local shell, so the new tests have not yet been executed here. Do not describe this branch as
host-tested or FM-1-tested until CI or a local host run reports success.
