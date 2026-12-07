# LIMINAL

**An experimental instrument firmware for the M-VAVE FM-1**, by **plieuwski**. LIMINAL turns the keyboard into a
*Morphic Keyboard*: one key press can drive pitch, timbre, motion, rhythm and space at once
(the concept: [docs/LIMINAL_Morphic_Keyboard_Werkdocument.pdf](docs/LIMINAL_Morphic_Keyboard_Werkdocument.pdf)).

It is [Felucca](https://github.com/hugelton/Felucca)'s platform (by Leo Kuroshita /
Hügelton Instruments, via HAWK CHUA, where it runs on hardware) with everything of HAWK CHUA's instrument taken out, and
this put in:

- **Both cores on.** The AC79's second core is started at power-on and renders every other sounding voice; the output
  is bit for bit what one core makes (`tests/liminal_test.c`). If core 1 ever misreads or stops answering (some FM-1s,
  fm1-x0x#10), core 0 takes its voices back and the screen says CORE 2 OFF; the next power-on tries again.
- **One file for both flash chips.** The FM-1 ships with one of two SPI flash chips (JEDEC 85 60 14 or B3 60 14);
  the same `.fwsc` finds whichever is fitted (`firmware/hal/fm1_flash.h`) for its settings and updates.
- **A shared event layer** (`firmware/src/events.c`): every note from the keys, USB MIDI and TRS MIDI goes through one
  event structure with the key's DNA (the dimensions it drives).
- **The Morphic engine** (`firmware/src/synth.c`): five dimensions per note, couplings, three modes, seven characters.

## What it does now

Every note has a value in five dimensions: **PITCH** (the note), **TIMBRE** (a two-operator phase-modulation voice),
**MOTION** (vibrato, or a random walk), **RHYTHM** (the note pulses at a division of the tempo) and **SPACE** (stereo
place). A **character** sets the levels, the operator ratio, the envelope, the mode, which keys drive which dimensions,
and the **couplings** between dimensions (how pitch colours timbre, timbre moves space, ...): Morphic Coupling.

| Control | |
| --- | --- |
| PRESETS | the character: BASIS, MATRIX (split keyboard: low keys tone, middle motion and place, top rhythm), ORGANISM, PULSE, DREAM, CHAOS, RESONANCE; and the worlds as Species: **HERBARIUM** (growth), **TESLA** (coupled electrical resonance), **MYCELIUM** (distributed interaction), each with its play model, visual world and seed |
| SELECT | the mode: **MATRIX** (a note's values fixed at its start), **MORPH** (sounding notes follow the knobs, gliding), **ECOSYSTEM** (notes act on each other; the levels drift by themselves) |
| KNOB 1..4 | the levels of TIMBRE, MOTION, RHYTHM, SPACE |
| ALGORITHM | the tempo (RHYTHM); with HOME held: the couplings' strength |
| HOME + PRESETS | the play model: **KEYS**, **ORBIT** (neighbouring keys a fifth apart), **MYCELIUM** (each note grows branches of thirds and fifths), **FLUX** (one voice that glides), **TOTEM** (keys start objects that stay: drones, rhythm cells, chords) |
| HOME + SELECT | the visual world: **CONSTELLATION**, **ORGANISM** (one living body, a lobe per voice), **TERRAIN** (the notes as places, each voice a hill) |
| Keys, OCT- / OCT+ | 27 keys at the octave set; out on USB MIDI channel 1 |
| MIDI in | USB and TRS: note on / off (any channel), CC 120 / 123 all off; MIDI notes drive all dimensions |
| SAVE | keeps octave, character, mode, levels, tempo, coupling, play model, world, seed, node ID: one record with a version and a CRC (LIM3; v0.1 / v0.2 settings are taken over) |
| OCT- + OCT+ 5 s | update mode (UBOOT) |
| Screen | the character, the mode, the five zones and their couplings (arcs); the constellation: every sounding voice where it is (across SPACE, up PITCH, a ring for TIMBRE) |
| GLO | 1x the NETWORK view (BLE MIDI), 2x the SYNAPTIC view (below), 3x the DIAG view (the hardware audit's numbers: [docs/engineering/FM1_HARDWARE_PROFILE.md](docs/engineering/FM1_HARDWARE_PROFILE.md)); there KNOB 1..4 are their own |
| PLAY green | lit while the second core works; PLAY red: a BLE MIDI peer connected |

Both cores render: every other sounding voice is on core 1, bit for bit what one core makes. A CPU guard lets fewer
voices sound (down to 4) when the audio runs late, and gives them back after 10 s of headroom. The Dutch manual:
[docs/HANDLEIDING.md](docs/HANDLEIDING.md). One `.fwsc` for both
flash chips the FM-1 ships with.

## BLE MIDI (separate file)

`liminal-ble.fwsc` (every run's `liminal-ble-...` artifact) adds BLE MIDI, the first step towards SYNAPTIC
(`LIMINAL_WORKDOCUMENT_v2.0.md`). The stack, the WL82 radio driver and its HAL are HAWK CHUA's
(`feature/ble-midi-felucca`, [docs/ble/](docs/ble/)) byte for byte, where BLE MIDI works on an FM-1; connecting goes
as on HAWK CHUA's BLE MIDI page. The radio is **off at every power-on**. GLO opens the NETWORK view:

| Knob | |
| --- | --- |
| KNOB 1 BLE MODE | OFF, DEVICE (the FM-1 advertises; a phone, a computer or a HOST FM-1 connects), HOST (the FM-1 scans) |
| KNOB 2 SCAN | start a scan (HOST) |
| KNOB 3 DEVICE | pick a device from those found |
| KNOB 4 LINK | connect to it, or disconnect |

Notes in from BLE play through the event layer like USB and TRS; the keys' notes go out over BLE too; a lost link
releases the peer's notes. Two FM-1s, one DEVICE and one HOST: a DUET. (BLE clock is not followed: LIMINAL has no
external clock yet.) Untested in LIMINAL itself: try it on one FM-1 first.

## SYNAPTIC (two FM-1s, or more)

FM-1s running LIMINAL find each other over the BLE MIDI link and play together as one instrument
([docs/SYNAPTIC.md](docs/SYNAPTIC.md)). Press GLO twice for the SYNAPTIC view: this node, the other nodes and how
each is reached (a line: direct; dotted: through another node). PRESETS picks a peer; for each:

| Knob | |
| --- | --- |
| KNOB 1 MODE | **PLAY** its notes sound here; **ECHO** they sound, and come back a beat later a fifth up; **CALL** its phrase is answered here after a pause, mirrored, and the answer goes back to it; **MUTATION** its zone levels pull ours (by INFLUENCE); **GRAFT** this FM-1 takes its character and levels, ours come back when GRAFT is off; **FUSION** its notes join the harmony sounding here; **COLLECTIVE** one beat for the group (tempo and RHYTHM's grid follow the lowest node ID); **CASCADE** its notes sound here and go on to the other peers a fourth higher |
| KNOB 2 SEND | what it gets from here: NONE, NOTES, LEVELS, ALL |
| KNOB 3 RECEIVE | what is taken from it |
| KNOB 4 INFL. | how strongly it acts here |

A peer's notes carry their key's DNA, so they get the same dimensions here. A peer that goes away has its notes
released. Needs the BLE build; one FM-1 DEVICE, the other HOST (NETWORK view).

## Install

**https://plieuw.github.io/LIMINAL-FM1/** in Chrome or Edge, FM-1 on USB. The page installs the latest full release
(v0.1.0, the basis, confirmed on an FM-1). A newer build that has not yet run on an FM-1 is a beta: open the page with
`?beta`, unzip a run's artifact from GitHub Actions and pick its `liminal.fwsc`.

## Build, test

See [BUILDING.md](BUILDING.md): `./build.sh` makes `build/liminal.fwsc`, `tests/run_tests.sh` runs the host tests,
`python3 tools/fm1_install.py build/liminal.fwsc` installs. GitHub Actions builds every push; the `.fwsc` is the run's
artifact.

**Before installing a beta, read [CLAUDE.md](CLAUDE.md).** Try it on one unit, with an
[FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) at hand in case it does not start.

## Layout

The whole firmware is one compilation unit, [`firmware/src/felucca.c`](firmware/src/felucca.c), which includes the
others in order. Platform, Felucca's as HAWK CHUA runs it, unchanged except for the names on its screens and the package
identity: `firmware/hal/`, `firmware/loader/`, `lcd.c`, `gfx.c`, `usb.c`, `midi_uart.c`, `storage*.c`, `ota*.c`,
`panel.c`, `libc.c`. Trimmed to the bare app (the boot order and the safety nets as they were): `main.c`, `audio.c`.
LIMINAL's own: `sys.h`, `synth.c`, `events.c`, `keys.c`, `ui.c`.

## Licence

GPL-3.0-only, like Felucca; see [LICENSING.md](LICENSING.md) and [CREDITS.md](CREDITS.md).


## Physical interface vision

The complete creative assignment of every physical FM-1 control — while preserving the familiar workflow — is documented in [LIMINAL — THE PHYSICAL INSTRUMENT](docs/LIMINAL_PHYSICAL_INTERFACE_CRAYON.md).


## Reciprocal instrument philosophy

LIMINAL's next design direction — equal creative initiative, musical (not personal) memory, and instrument-first interaction — is documented for all agents in [THE INSTRUMENT THAT PLAYS BACK](docs/LIMINAL_RECIPROCAL_INSTRUMENT_PHILOSOPHY.md).

## World × Synthesis universe

The next synthesis direction is documented in [LIMINAL — THE EVOLVING SYNTHESIS UNIVERSE](docs/LIMINAL_WORLD_SYNTHESIS_UNIVERSE.md). It defines twelve initial synthesis worlds, shared DSP primitives, hybrid crossbreeding, adaptive complexity, Synthesis Seeds and the rules all firmware, DSP and UI agents should follow.

**Design direction:** all worlds are equal creative entry points; synthesis methods may cooperate; complexity adapts to musical need and measured FM1 resources. This is a conceptual baseline, not a claim that the proposed worlds are already implemented or hardware-verified.

## Voynich world family

The [Voynich — The Unreadable Garden](docs/LIMINAL_VOYNICH_WORLD_FAMILY.md) document adds six manuscript-inspired worlds: HERBARIUM, ASTROLABE, BALNEA, COSMOGRAPH, APOTHECA and GLYPH. They extend the shared World × Synthesis architecture and reuse its primitives and bounded crossbreeding approach. The manuscript's script is undeciphered; this is an artistic design inspiration, not a claimed translation or historical reconstruction.


## Visual language — The Playable Canvas

LIMINAL's visual identity is an artistic, eccentric and playful canvas, not a conventional synth dashboard. The shared [Visual Language Archive](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md) gathers the existing visual worlds and invites every agent to invent new ones when inspiration is missing. Graphics should emerge from real musical events and remain expressive without compromising readability, physical playability or realtime audio.


**Generative UI principle:** each visual world uses a small, recognizable grammar of shapes, materials and motion to generate many musical compositions. Variation is expansive; world identity, display readability and FM-1 resource limits remain bounded. See section 12 of the [Visual Language Archive](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md).


## Visual moodboard — shared art direction

The [Playable Canvas moodboard](docs/assets/LIMINAL_PLAYABLE_CANVAS_MOODBOARD.svg) is the shared visual starting point for UI, graphics, DSP and synthesis agents. It is a direction, not a fixed skin: each world keeps a compact visual grammar while generating new musical compositions. Read it together with the [Visual Language Archive](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md).


## FM1 feasibility & implementation blueprint

The shared [LIMINAL — FM1 Feasibility & Implementation Blueprint](docs/engineering/LIMINAL_FM1_FEASIBILITY_IMPLEMENTATION_BLUEPRINT.md) translates the multidimensional sound universe, Musical Behaviour Engine, Musical Memory Garden, Playable Canvas and SYNAPTIC direction into a staged plan for the actual FM1 hardware. It separates repository-described functionality from proposed work and hardware-verified results, defines a required hardware/resource audit, preserves the existing physical controls and realtime safety rules, and gives concrete work packages and release gates to firmware, DSP, behaviour, UI, memory, BLE and QA agents.

**Implementation rule:** measure first; extend the shared engine; keep every phase independently playable. No unverified claims about polyphony, CPU headroom, LEDs, BLE mesh or hardware compatibility.
