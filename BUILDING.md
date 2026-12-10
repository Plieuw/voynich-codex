# Building

VOYNICH CODEX is built with the JieLi PI32V2 toolchain and the AC79 SDK. The build produces:

| File | Purpose |
| --- | --- |
| `build/felucca.bin` | firmware application |
| `build/loader/ota.bin` | update loader |
| `build/voynich-codex.fwsc` | installable package (app + loader) |

A release build also creates a versioned package and a `build/release-X.Y.Z/` directory with the package, app, SHA-256 sums and licence files.

## Prerequisites

- Python 3, Pillow and fontTools: `pip3 install Pillow fonttools`.
- On Linux x86-64: the JieLi toolchain and AC79 SDK files.
- On macOS or other host architectures: Docker Desktop (the toolchain runs in a Linux x86-64 container).
- The JieLi toolchain: `tools/get_toolchain.sh` installs it under `~/.jieli/toolchain`.
- The AC79 SDK release `AC79NN_SDK_V1.2.1_2023-12-13`. The package needs `cpu/wl82/tools/uboot.boot`, `cfg_tool.bin` and `cfg/eq_cfg_hw.bin`; these are not stored in this repository.

The environment variables `JIELI_TOOLCHAIN` and `AC79_SDK` override the default toolchain and SDK locations. See `tools/build.py` for the exact build inputs and SDK hashes.

## Build

```sh
./build.sh
```

For a versioned release build:

```sh
./build.sh --release 0.2.3
```

The package identity remains the Felucca development identity used by the platform. The user-facing package filenames are `voynich-codex.fwsc` and, where BLE is included, `voynich-codex-ble.fwsc`.

## Build options

The main switches are set in `firmware/src/felucca.c` and can be overridden through the environment:

| Flag | Default | Purpose |
| --- | --- | --- |
| `FELUCCA_FLASH` | 1 | settings storage |
| `FELUCCA_OTA` | 1 | M-UPGRADE update entry (requires flash) |
| `FELUCCA_CDC` | 0 | optional USB serial interface |
| `FELUCCA_UAC` | 1 | USB audio input |
| `FELUCCA_UAC_48K` | 1 | 48 kHz USB audio support |
| `FELUCCA_CPU2` | 1 | second-core voice rendering |
| `FELUCCA_UART` | 1 | TRS MIDI input |

Other USB descriptor layouts are selected with `FELUCCA_USB_LAYOUT`; see `firmware/src/usb.c`.

## Host tests

```sh
tests/run_tests.sh
```

The host suite does not require an FM-1. It covers the synth and event layer (including the 21 oscillator models, knob response, voice handling and one-/two-core output), sanitizers, BLE-MIDI packet encoding/decoding, BLE scanning, flash storage, input debounce and encoders, TRS MIDI, USB descriptors/audio, and the installer against a simulated device.

Run `./build.sh` first if you also want the package-dependent OTA entry and loader tests. The suite additionally checks that firmware code does not introduce 64-bit division, which the target toolchain cannot link.

**A passing host suite is not a hardware test.** It does not validate radio behaviour, actual CPU headroom, RAM use at device startup, audio quality on the FM-1, or recovery. Follow [CLAUDE.md](CLAUDE.md) before installing: use one unit first and keep the FM-1 Transporter available.

## Install

With the FM-1 connected over USB:

```sh
python3 tools/fm1_install.py build/voynich-codex.fwsc
python3 tools/fm1_install.py --info
```

The web installer is available at [plieuw.github.io/voynich-codex](https://plieuw.github.io/voynich-codex/). On a local development copy, serve the site from localhost so browser MIDI permissions work.

If an install fails and the FM-1 no longer starts, recovery may require an [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter). Installing firmware is at your own risk; do not install an untested platform-layer change on every unit.
