# VOYNICH CODEX

Firmware for the M-VAVE FM-1: an instrument played through four families of folios inspired by the Voynich manuscript. Each family contains its own oscillator models; the manuscript is an artistic and structural inspiration, not a decipherment.

**21 oscillator models, four families, 128 composed presets.** ALGORITHM selects the oscillator model; PRESETS selects a composed sound. The four original folios are HERBARIUM, ASTRA, ROSETTA and BALNEA. Seventeen further models extend those families, with VOYNICH COMPLEX as the final model.

Built on LIMINAL beta 0.2 (platform, sound engine and BLE MIDI), with the rest of LIMINAL removed. Manual (Dutch): [docs/HANDLEIDING.md](docs/HANDLEIDING.md).

**Beta status:** the current firmware build and host tests pass. It has been reported working on an FM-1, but every new build still needs its own hardware check. Keep an [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) available for recovery; do not treat a green host test as proof of hardware safety.

## The four folios (families)

| Folio | Pages | Original oscillator | KNOB 1 .. 4 |
| --- | --- | --- | --- |
| HERBARIUM | the plants | generative spectral: six rays at f(1 + kS); spacing and accent from a 4-step sequence grown from the last four notes | REACH, WIND, SEQ DEPTH, STEP RATE |
| ASTRA | the stars | entropy to harmony: jittered clock and serial dividers, from sample-and-hold to a clean saw | ENTROPY, DRIFT, SERIES, SUB |
| ROSETTA | the rosettes | mathematical string of 24 modes, struck at k/24 and its mirror point | POSITION, MIRROR, PLUCK, DECAY |
| BALNEA | the body | two morphing oscillators, phase-distortion cross-modulation, hard sync and four all-passes | SIZE, THICK, MERIDIAN, TENSION |

The other 17 models are listed in [the Dutch manual](docs/HANDLEIDING.md). The keys are a plain keyboard (27 keys, OCT- / OCT+); MIDI in on USB, TRS and BLE plays too. HOME + ALGORITHM adjusts the tempo; SAVE keeps settings; GLO opens the BLE MIDI page.

## Install

Open **https://plieuw.github.io/voynich-codex/** in Chrome or Edge with the FM-1 connected by USB. Until a release has been confirmed on hardware, the page offers a file of your own: download `voynich-codex-ble.fwsc` (BLE MIDI) or `voynich-codex.fwsc` from the [Actions run artifacts](https://github.com/Plieuw/voynich-codex/actions) or [releases](https://github.com/Plieuw/voynich-codex/releases), then select it in the installer. Or use `python3 tools/fm1_install.py voynich-codex.fwsc`.

## Build and test

See [BUILDING.md](BUILDING.md): `./build.sh` creates `build/voynich-codex.fwsc`; `tests/run_tests.sh` runs the host suite. GitHub Actions builds on every push. A release is created through the firmware workflow's `release` input; read [CLAUDE.md](CLAUDE.md) before publishing or installing a beta.

## Layout

The firmware is one compilation unit, [`firmware/src/felucca.c`](firmware/src/felucca.c), which includes the other sources in order. The platform layer is in `firmware/hal/`, `firmware/loader/`, and the Felucca support files. The app is in `firmware/src/`: `synth.c` (voice engine and original folios), `osc_models.c` (the additional oscillator models), `filter.c`, `fx.c`, `folio_ui.c`, `folio_models_ui.c`, `ui.c`, and the event, MIDI and storage layers.

## Licence

GPL-3.0-only; see [LICENSING.md](LICENSING.md) and [CREDITS.md](CREDITS.md).
