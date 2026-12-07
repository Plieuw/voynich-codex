# LIMINAL feature matrix (blueprint §12)

Labels: **PROPOSED** (an idea), **IMPLEMENTED** (code present), **HOST-TESTED** (automated tests pass: `tests/`),
**HARDWARE-TESTED** (on a named FM-1 with commit and conditions), **RELEASE-READY**.

| Feature | State | Evidence / tests | Hardware |
| --- | --- | --- | --- |
| Felucca platform, boot, USB, update entry | HARDWARE-TESTED | HAWK CHUA; LIMINAL v0.1.0 | v0.1.0 on the user's FM-1 (5 Dec 2026) |
| Second core always on, fallback to one | HOST-TESTED | liminal_test: every character x mode bit for bit; core 1 stops | v0.1.0 (basis) |
| One `.fwsc` for both flash chips | IMPLEMENTED | fl_id_ok; DIAG shows the JEDEC ID | to confirm per variant |
| Shared event layer, key DNA | HOST-TESTED | liminal_test | v0.1.0 (notes only) |
| Note lifecycle: per-source holding, repeated ons, stray offs, ALL OFF, panic | HOST-TESTED | liminal_test: lifecycle fuzz (6,000 random steps, all sources) | — |
| Morphic engine: 5 dimensions, coupling, MATRIX / MORPH / ECOSYSTEM | HOST-TESTED | liminal_test, ui_shot | — |
| Characters + Species (HERBARIUM, TESLA, MYCELIUM) | HOST-TESTED | liminal_test (in range, two cores), ui_shot | — |
| Play models KEYS, ORBIT, MYCELIUM, FLUX, TOTEM | HOST-TESTED | liminal_test model_tests, fuzz | — |
| Visual worlds CONSTELLATION, ORGANISM, TERRAIN | HOST-TESTED | ui_shot (drawn, nothing off-screen) | redraw cost: DIAG |
| CPU guard | HOST-TESTED | liminal_test (limit, stealing) | thresholds to measure |
| Saved state LIM3 (CRC, versions, migration from LIM2) | HOST-TESTED | ui_shot: round trip, damaged, cut off, LIM2, longer | — |
| DIAG view (audit numbers) | IMPLEMENTED | ui_shot (drawn) | to use |
| BLE MIDI Device / Host | HARDWARE-TESTED in HAWK CHUA; IMPLEMENTED in LIMINAL | ble_midi_test, ble_scan_test | LIMINAL build untested |
| SYNAPTIC router (IDs, dedup, TTL, relay, peer expiry) | HOST-TESTED | synaptic_test: chain, ring, 9-chain, drop-out, failover | one BLE link only |
| DUET interactions PLAY, ECHO, CALL, MUTATION, GRAFT, FUSION, COLLECTIVE, CASCADE | HOST-TESTED | liminal_test against a fake peer | — |
| Behaviour engine REPEAT / ANSWER / VARIATE / DRIFT / BRANCH / REST | PROPOSED | blueprint §5 (CALL and MYCELIUM are early relatives) | — |
| Extra DSP primitive (saturation, partials, resonator) | PROPOSED | after the baseline is measured (blueprint §15.5) | — |
| Musical Memory beyond one state (motifs, lineage) | PROPOSED | | — |
| Multiple BLE links, GATT control plane | PROPOSED | | — |
