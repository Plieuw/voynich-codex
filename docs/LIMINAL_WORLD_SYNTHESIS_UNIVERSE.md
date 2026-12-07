# LIMINAL — THE EVOLVING SYNTHESIS UNIVERSE
## Shared design foundation for firmware, DSP, UI and architecture agents

**Status:** Conceptual design baseline; not an implementation claim  
**Scope:** FM1 synthesis architecture, world model, crossbreeding, adaptive complexity and visual representation  
**Audience:** All AI agents and human contributors working in LIMINAL  
**Relationship:** Extends the Morphic Keyboard, reciprocal-instrument philosophy, FX/Harmonic Canvas, Modulation & Envelope Playground and physical-interface specification.

---

## 1. Executive direction

LIMINAL is conceived as an **evolving universe of hybrid synthesis principles**.

The worlds are equal creative entry points. Mathematics, electricity, plant growth, physical resonance, fluid behaviour and other natural or abstract systems are not competing sound engines. They are different ways to describe, generate, organize and transform musical behaviour.

The selected architectural direction is:

- **World structure:** all worlds are equally valid; no single world is the permanent master.
- **Synthesis collaboration:** hybrid; different synthesis methods may cooperate in one instrument.
- **Model complexity:** adaptive; complexity may scale with musical need and verified hardware capacity.

**Design sentence: ONE UNIVERSE. MANY WAYS TO MAKE SOUND.**

LIMINAL should not merely select a sound. It should let the musician explore relationships between principles that produce sound.

This document is a design baseline for agents. It does not assert that any proposed world, algorithm, crossbreeding combination or visual behaviour is already implemented or validated on FM1 hardware.

## 2. Core architecture: WORLD × SYNTHESIS

Keep the concept of a world separate from the implementation of a synthesis algorithm.

### 2.1 WORLD

A WORLD defines a generative principle, behaviour or conceptual lens. It describes how musical structures may emerge, interact and evolve.

Examples:
- FRACTAL: recursion and self-similarity.
- TESLA: coupled electrical resonance.
- MYCELIUM: distributed interaction.
- PHYLLOTAXIS: growth patterns and mathematical proportions.

### 2.2 SYNTHESIS PRIMITIVES

Primitives are reusable DSP building blocks. They must be implemented independently of the visual identity of any one world.

Candidate primitives:
- Oscillators and phase accumulators.
- Phase modulation and frequency modulation.
- Additive and partial-based synthesis.
- Wavetable and waveshaping operators.
- Waveguides and delay-line models.
- Modal and coupled resonators.
- Filters and filter networks.
- Nonlinear transfer functions and saturation.
- Noise and stochastic excitation.
- Envelopes, transient generators and followers.
- LFOs, phase networks and other modulators.
- Feedback and bounded cross-coupling.
- Spatial and stereo operators.

Not every primitive is appropriate for every FM1 build. DSP agents must profile cost, memory, aliasing, stability and voice scaling before selecting an implementation.

### 2.3 COUPLING & EVOLUTION

This layer connects primitives and worlds. It defines:
- Which signals or parameters are coupled.
- Whether coupling is one-way, reciprocal or time-varying.
- How a structure grows, branches, resonates or changes.
- How musical state influences synthesis behaviour.
- How the musician can constrain, guide or interrupt evolution.

### 2.4 MUSICAL EXPRESSION

The final result must remain directly playable through LIMINAL's established musical dimensions:
- PITCH — harmonic identity and pitch relationships.
- TIMBRE — material, spectrum and resonance.
- MOTION — gesture and change through time.
- RHYTHM — pulse, articulation and temporal organization.
- SPACE — spatial relations and placement.

The world system must enrich these dimensions, not replace them with a separate control language.

## 3. Initial world catalogue

The following twelve worlds form the initial design vocabulary. Names and descriptions are conceptual identities, not claims of literal physical simulation.

| World | Foundational principle | Candidate synthesis structures | Musical potential |
|---|---|---|---|
| **FRACTAL** | Recursion and self-similarity | Recursive modulation, nested phase modulation, bounded feedback, self-similar control patterns | Intricate evolving spectra and structures at multiple timescales |
| **TESLA** | Coupled electrical resonance | Coupled resonators, nonlinear oscillators, resonance networks, controlled feedback | Electric, metallic, unstable and resonant tones |
| **MYCELIUM** | Distributed networks and local interaction | Graph-based modulation, networked oscillators, cross-coupled voices, distributed sequencing | Collective behaviour, interdependent voices and evolving networks |
| **PHYLLOTAXIS** | Plant arrangement, spirals and mathematical proportions | Ratio-based sequencing, additive partial organization, golden-angle-inspired event placement | Organic spacing, evolving pitch and rhythmic relationships |
| **CYMATICS** | Modal behaviour and standing-wave patterns | Modal synthesis, resonator banks, plate-like models, standing-wave-inspired structures | Bells, plates, resonant bodies and complex modal spectra |
| **FLUID** | Flow, turbulence and continuous change | Noise excitation, nonlinear filtering, flow-inspired modulation, smooth parameter fields | Liquid motion, evolving textures and unstable transitions |
| **LISSAJOUS** | Phase and frequency relationships | Quadrature oscillators, ratio oscillators, phase modulation, vector synthesis | Geometric harmonic motion and phase-dependent timbre |
| **CRYSTAL** | Ordered lattices and periodic structures | Harmonic/inharmonic partial sets, modal networks, tuning lattices | Structured spectra, metallic tones and stable interval systems |
| **ARBOR** | Branching and recursive growth | L-system-inspired event structures, branching sequencers, hierarchical voice allocation | Polyphonic branching, motif development and phrase growth |
| **GERMINATION** | Emergence and gradual development | Stochastic growth, evolving envelopes, spectral development, probabilistic sequencing | Seeds that unfold into phrases, textures or sustained forms |
| **FIELD** | Spatial forces, attraction and repulsion | Vector-field modulation, attractor-based movement, spatial oscillators | Continuous pitch, timbre and spatial movement |
| **AEON** | Monumental architecture and long resonance | Modal banks, additive structures, resonant filter networks, long bounded delays | Cathedral-like, metallic, monumental and slowly evolving sounds |

### 3.1 Additional world families

The initial catalogue is deliberately extensible. Future candidates may include:
- CELLULAR — local rules and emergent patterns.
- CIRCUIT — virtual electronic component and circuit behaviour.
- PLASMA — nonlinear and chaotic systems.
- WAVE — interference, propagation and coupled delay lines.
- TOPOLOGY — connectivity, cyclic structures and transformations.

Agents should propose additions only when the world contributes a distinct generative principle or useful musical behaviour. Avoid creating many names for the same underlying algorithm.

### 3.2 TESLA / AEON visual reference

Tesla-inspired electrical imagery and monumental or retro-futurist architecture may inform the artistic identity of TESLA and AEON. References to “Tartaria” are treated strictly as an optional aesthetic association, not as a factual historical or engineering premise. DSP specifications must be grounded in known physical or mathematical models.

## 4. Hybrid synthesis and crossbreeding

Worlds must not be isolated, self-contained synthesizers. A world may use primitives also used by other worlds, and one world may influence a different world's synthesis graph.

Crossbreeding means combining generative principles, not simply layering two presets.

### 4.1 Candidate combinations

| Combination | Proposed identity | Possible implementation |
|---|---|---|
| TESLA + CRYSTAL | ELECTRIC CRYSTAL | Coupled resonators organized by structured partial or modal relationships |
| MYCELIUM + FRACTAL | FRACTAL NETWORK | Recursive modulation distributed through a bounded graph |
| PHYLLOTAXIS + LISSAJOUS | GOLDEN ORBIT | Ratio-based event placement interacting with phase geometry |
| CYMATICS + FLUID | RESONANT FLOW | Modal resonances animated by continuous flow-inspired modulation |
| ARBOR + GERMINATION | GROWING VOICE | A seed motif that develops into bounded branches and voice layers |
| FIELD + TESLA | ELECTROMAGNETIC ORGANISM | Field-inspired modulation influencing coupled resonators |
| AEON + CYMATICS | RESONANT CATHEDRAL | Multiple modal structures with long, controlled resonant decay |

These are research directions, not finished algorithms. Each combination needs a clear musical purpose, a DSP cost estimate and a bounded fallback.

### 4.2 Coupling roles

A world may contribute one or more roles:
- **SOURCE:** generates audio or control signals.
- **RESONATOR:** shapes or sustains incoming excitation.
- **MODULATOR:** changes another structure over time.
- **ORGANIZER:** determines pitch, rhythm, voice or event relationships.
- **ENVIRONMENT:** defines spatial, temporal or interaction behaviour.
- **TRANSFORMER:** mutates an existing musical structure.

The role model should help agents design combinations without forcing every world to generate audio directly.

### 4.3 Crossbreeding rules

1. Preserve the identity and provenance of each contributing world.
2. Make signal direction and coupling depth explicit.
3. Bound feedback and recursive depth.
4. Avoid uncontrolled graph growth.
5. Keep combinations deterministic or seed-reproducible where practical.
6. Ensure every combination has a musically useful simplified form.
7. Make it possible to bypass or remove a contribution without destabilizing the voice.
8. Never silently replace the musician's active synthesis structure.

## 5. Worlds describe musical behaviour too

A world is not only a timbre generator. Its principle may influence sequencing, arpeggiation, adaptive playing, modulation and voice relationships.

| World | Behavioural interpretation |
|---|---|
| FRACTAL | Repeats, nests and refines patterns |
| TESLA | Resonates, couples and reacts |
| MYCELIUM | Shares, distributes and communicates |
| PHYLLOTAXIS | Arranges events through growth-like proportions |
| CYMATICS | Searches for and emphasizes resonant relationships |
| FLUID | Flows, drifts and deforms |
| LISSAJOUS | Organizes phase and ratio relationships |
| CRYSTAL | Orders and stabilizes structures |
| ARBOR | Branches motifs and phrases |
| GERMINATION | Develops a small seed into a larger musical form |
| FIELD | Creates attraction, repulsion and movement |
| AEON | Builds slowly evolving, large-scale resonant structures |

This behaviour must remain musically legible and controllable. For example, ARBOR may branch a phrase into a rhythmic or timbral variation, not only add more notes. MYCELIUM may distribute influence among voices without requiring every voice to play the same material.

## 6. Adaptive complexity and resource management

Hybrid structures can become expensive. LIMINAL therefore needs an adaptive complexity system that is informed by real measurements.

Conceptual internal levels:

- **SEED:** minimal primitives and a simple, playable expression of a world.
- **GROWTH:** additional modulation, interactions, partials or voices.
- **ECOSYSTEM:** multiple coupled worlds and more elaborate relationships.

These are internal complexity descriptions, not mandatory user-facing modes.

### 6.1 Resource policy

- Audio stability always takes priority over synthesis complexity.
- Measure CPU, memory, voice cost and worst-case execution time on actual FM1 hardware.
- Define per-voice and global budgets.
- Bound recursion, graph size, event rate, feedback and delay memory.
- Prefer graceful degradation: simplify decorative or secondary processes before compromising note-off, voice release or core audio.
- Never allocate memory dynamically in the audio-critical path.
- Avoid blocking locks and unbounded work.
- Preserve a deterministic fallback when a complex structure cannot be afforded.
- Do not claim adaptive scaling works until profiling and stress tests demonstrate it.

### 6.2 Quality policy

Complexity is not automatically quality. A simpler model that is expressive, stable and playable is preferable to a costly model that adds little musical value.

## 7. Musical Memory: Synthesis Seeds

Extend the existing Musical Memory Garden with **Synthesis Seeds**.

A seed may store:
- World identities and versions.
- Selected synthesis primitives and their parameters.
- Coupling graph and signal directions.
- Relevant Morphic state.
- Musical material or gesture associated with the sound.
- Random seeds or deterministic state needed for reproducibility.
- Resource tier or fallback profile.
- Parent/source seed identifiers and transformation lineage.

Operations:
- **RECALL:** restore a seed.
- **GROW:** expand it within resource limits.
- **MUTATE:** alter selected properties while retaining lineage.
- **CROSSBREED:** combine compatible seeds.
- **BRANCH:** preserve the source and create a variation.
- **SIMPLIFY:** reduce complexity while preserving the musical identity where possible.
- **SHARE:** transfer a selected seed to another LIMINAL node, subject to format and compatibility.

Do not silently overwrite an existing seed. Keep provenance inspectable. Avoid storing a complete raw performance by default; store compact musical and synthesis descriptions.

## 8. Visual identity: the living synthesis universe

The selected LIMINAL UI direction is:
- **Base look:** ORGANIC.
- **Information density:** ADAPTIVE.
- **Motion:** HYBRID — immediate response to direct controls, organic evolution during musical activity.

The screen should visualize the actual synthesis graph and musical relationships, not invent activity that is not present.

### 8.1 Visual mapping

- A world appears as an identifiable organic structure.
- Active synthesis primitives appear as nodes or regions.
- Couplings appear as visible connections or flows.
- A crossbred structure appears as a new form retaining visual traces of its contributing worlds.
- Musical events create immediate, proportional visual responses.
- Envelopes and slow modulation may animate organically.
- Parameter focus reveals exact values and control context.
- Adaptive information density reveals deeper graph details when requested or musically relevant.

### 8.2 Stable interaction

- Existing physical FM1 control mappings remain authoritative.
- Do not add mandatory virtual knobs.
- Always show the active world and current control context clearly.
- A visual transition must not delay or alter audio control response.
- The visual engine must run outside the audio-critical path.
- Reduce decorative animation under load; preserve essential state and feedback.

## 9. Relationship to existing LIMINAL architecture

This world/synthesis system complements, rather than replaces:
- The five Morphic dimensions.
- MATRIX, MORPH and ECOSYSTEM.
- KEYS, ORBIT, MYCELIUM, FLUX and TOTEM play models.
- CONSTELLATION, ORGANISM and TERRAIN visual worlds.
- FX / Harmonic Canvas.
- Modulation & Envelope Playground.
- Reciprocal initiative and Musical Memory.
- SYNAPTIC and collective play.

Keep the concepts distinct:
- **Play model** describes how the musician interacts with the keyboard.
- **Visual world** describes how musical information is represented.
- **Synthesis world** describes a generative principle used to create or organize sound.
- **Synthesis primitive** is a reusable DSP building block.
- **FX** transforms or connects musical dimensions and synthesis structures.
- **Morphic dimensions** describe the musical properties being shaped.

A world name may be reused across domains only when the relationship is clear. For example, MYCELIUM as a play model, a visual world and a synthesis principle must not be conflated into one undocumented implementation.

## 10. Implementation roadmap

### Stage 0 — Repository and hardware audit
- Inspect the existing synthesis core, audio callback, voice allocator, modulation and FX paths.
- Identify actual FM1 CPU, RAM, sample-rate and display constraints.
- Record baseline CPU and memory measurements.
- Identify which candidate primitives already exist.

### Stage 1 — World definition model
- Define a compact, versioned data model for worlds.
- Separate world metadata from DSP implementation.
- Specify inputs, outputs, parameters, coupling roles and resource estimates.
- Add validation for unsupported or invalid graphs.

### Stage 2 — Shared synthesis primitives
- Select a small number of reusable primitives already feasible on FM1.
- Implement or adapt them behind clear interfaces.
- Add host tests for numerical stability, bounds, determinism and edge cases.
- Profile per-voice and worst-case cost.

### Stage 3 — First six world prototypes
Start with:
1. FRACTAL
2. TESLA
3. MYCELIUM
4. PHYLLOTAXIS
5. CYMATICS
6. FLUID

Each prototype must demonstrate a distinct principle and a recognizable musical result. Do not build twelve separate engines before validating the shared architecture.

### Stage 4 — Crossbreeding prototype
- Implement two-world combinations using explicit bounded coupling.
- Start with a small number of combinations.
- Compare CPU cost and musical usefulness against the individual worlds.
- Add safe bypass and simplified fallbacks.

### Stage 5 — Adaptive complexity
- Add resource tiers based on measured budgets.
- Verify graceful degradation under polyphony and worst-case modulation.
- Preserve note-off priority and audio continuity.

### Stage 6 — UI and synthesis graph
- Visualize actual active nodes and connections.
- Add adaptive detail and direct-control focus.
- Ensure UI load cannot affect audio.

### Stage 7 — Synthesis Memory
- Define versioned Synthesis Seed format.
- Implement recall, branch, mutate, simplify and crossbreed.
- Test compatibility and reproducibility.

### Stage 8 — Extended world catalogue
Add remaining and future worlds only after the primitives, graph model and resource strategy are proven.

## 11. Agent responsibilities and working rules

All agents working on LIMINAL should follow these rules:

1. Treat this document as the shared conceptual baseline for WORLD × SYNTHESIS work.
2. Read the existing workdocument and related FX, modulation, physical-interface and reciprocal-instrument documents before proposing conflicting changes.
3. Do not silently change established physical controls, play models, visual worlds or MIDI behaviour.
4. Separate conceptual proposals, implemented code, host-tested behaviour and FM1 hardware-verified behaviour.
5. Do not invent hardware capabilities. Audit and measure them.
6. Do not create a separate heavyweight engine for every world when a shared primitive can express the principle.
7. Document DSP cost, memory cost, voice scaling, aliasing/stability concerns and fallback behaviour for each implementation.
8. Keep audio-critical code bounded and non-blocking.
9. Preserve a simple, immediately playable path through every experimental feature.
10. Update this document or add a linked implementation note when a foundational design decision changes.

### Required proposal template for a new world

Any agent proposing a new world should document:

- Name and one-sentence principle.
- What makes it distinct from existing worlds.
- Candidate synthesis primitives.
- Audio inputs and outputs.
- Control and modulation inputs.
- Musical behaviour beyond timbre.
- Potential crossbreeding partners.
- CPU/RAM/voice cost estimate.
- Stability, aliasing and feedback risks.
- Simplified fallback.
- UI representation.
- Test plan and evidence level.

## 12. Acceptance criteria

The architecture is ready to progress beyond prototypes when:

- World definitions are separate from DSP implementations.
- At least six initial worlds have distinct, documented prototypes.
- Multiple worlds can share synthesis primitives.
- At least two crossbred structures work without unbounded graph growth.
- All graph connections and feedback paths are bounded.
- Resource use is measured under realistic polyphony.
- A lower-complexity fallback remains musically useful.
- Direct physical controls remain predictable.
- Visualizations correspond to real active synthesis state.
- Synthesis Seeds can preserve and restore a reproducible structure.
- Host tests and FM1 hardware tests are reported separately.
- No feature is described as hardware-verified without actual hardware evidence.

## 13. Open research questions

- Which existing LIMINAL DSP components can become shared primitives without destabilizing the current voice engine?
- Which world principles produce the most distinctive audible results per unit of CPU?
- Can coupled resonators and phase networks be shared across voices efficiently?
- Which recursive or graph-based structures can be made deterministic and bounded?
- How should world identity influence adaptive playing, sequencer and arpeggiator behaviour?
- What is the smallest useful representation for a Synthesis Seed?
- How should world combinations be discovered: explicit user selection, curated suggestions or bounded adaptive proposals?
- Which visual graph details are genuinely useful during performance?

---

## 14. Guiding statement

**LIMINAL is not a collection of presets or isolated synthesis engines. It is a musical universe in which mathematical, electrical, biological and physical principles can become sound, interact and evolve.**

The musician remains the creative authority. LIMINAL may suggest, connect and develop possibilities, but every structure must remain playable, understandable, interruptible and grounded in the actual capabilities of the FM1.

---

## 15. Extension family: VOYNICH — The Unreadable Garden

The six-world Voynich-inspired family is specified in **[LIMINAL — VOYNICH: THE UNREADABLE GARDEN](LIMINAL_VOYNICH_WORLD_FAMILY.md)**.

The family contains:
- **HERBARIUM:** bounded botanical morphogenesis and branching sound structures.
- **ASTROLABE:** cycles, orbits and phase relationships.
- **BALNEA:** fluid circulation through coupled resonant pools.
- **COSMOGRAPH:** nested musical timescales and hierarchical structures.
- **APOTHECA:** spectral ingredients, roots, vessels and timbral recipes.
- **GLYPH:** bounded symbolic grammars and reproducible musical sequences.

These worlds are artistic and structural inspirations from the manuscript's conventional visual sections. The manuscript's script remains unidentified and undeciphered; LIMINAL does not claim to translate it or reproduce a hidden historical technology. The six worlds reuse the shared synthesis primitives and can crossbreed with the original world catalogue.

Agents should follow the dedicated document for synthesis candidates, crossbreeding recipes, UI representation, resource constraints, research grounding and implementation sequence.
