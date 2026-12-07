# FM1 hardware profile (blueprint §2, fase 0)

Two kinds of entries: **CODE** (read from the firmware and its build files, commit given) and **MEASURED** (read on an
FM-1 with the method below). Every MEASURED cell is empty until someone fills it in with the firmware version, the
unit's flash chip and the test conditions. Nothing in the CODE column is proof of how the hardware behaves.

## How to measure: the DIAG view

On the FM-1 (v0.3 and later): **GLO three times** opens DIAG. KNOB 1 clears the peaks. Photograph the screen after each
test; write the numbers into the table below.

| Line | What it is | Source |
| --- | --- | --- |
| `DIAG vX NODE nnnn` | firmware version, SYNAPTIC node ID | |
| `FLASH xxxxxx OK SAVED LIM3` | the flash chip's JEDEC ID (which of the two variants), whether flash works, the saved state found at power-on (NONE, LIM2, LIM3, BAD) | `fl_jedec_ram()` at boot |
| `HALF n MAX m / 2901 US LATE l` | microseconds the last audio half took and the longest since the peaks were cleared, out of the 2,901 us a half may take; halves finished after the DMA had moved on (an underrun) | `audio.c`, TIMER4 ticks |
| `CPU n% PEAK m%` | the averaged audio load; the longest half as a share of 2,901 us | |
| `VOICES n ALLOWED a MIN m` | voices sounding; the CPU guard's limit now; the lowest it went | `synth.c`, `audio.c` |
| `CORE 2 ON WAIT w US STACK s` | the second core's state, the longest core 0 waited for it in a half, bytes of its stack used | `hal/fm1_cpu1.h` |
| `RAM d K + p K` | static RAM: .data + .bss, and the pool | `app.ld` symbols |
| `STACK n B` | bytes of the main stack ever used (marked at power-on, the marks still intact counted) | `ui.c` diag_stack |
| `UI n MS MAX m MS` | what one screen frame costs to draw (main loop), now and the longest | `main.c` |
| `NET DROP n` | SYNAPTIC events dropped (full rings or no link) | `events.c`, `synaptic.c` |

### Test matrix (fill in per FM-1 / flash variant)

| # | Condition | HALF MAX | LATE | PEAK | MIN voices | UI MAX | STACK | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | idle, BASIS, KEYS, CONSTELLATION | | | | | | | |
| 2 | 8 notes held, BASIS | | | | | | | |
| 3 | 8 notes held, CHAOS, ECOSYSTEM | | | | | | | |
| 4 | 8 notes held, TESLA | | | | | | | |
| 5 | 3 as above, world ORGANISM | | | | | | | |
| 6 | MYCELIUM play model, fast playing, 60 s | | | | | | | |
| 7 | TOTEM: 6 objects running, RHYTHM 127, 240 BPM | | | | | | | |
| 8 | (BLE build) DEVICE connected, 3 played | | | | | | | |
| 9 | (BLE build) DUET, both playing, SYNAPTIC ECHO | | | | | | | |

Firmware: ______ Unit / flash JEDEC: ______ Date: ______ Tester: ______

## CODE: what the firmware assumes (commit of this document)

| Topic | Value | Where |
| --- | --- | --- |
| Chip | JieLi AC79 family with the WL82 radio; two CPU cores | `firmware/hal/`, docs/ble/ |
| Flash | one of two SPI chips, JEDEC `85 60 14` or `B3 60 14` (1 MiB); the same `.fwsc` for both | `hal/fm1_flash.h` fl_id_ok |
| App in flash | XIP from 0x02000120, up to 0x8DFBC bytes (~568 KiB) | `firmware/app.ld` |
| Saved state | object OBJ_SETTINGS, two copies (A/B) in 4 KiB sectors at 0xFC000 / 0xFD000, up to 3,840 bytes; LIMINAL's record is 32 bytes (LIM3, CRC-32) | `storage.c`, `ui.c` |
| Free for data | OBJ_USER0..7 at 0x97000 + 8 KiB each (not used yet) | `storage.c` |
| Audio | I2S at ~44,117.6 Hz, 24-bit out, halves of 128 frames (2.90 ms), rendered in blocks of 32 | `core.h`, `audio.c` |
| RAM | .data + .bss 72 KiB; pool 360 KiB; RAM code 24 KiB (flash driver, core 1's loop); main stack ~23.75 KiB, interrupt stack ~7.75 KiB, 256-byte guard bands; NOINIT ~15.6 KiB | `app.ld` |
| Voices | 8 (two-operator PM), every other on core 1; CPU guard down to 4 | `synth.c`, `audio.c` |
| Display | ST7789-class 240 x 240, RGB565 on SPI; drawn in canvases up to 240 x 124, only changed bands sent | `lcd.c`, `gfx.c` |
| LEDs | an 11-column matrix under every key and button (one colour each, three levels: off, dim, lit); PLAY has a red and a green LED. LIMINAL uses: keys and buttons lit while pressed (and TOTEM objects), OCT-/OCT+ for the octave, HOME / GLO for the view, PLAY green = core 2, PLAY red = BLE peer, ARP / SEQ = the beat | `hal/fm1_input.h`, `ui.c` ui_leds |
| Keys | 27 keys without velocity (fixed 100), 14 buttons, 7 encoders, MASTER pot | `hal/fm1_input.h`, `panel.c` |
| MIDI | USB (in/out), TRS (in), BLE (separate build); one 64-entry input queue for all; note offs never dropped on overflow (all released) | `usb.c`, `keys.c` |
| BLE | Device or Host, one link at a time, no pairing in Host; radio start pauses audio briefly | docs/ble/BLE-MIDI-FELUCCA.md |

## Conclusions

None yet: they follow the measurements. Until then: no new voice limit, animation rate, BLE peer limit or memory
budget is fixed (blueprint §2).
