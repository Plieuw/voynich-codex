# SYNAPTIC — protocol and behaviour (LIMINAL)

What `LIMINAL_WORKDOCUMENT_v2.0.md` §3–§8 asks, as built. Code: `firmware/src/synaptic.c` (the router, pure C),
`firmware/src/synnet.c` (on the FM-1: the link, the peers, the interactions), `firmware/src/events.c` (the rings to
the audio side). Tests: `tests/synaptic_test.c` (many nodes, one process), `tests/liminal_test.c` (two nodes, one of
them the real firmware code).

## Frames

Every event is one SysEx message, sent over BLE MIDI next to ordinary MIDI:

| Bytes | |
| --- | --- |
| `F0 7D 4C 4D 01` | SysEx, non-commercial ID, "LM", version 1 |
| `type` | 1 HELLO, 2 NOTE ON, 3 NOTE OFF, 4 ALL OFF, 5 LEVELS, 6 GRAFT (reserved), 7 BEAT |
| `ttl` `hops` | hops left (starts at 6), hops taken |
| `src` `dst` (2 + 2) | node IDs, 14 bits each; `dst` 3FFF = everyone |
| `eid` (2) | the source's own event counter, 14 bits |
| `len`, payload, `F7` | up to 16 payload bytes, all 7-bit |

Payloads: NOTE ON / OFF `note vel zones` (zones: the key's DNA, so the peer gives the note the same dimensions);
LEVELS `character mode timbre motion rhythm space`; HELLO `character mode`; BEAT `bpm/2 phase(2)` (14 bits of the beat).

## Work document requirements and how they are met

| Requirement (§) | Here |
| --- | --- |
| unique identity (4.1.1) | 14-bit node ID, random on first start, kept by SAVE; shown in the SYNAPTIC view |
| source, destination, relay (4.1.2) | every node delivers what is for it and passes on what is not |
| logical full mesh (4) | flooding with duplicate suppression; unicast goes the way its destination was last heard; tested on chains, rings, a chain of 9 and failover |
| no master (4.1.4–5) | HELLO is every node's beacon; no node decides for another |
| a node dropping out (4.1.7) | peers forget it after 3.5 s without HELLO and release its notes |
| relay without transformation (4.1.8) | only `ttl` and `hops` change |
| duplicates, loops (6.1) | (source, event ID) remembered for 5 s; TTL 6 |
| note off, stuck notes (6.2) | per-peer held notes; a full ring drops note ons, never note offs; ALL OFF and peer loss release |
| network never blocks audio (8) | router in the main loop; bounded rings both ways; the audio side takes at most 16 a block |
| per-peer SEND / RECEIVE / INFLUENCE (3.2) | the SYNAPTIC view, per peer |
| ECHO, CALL & RESPONSE, MUTATION, GRAFT, FUSION, COLLECTIVE, CASCADE (3.3) | the MODE per peer (README, HANDLEIDING) |
| a technical coordinator without creative authority (4.1.5) | COLLECTIVE: the lowest node ID gives tempo and beat phase, nothing else |
| local autonomy (7) | the keys never wait for the network; with no peers nothing changes |

## Limits (measured or known)

- **One link at a time** (the BLE stack): two FM-1s (DUET), or an FM-1 and a computer or phone. With more links the
  router relays as the tests show, but the FM-1's radio does not offer them yet (docs/VOLGENDE-STAPPEN.md §2).
- Latency: one BLE connection interval (7.5–11.25 ms) plus up to one main-loop wait (the router runs in it too).
- Not yet: Collective Memory; following an external MIDI clock.
