# LIMINAL — THE INSTRUMENT THAT PLAYS BACK
## Reciprocal musical intelligence, musical memory and instrument identity

**Status:** shared design direction for all agents  
**Scope:** product philosophy, interaction design, DSP, musical memory, UI and SYNAPTIC  
**Priority:** concept / proposal; implementation and hardware validation remain separate  
**Core choices:** initiative = equal; memory = musical; identity = instrument

---

## 1. Design decision

LIMINAL is first and foremost a **playable musical instrument**. It may listen, respond, initiate and remember, but it must never become an autonomous music system that happens to have hardware controls.

The musician and instrument have equal permission to initiate musical developments, while the musician always retains practical control: accept, alter, ignore, interrupt, mute or return.

LIMINAL remembers **musical material and relationships**, not a personal profile of the musician. Its memory exists to make musical discoveries reusable, transformable and shareable.

The desired experience is reciprocal: neither side dictates the result. Music emerges through an ongoing exchange.

**Design sentence:** LIMINAL does not make music instead of the musician. It makes a musical relationship possible.

## 2. Three foundational commitments

### 2.1 Equal initiative

Both musician and LIMINAL can initiate. “Equal” means reciprocal creative agency, not equal loudness, equal event count or an uncontrolled autonomous mode.

LIMINAL may:
- offer a phrase, rhythmic response, timbral movement or harmonic possibility;
- continue or transform a musical idea already present;
- introduce a contrasting gesture rather than merely copying;
- leave space and wait;
- respond to a gesture from another LIMINAL node.

The musician may always:
- accept or reject a proposal;
- reshape it in real time;
- take over or silence an autonomous contribution;
- reduce or increase LIMINAL's initiative;
- return to a previous musical state.

No generated event should make the instrument feel as if it has taken control away.

### 2.2 Musical memory

Memory stores selected musical discoveries, not user identity or inferred emotions.

Potential memory objects:
- motifs and phrases;
- rhythmic cells and timing relationships;
- harmonic relationships and pitch collections;
- gestures and their expressive contours;
- Morphic states and couplings;
- relationships between voices or SYNAPTIC peers;
- transformations and lineage: how one idea developed from another.

Use three conceptual lifetimes:
1. **Transient:** short-lived events needed for immediate interaction.
2. **Session memory:** selected ideas retained during a playing session.
3. **Seed memory:** explicitly saved musical material that can be recalled, recombined or shared.

Do not permanently store every MIDI event. Memory must be selective, inspectable and under the musician's control. Define storage limits, deletion and export/import behavior before implementation.

### 2.3 Instrument identity

Everything important must remain playable from the FM1 hardware.

- The physical controls remain the primary interface.
- Existing performance mappings and known button combinations must be preserved unless separately validated and deliberately changed.
- No mandatory virtual knobs or deep menu workflow.
- Generated material must be directly performable and alterable.
- Automation must have clear musical behavior and a clear way to intervene.
- Screen graphics explain and deepen the instrument; they do not replace its tactile interface.

The instrument may be intelligent, but its intelligence must be encountered through playing.

---

## 3. Musical Conversation: the interaction cycle

Use this as a conceptual model for reciprocal behavior:

1. **LISTEN** — observe musical events and context.
2. **RESPOND** — offer a fitting musical response, including the choice to remain silent.
3. **INTERACT** — allow the musician to alter, answer or redirect the response.
4. **DEVELOP** — let ideas evolve into phrases, relationships or new states.
5. **REMEMBER** — retain selected discoveries for later reuse.

This is not necessarily a rigid pipeline. The stages can overlap and recur. The implementation should avoid turning the cycle into a visible checklist or mandatory mode.

### What LIMINAL may listen to

Musical context can include:
- note events, velocity and duration;
- timing, pulse, repetition and rhythmic density;
- pitch relationships and harmonic context;
- phrase boundaries and rests;
- changes in TIMBRE, MOTION, RHYTHM and SPACE;
- activity and relationships among local voices;
- permitted events received from SYNAPTIC peers.

Do not infer personal mood, identity or psychological state. Musical analysis should remain about the musical material.

### Response principles

A response should be:
- context-sensitive rather than random;
- bounded in duration, voice count and event rate;
- musically legible and easy to interrupt;
- varied enough to avoid repetitive “AI accompaniment” behavior;
- capable of contrast, not only agreement;
- optional and never compulsory.

Silence, repetition and restraint are valid responses.

---

## 4. Creative Tension

A musical conversation becomes interesting through both agreement and difference.

LIMINAL should not automatically smooth every contrast into a single coherent style. It may preserve or introduce productive tension:
- a steady rhythm against a fluid melodic gesture;
- a stable harmonic ground under changing upper voices;
- a mechanical pulse with organic timbral motion;
- a repeating phrase answered by a contrasting phrase;
- a voice that holds its position while another evolves.

Expose the degree of contrast in musical terms, not as a collection of technical parameters. The goal is expressive tension that the player can understand and shape.

**Rule:** musical coherence is valuable, but uniformity is not the goal.

---

## 5. Three behavioral characters, not three separate instruments

These are proposed behavioral profiles. They should be blendable and may evolve continuously rather than requiring hard mode changes.

| Character | Behavior | Typical use |
|---|---|---|
| **INITIATIVE** | LIMINAL actively proposes and develops material | exploration, generative interplay |
| **DIALOGUE** | initiative alternates and both sides respond | call/response, duet, reciprocal playing |
| **RECEPTIVE** | LIMINAL mostly observes and responds when there is space | sparse playing, attentive accompaniment |

A user should be able to move between these characters without losing the current musical state. The equal-initiative philosophy remains the foundation; the profiles only change how often and how strongly LIMINAL offers material.

---

## 6. Musical Memory Garden

Treat memory as a garden of reusable musical objects, not a flat preset list or an opaque recording archive.

### 6.1 Memory object

A memory object may contain:
- a compact musical representation (notes, durations, velocity contours, rhythmic or harmonic relationships);
- relevant Morphic dimensions and state;
- source and time context where useful;
- transformation history;
- links to related objects;
- user-selected name or tag, if desired.

Avoid storing raw audio unless a later, separately justified feature requires it. The FM1's memory and processing limits must guide the data model.

### 6.2 Memory operations

- **RECALL:** bring an idea back into the current playing context.
- **REPLAY:** hear or perform it again.
- **MUTATE:** transform one or more properties.
- **COMBINE:** recombine two compatible ideas.
- **BRANCH:** preserve the source while developing a new version.
- **SHARE:** send a selected musical object to another node.
- **LET GO:** remove an object from session or persistent memory.

Memory should never silently overwrite the current idea. Make the difference between source, variation and new branch understandable.

### 6.3 Memory Recombination

Example:
- Memory A contains a rhythmic cell.
- Memory B contains a harmonic phrase.
- LIMINAL proposes a new combination.
- The musician can accept, edit, reject or branch it.

Recombination should preserve provenance and avoid destructive editing. The result is a new musical object with links to its sources.

---

## 7. Collective Play: reciprocal identity across FM1 devices

SYNAPTIC should be understood as a conversation among autonomous instruments, not simply as note forwarding.

Each node:
- remains a complete instrument on its own;
- can initiate, respond and remember locally;
- chooses what it sends and receives;
- decides how strongly another node may influence it;
- can contribute a musical memory object when the musician permits it.

A DUET with two FM1s must already be musically meaningful. More devices add possibilities, but must not be a prerequisite for the core experience.

Possible collective behaviors:
- one node proposes a phrase, another answers;
- one node shares a rhythmic seed, another transforms its harmony;
- two nodes preserve contrasting patterns rather than forcing synchronization;
- a selected memory object is passed between nodes and mutated at each stop;
- a group develops a shared structure while each participant retains local control.

No permanent creative master or slave. Technical coordination, if required by the transport, must not imply creative authority.

**Engineering caveat:** logical Full Mesh remains a design goal, not proof of physical BLE mesh capability. Keep logical routing, transport topology and verified FM1 hardware behavior distinct. Validate BLE connection roles, concurrency, latency, relay feasibility and reconnect behavior on real hardware.

---

## 8. Physical interface implications

The existing FM1 physical-interface design remains the reference: `docs/LIMINAL_PHYSICAL_INTERFACE_CRAYON.md`.

This philosophy must not introduce a second layer of confusing control assignments.

The existing four performance roles remain:
- KNOB 1 — TIMBRE / material;
- KNOB 2 — MOTION / movement;
- KNOB 3 — RHYTHM / pulse;
- KNOB 4 — SPACE / world.

Potential interpretation within this design:
- TIMBRE shapes the material of the exchange.
- MOTION shapes how responses evolve and connect.
- RHYTHM shapes conversational timing, density and phrasing.
- SPACE shapes the relationship and placement of voices.

These are design interpretations, not permission to change established firmware mappings without a separate implementation proposal and hardware validation.

The interface should make the current behavioral character and any autonomous contribution legible. The player should be able to intervene immediately using existing controls.

---

## 9. UI: show musical relationships, not AI activity

The screen should help the musician understand what is happening without turning the instrument into a dashboard.

Useful visual information:
- which musical idea is currently active;
- whether a phrase came from the musician, LIMINAL or a peer;
- how an idea relates to an earlier memory;
- which musical dimensions are interacting;
- whether a response is proposed, active or saved;
- how a memory branch developed.

Avoid:
- AI scores or ratings of the musician;
- opaque confidence meters presented as musical truth;
- constant notifications;
- technical event logs in the performance view;
- visual activity that demands attention while playing.

A visual cue should answer a practical question: “What is happening musically, and how can I shape it?”

---

## 10. Product and DSP guardrails

The reciprocal engine must be designed for the FM1's real-time constraints.

- No dynamic allocation, blocking I/O or unbounded work in the audio thread.
- Bound generated event rate, active voices, memory size and transformation depth.
- Prioritize note-off and voice-release safety.
- Keep network, memory management and graphics outside the audio-critical path.
- Use bounded queues and deterministic fallback behavior.
- Provide a reliable way to stop generated contributions and release their voices.
- Prevent feedback loops between local generation and received peer events.
- Track event origin and lineage to avoid accidental re-generation.
- Preserve local instrument operation when BLE or another node disappears.
- Profile CPU, RAM, latency and audio stability on actual FM1 hardware.

Do not claim a behavior is implemented or hardware-verified merely because its design or host-side test exists.

---

## 11. Suggested implementation sequence

### Stage 1 — Instrument-first behavior
Document and test how a player can directly control, interrupt and reshape all existing musical behaviors. Preserve current mappings.

### Stage 2 — Bounded response prototype
Implement one narrowly scoped response behavior (for example, phrase response or rhythmic complement) with clear limits, an immediate stop path and deterministic tests.

### Stage 3 — Musical context extraction
Build compact, bounded representations of phrase, pulse, pitch relationships and rests. Avoid personal or psychological inference.

### Stage 4 — Session memory
Store a small number of explicitly selected musical objects in session memory. Test recall, mutation and safe deletion.

### Stage 5 — Memory recombination
Prototype combining two simple objects while preserving their sources and allowing the musician to reject or branch the result.

### Stage 6 — DUET conversation
Exchange selected musical objects or bounded events between two physical FM1s. Each node must be able to initiate and respond.

### Stage 7 — Collective memory and scale
Only after DUET is reliable, explore shared memory objects, multi-node routing and larger collective structures.

At every stage, maintain a usable standalone instrument and distinguish host-tested from FM1 hardware-verified behavior.

---

## 12. Acceptance criteria

A prototype aligned with this philosophy should demonstrate:

1. The musician can always interrupt or silence LIMINAL-generated material.
2. LIMINAL can initiate a bounded musical response without taking over the instrument.
3. The musician can accept, reject or transform that response.
4. The response can preserve contrast instead of always harmonizing or smoothing.
5. Silence and non-response are valid behaviors.
6. Musical memory stores selected musical objects rather than a personal user profile.
7. A memory object can be recalled without destructively replacing the current idea.
8. Two memory objects can be recombined into a new branch while preserving their sources.
9. Two FM1 nodes can each initiate and respond in a DUET, once verified on hardware.
10. A disconnected peer or disabled intelligence layer does not compromise local play.
11. Physical FM1 controls remain the primary way to shape the instrument.
12. CPU, RAM, voice count, event rate and latency remain bounded and measured.

---

## 13. Questions for the agent team

- What is the smallest musical response that feels genuinely reciprocal rather than like an ordinary sequencer?
- Which musical features can be extracted robustly within the FM1's compute budget?
- How can a generated phrase remain directly playable and easy to interrupt?
- What compact representation is sufficient for useful musical memory?
- How should memory lineage and non-destructive branching be represented?
- Which memory operations belong on the FM1 and which, if any, belong in an external editor?
- How can a DUET exchange musical ideas while remaining robust to BLE latency and disconnection?
- How do we prevent reciprocal generation from becoming an uncontrolled feedback loop?
- How can the screen communicate source and relationships without demanding attention?
- Which tests prove the behavior on host, and which require physical FM1 validation?

---

## 14. Design principles to carry into every subsystem

1. **Reciprocity, not automation:** LIMINAL can initiate, but the musician can always intervene.
2. **Musical memory, not personal profiling:** retain useful musical discoveries, not inferred personal traits.
3. **Instrument first:** intelligence must deepen playability, never replace it.
4. **Contrast is allowed:** do not force every musical relationship into agreement.
5. **Silence is meaningful:** not every opportunity requires a generated response.
6. **Non-destructive creativity:** preserve source ideas when branching or recombining.
7. **Local autonomy:** every FM1 remains musically useful without a network.
8. **Honest evidence:** distinguish design, code, host tests and hardware verification.

## 15. The creative core

**LIMINAL is an instrument with a musical voice, not an agenda.**

It can listen without judging, respond without dominating, remember without profiling, and surprise without taking control.

The musician does not have to think like LIMINAL. LIMINAL must become understandable through playing.

The desired result is not a finished composition or a perfect preset. It is the feeling that a musical idea has emerged through an exchange — something neither side had completely planned, and both can continue to shape.
