# ARP / SEQ Performance Submenu

Status: implementation contract for the second-level performance pages.

## Navigation

The existing ARP and SEQ folios remain the primary pages. Pressing the already-open ARP or SEQ button toggles its second-level **PERFORMANCE** page; pressing it again returns to the player folio. Switching to the other player opens that player's primary folio. HOME continues to open the global VOYNICH MATRIX and must not be repurposed.

Both pages use the same renderer and parameter semantics, but keep independent settings:
- `seq_perf[4]`
- `arp_perf[4]`

The active player selects which parameter bank is edited. Shared code must not imply shared state.

## Four controls

| Control | Meaning | Range / default |
|---|---|---|
| VELOCITY | Overall generated-note velocity scale | 0..127 / 100 |
| ACCENT | Additional accent contribution | 0..127 / 64 |
| PROBABILITY | Probability of a generated hit | 0..127 / 127 |
| HUMANIZE | Bounded deterministic per-step variation | 0..127 / 0 |

The pattern itself is a separate selector, not overloaded onto a knob:
- FOLLOW: preserve incoming held-note velocity / current sequence accent.
- ALTERNATE: alternate strong and soft steps.
- RAMP: cyclic rise and fall.
- RANDOM: deterministic pseudo-random variation, seeded by phrase position.
- CIRCLE: repeating circular accent contour.

The pattern selector should be navigated with ALGORITHM while the PERFORMANCE page is open. SELECT remains available for navigating the folio's linked views.

## Shared velocity calculation

Implement one small integer-only helper used by both SEQ-only and ARP-only / combined playback:

1. Determine the source velocity: incoming held-note velocity when available; otherwise the player's step velocity.
2. Apply the selected pattern as a bounded bipolar offset.
3. Apply accent as a separate additive contribution.
4. Apply humanize as a deterministic, zero-mean bounded offset.
5. Apply probability as a hit decision before dispatch.
6. Apply the overall velocity scale and clamp to MIDI 1..127 for a note that is actually emitted.

The combined ARP+SEQ phrase engine must calculate velocity once per generated event. SEQ accent and ARP pattern must combine, not overwrite each other. A rest or rejected probability hit remains silent; never turn a rest into a note.

## Modulation Matrix

Keep the existing independent live sources:
- SEQ: current sequencer step's bipolar performance value.
- ARP: current arpeggiator step's bipolar performance value.

Add separate ACCENT and VELOCITY sources only when the source table is extended consistently in firmware, UI labels, route editing, persistence validation, and tests. Do not silently repurpose an existing source index. Matrix modulation is downstream of the player calculation and must not alter pitch or gate.

## Persistence and compatibility

Append the two independent parameter banks and pattern selectors to the settings record. Load them only when the stored record length reaches the new appended fields; old settings must retain their current defaults. Save both banks. Keep the existing matrix and legacy settings offsets unchanged.

## Test requirements

- SEQ and ARP banks can be edited independently.
- All five patterns are deterministic for the same phrase position and settings.
- Velocity remains in 1..127 for emitted notes.
- Probability 0 emits no player notes; probability 127 does not suppress valid hits.
- Sequence rests remain rests.
- Accent increases velocity without changing pitch or gate.
- Combined ARP+SEQ uses one composed velocity result.
- Humanize is bounded and repeatable, and its average offset is zero over a complete repeat cycle.
- Old settings records still load; new settings round-trip both banks.
- Matrix SEQ and ARP sources remain distinct and bipolar.

## Performance constraints

Use fixed-point/integer arithmetic only. No per-sample processing, floating point, dynamic allocation, or additional audio buffers. Compute performance values only at player step/event boundaries.
