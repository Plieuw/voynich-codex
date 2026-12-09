# ROSETTA CROSS-MOD: coupling topology and timing

## Source-level finding

The oscillator reads `xbus[i]` in its sample loop. `xbus` is written only after
`voice_render()` has completed for the current audio block, from the summed voice mix:

```c
xbus[i] = clamp((l[i] + r[i]) >> 2, -32767, 32767);
```

Therefore ROSETTA CROSS-MOD receives the previous block's mono mix. This is a deliberate
one-block feedback boundary, not same-sample mutual modulation.

## Why preserve the block boundary

- Voices may be split across the FM-1's two cores. A same-sample global bus would make
  results depend on which core/voice finished first, or require synchronization inside
  the sample loop.
- The previous-block buffer gives every voice the same stable modulation source.
- It avoids a race between writing the shared bus and reading it from another voice.
- The latency is bounded to one render block and should be treated as part of this model's
  character unless measurements show it is musically unacceptable.

Do not silently replace this with an in-place global feedback bus.

## Proposed two-layer Serge coupling

Keep two distinct topologies available rather than pretending they are equivalent:

1. **Global / inter-voice coupling (ROSETTA CROSS-MOD):** previous-block summed bus,
   with controllable cross-PM depth, local feedback, stereo spread and tone. This is
   deterministic across core scheduling.
2. **Local / intra-pair coupling (VOYNICH COMPLEX):** direct sample-rate A↔B interaction
   inside one voice, with explicitly bounded phase increments and model-local state.

A future model may implement a third topology—small groups of voices coupled through
a fixed-delay ring—but only if its buffer ownership and core synchronization are explicit.

## Required tests before changing the topology

- Confirm `xbus` is zeroed on kill/reset and that the first block after reset is silent
  as a modulation source.
- Verify that one-core, two-core and threaded host renders remain bit-identical.
- Test maximum cross-PM and feedback settings with sustained notes and rapid note changes.
- Measure the audible delay in milliseconds from `CTL / FS`; do not assume the block size.
- Profile worst-case CPU on the FM-1 before adding additional buses or per-sample synchronization.

## Decision

Retain the current previous-block bus. Improve the model around it with tests and clearer
control behaviour; do not convert it to same-sample global feedback. Serge is the shared
design language, but coupling topology remains a per-model musical and engineering choice.
