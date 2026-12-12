# Serge Codex modular patch architecture

The patch is a fixed signal spine with explicit, bounded return paths. The UI keeps the same module order on every folio; the selected folio changes the drawing and controls, not the underlying navigation grammar.

## Fixed audio spine

`OSC A/B` → `FOLD / RECTIFY` → `SERGE CROSS-MOD` → `FILTER A/B` → `FX` → `OUTPUT`

- **OSC** produces the voice's primary waveform and any model-specific partner orbit.
- **FOLD / RECTIFY** is phase-locked to that voice's oscillator sample. Per-voice ADAA and rectifier history are independent.
- **SERGE CROSS-MOD** keeps carrier and modulator separate. The modulator can be a model's second phase orbit, a resonator state, or the previous-block neighbouring-voice bus.
- **FILTER A/B** is the selected filter world plus the ORGANISM's coupled band-pass. B can modulate A's input and its own frequency; the return is bounded.
- **FX** is downstream of the voice sum and remains a shared effect stage.

## Cross-mod matrix

ROSETTA CROSS-MOD exposes four distinct topologies on MATRIX:

1. **SERGE** — peer phase-modulates the carrier; a folded peer then multiplies it.
2. **RING** — the peer is an audio-rate multiplier; the local return bends carrier phase.
3. **THROUGH-ZERO** — signed peer and local feedback bend phase in opposing directions.
4. **RECIPROCAL** — a delayed peer/feedback path nudges the second orbit, which returns on the next sample.

CROSS-PM controls peer depth, FEEDBACK controls the local return, and SPREAD selects the neighbour in the voice ring. The peer field is double-buffered and one block delayed: voices never read a buffer another core is writing. A private phase orbit remains active when no neighbouring note is sounding, so a single held note is still a complete instrument.

## Feedback rules

- Every audio-rate feedback loop is local to a voice and uses bounded fixed-point state.
- Cross-voice modulation reads only the immutable previous-block buffer.
- Fold ADAA, rectifier DC tracking, oscillator feedback, and filter A/B memory are per voice and reset on note start.
- No routing option can create an empty/zero signal path by itself: each cross-mod topology retains the carrier or a private oscillator orbit.
- The FX stage is not fed back into oscillator phase in this pass; that would require a separately budgeted delayed return and stability tests.

## UI folios

The FOLD module has four linked folios selected with SELECT:

- **TRANSFER CURVE** — nonlinear input/output response and wet blend.
- **PHASE ORBIT** — raw and folded phase-locked waveform traces.
- **RECTIFIER PAIR** — half-wave and full-wave streams.
- **PATCH BAY** — the fixed OSC → FOLD → X-MOD → FILTER → FX spine and its return paths.

The patch bay is a stable overview; the detailed module folios remain independently selectable. The next refinement is to bind the orbit display to a read-only snapshot of the actual selected voice phase and expose the cross-mod topology state in the patch drawing.
