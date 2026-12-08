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
The current primitive is nonlinear and can generate harmonics; spectral/alias measurements are still required.

## Next engineering steps

1. **Spectral validation:** capture FFT/alias measurements for VOYNICH COMPLEX matrix positions 3–5 over
   the supported note range and drive settings. Compare against the unmodified v0.1.8 build.
2. **Anti-aliasing:** evaluate ADAA or selective oversampling for nonlinear paths. Do not oversample every
   oscillator by default; measure CPU cost on the FM-1 target.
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
