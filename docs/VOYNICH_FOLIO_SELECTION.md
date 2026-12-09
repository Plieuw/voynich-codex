# Voynich folio selection — v0.1

This is the selected folio-reference map for the living, procedural FM-1 drawings.
The folios are visual references, not claims about the manuscript's meaning.

| Screen / drawing | Selected folio | Decision |
|---|---:|---|
| 00 — Splash | f1r | Opening-page reference |
| 04 — BALNEA | f78v | Replace the broad bathing-section reference |
| 09 — ROOT CHAOS | f49v | Replace f49r |
| 12 — ZODIAC RINGMOD | f71r | Replace f70v |
| 18 — HYDROPHONE | f76v | Replace f75r |
| 19 — TUBE NETWORK | f82v | Keep |
| 20 — MERIDIAN PULSE | f68v3 | Replace f78r |
| 21 — VOYNICH COMPLEX | f85v–86r | Keep the rosettes foldout |
| 31 — ADSR | f9v | New botanical-stage reference |
| 39 — ORGANISM | f84r | Selected organism reference |
| 46 / 47 — FX MUTATION | f86v3 / f57v | Primary / secondary visual references |
| 48 — FX TEXTURE | f84v | Replace f93r |
| 51 — FILTER / PIPE | f79r | Replace f82v for this filter world; the TUBE NETWORK oscillator keeps f82v |
| 53 — FILTER / FORMANT | f75v | Replace f76v |
| 54 — FILTER / CASCADE | f76v | Replace f79r |
| 55 — FILTER / COLLECTIVE | f84r | Keep |

## Rendering note

The FM-1 does not load manuscript scans as screen backgrounds. Each page is drawn procedurally in C and animated from synthesis state, voices, envelopes, and knob values. These changes update the folio references and design map; they do not paste raster manuscript pages into the firmware. The procedural artwork remains the instrument's own interpretation so it can stay animated and legible on the 240×240 display.

The screenshot gallery should be regenerated from the firmware build to verify the result on the host renderer. Hardware appearance and performance still require a real FM-1 test.
