# VOYNICH CODEX

Firmware for the M-VAVE FM-1: an instrument played through the folios of the Voynich manuscript, each its own
oscillator. The manuscript is an inspiration here; nothing is translated or deciphered. Built on LIMINAL beta 0.2 (its
platform, its sound engine and BLE MIDI), with everything else of LIMINAL taken out. Manual (Dutch):
[docs/HANDLEIDING.md](docs/HANDLEIDING.md).

**Beta, not yet tested on an FM-1:** try it on one unit, with an
[FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) at hand in case it does not start.

## The four folios (PRESETS)

| Folio | Pages | Oscillator | KNOB 1 .. 4 |
| --- | --- | --- | --- |
| HERBARIUM | the plants | generative spectral: six rays at f(1 + kS); the spacing S and the accent from a 4-step sequence grown from the last four notes played, in eighths of the tempo | TIMBRE (how far the rays reach), MOTION (vibrato), RHYTHM, SPACE |
| ASTRA | the stars | entropy to harmony: a jittered clock at D x the note counts a divider (D 2..256, dividers in series), a staircase from noise to a clean saw | ENTROPY, DRIFT, RHYTHM, SPACE |
| ROSETTA | the rosettes | a mathematical string of 24 modes, struck at k/24 and at its mirror point | POSITION, MIRROR, PLUCK, SPACE |
| BALNEA | the body | a bloodstream: two oscillators truly morphing sine -> triangle -> saw, phase-distortion cross-modulation, hard sync, four all-passes; a lub-dub heart on the tempo | SIZE, THICK, MERIDIAN, TENSION |

The keys are a plain keyboard (27 keys, OCT- / OCT+); MIDI in on USB, TRS and BLE plays too. ALGORITHM sets the tempo
(HOME + ALGORITHM: how strongly a folio's couplings act), SAVE keeps the settings, GLO opens the BLE MIDI page.

## Install

**https://plieuw.github.io/voynich-codex/** in Chrome or Edge, FM-1 on USB. Until a version is confirmed on an FM-1
the page installs only a file of your own: download `voynich-codex-ble.fwsc` (with BLE MIDI) or `voynich-codex.fwsc`
from the [releases](https://github.com/Plieuw/voynich-codex/releases) and pick it there. Or:
`python3 tools/fm1_install.py voynich-codex-ble.fwsc`.

## Build, test

See [BUILDING.md](BUILDING.md): `./build.sh` makes `build/voynich-codex.fwsc`, `tests/run_tests.sh` runs the host
tests. GitHub Actions builds every push; a release is made with the workflow's `release` input (CLAUDE.md).
**Before installing a beta, read [CLAUDE.md](CLAUDE.md).**

## Layout

The whole firmware is one compilation unit, [`firmware/src/felucca.c`](firmware/src/felucca.c), which includes the
others in order. Platform, Felucca's as HAWK CHUA runs it, unchanged except for the names on its screens and the package
identity: `firmware/hal/`, `firmware/loader/`, `lcd.c`, `gfx.c`, `usb.c`, `midi_uart.c`, `storage*.c`, `ota*.c`,
`panel.c`, `libc.c`, BLE (`ble/`, `ble_app.c`). The app: `main.c`, `audio.c`, `sys.h`, `synth.c` (the folios),
`events.c`, `keys.c`, `ui.c`.

## Licence

GPL-3.0-only, like Felucca; see [LICENSING.md](LICENSING.md) and [CREDITS.md](CREDITS.md).
