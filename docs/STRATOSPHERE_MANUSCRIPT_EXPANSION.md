# Stratosphere — manuscript expansion

This note records the current implementation direction for the FM-1 target. It is an original synthesis design informed by the historical references below; it does not reproduce proprietary DP/4 code or claim that the undeciphered Voynich text has been read.

## Sequencer and arpeggiator

The sequencer remains a fixed 16-step pattern with bounded per-step interval/accent data. The fourth control is now FORM / EVOLVE:

- 0–31: recipe-script form; low five bits set mutation probability.
- 32–63: mirrored reading; alternate bars reverse the path and invert intervals.
- 64–95: interleaved / Euclidean reading; the accent control also determines pulse density.
- 96–127: golden-spiral reading; each bar shifts the interleaving and the low five bits set mutation probability.

The arpeggiator keeps the original five positions for values 16–127. Values 1–15 now expose four extra traversals, with 0 still OFF:

- inward/outward: alternate between the low and high ends;
- octave fan: traverse octaves before advancing the note;
- drift: a bounded random walk over the held-note/octave set;
- CIRCULUS QUINTARUM: reorder held notes by pitch-class position on the circle of fifths (C–G–D–A–E–B–F♯–C♯–G♯–D♯–A♯–F), then let the orbit spiral through octaves. Equal pitch classes remain ordered by register.

The low-range selector divides 1–15 into four compact bands; the fifths mode is 12–15. The circle is a musical ordering rule, not a scale lock: it reorders notes the player is already holding and does not invent harmony or alter incoming note identity.

All note generation still passes through the existing SRC_GEN event path. It does not duplicate held notes or alter the keyboard/MIDI note-off bookkeeping. The ARP's additional state is one 32-bit walk index. The circle-of-fifths ordering uses a 12-byte constant rank table; it allocates no runtime buffer.

### Hybrid ARP + SEQ logic engine

When both players are enabled, they become one phrase engine rather than competing note generators:

- The SEQ contributes its four forms, step rests, accents, mutation and phrase-bar phase.
- The ARP contributes its selected note traversal (including CIRCULUS QUINTARUM), octave range and its own rhythmic clock.
- The faster of the two rhythmic grids becomes the master tick. The two source clocks are derived independently on that grid, so their phase relationship is meaningful.
- The four logic inputs are A = sequencer hit, B = arpeggiator clock, C = accent, D = alternating phrase-bar phase. The chosen Boolean function decides whether that tick produces a note. The SEQ interval is applied to the ARP note when A is active.
- In combined mode, ARP knob 4 changes from GATE to LOGIC and selects one of 46 profiles. The ARP traversal, rate and range remain independently adjustable; the SEQ controls remain available for steps, rate, accent and form/evolve.

The 46 profiles are 23 non-constant four-input truth functions and their exact bitwise inversions. Inputs: A = SEQ hit, B = ARP clock, C = accent, D = alternating phrase-bar phase. The 23 base leaves, in selector order, are:

1. A
2. B
3. C
4. D
5. A AND B
6. A OR B
7. A XOR B
8. A AND NOT B
9. NOT A AND B
10. (A AND B) OR C
11. (A OR B) AND C
12. (A XOR B) OR C
13. (A AND B) XOR C
14. A AND (B OR C)
15. A OR (B AND C)
16. (A XOR B) AND C
17. (A XOR B) XOR C
18. (A AND B) OR (C AND D)
19. (A OR B) AND (C OR D)
20. (A XOR B) XOR (C XOR D)
21. (A OR B OR C) AND D
22. A AND B AND C
23. A OR B OR C OR D

Profiles 24–46 are the exact inversions of profiles 1–23 in the same order. Duplicate truth tables and complementary duplicates are excluded, so all 46 selections are distinct. Constant FALSE is excluded because it can only silence the player; constant TRUE is also excluded because it removes the phrase logic. Every inverse is kept because it changes the rhythmic result. At each phrase boundary the engine evaluates the states that actually occur in the current pattern. If a selected function would produce no hits, its inverse is selected automatically; therefore a valid held-note pattern cannot be silenced solely by choosing a logic profile. No held notes still means no generated notes, as expected.

The logic truth tables are 46 × 16 bits of constant data; the engine uses scalar state only and no new audio buffers. The hybrid folio draws the four logic inputs around the circle-of-fifths orbit and encodes the profile as six binary manuscript marks; the inverse half receives a distinct centre ring.

## Serge oscillator additions

Two new models are appended to the existing model list, preserving earlier character indices:

- SERGE SLOPE — PolyBLEP variable-width pulse, independent slope oscillator, fold and cross-multiply. The variable comparator edges use the existing BLEP pulse primitive.
- SERGE WAVE MULT — one to four staged wave-multiplication passes, reusing the existing sine lookup, fold and Serge cross-multiply primitives.

The previous Serge models now each have their own manuscript drawing as well: Triplex (three rosettes), Mirror (paired astronomical paths), Rung (marginal ladder of stars), Triple (three vessel roots), Slope (unequal rising/descending arcs), and Wave Mult (nested rosette petals). These are page-specific interpretations of MS 408's visual grammar, not generic controls.

## Ensoniq-inspired effects

Three mutually exclusive hybrids are added to the existing FX atlas:

- VELLUM PLATE — stereo pre-delay, two short all-pass diffusion stages per side, then the existing four-line FDN.
- GATED CATHEDRAL — the same FDN memory and lines, with an envelope-controlled output gate; the internal reverb tail continues to decay naturally.
- SIX VOICE ENSEMBLE — six modulated taps from the existing stereo delay lines.

They reuse the existing 81,920-sample FX pool. No additional long delay, grain, or FDN arrays are allocated. The plate's four all-pass memories and the gate follower are scalar state only. The new FX pages have separate illustrations instead of sharing one generic world drawing.

## FM-1 resource rules

- 8 voices maximum; 32-frame audio blocks; 44.1 kHz nominal sample rate.
- One FX hybrid runs at a time, after the voice sum.
- The FDN, pitch shifter, grains, resonators, pre-delay and chorus taps share the existing FX pool layout.
- The three TUBE waveguides and SERGE TRIPLE use the existing per-voice TUBE pool; the new models allocate no additional audio buffers.
- New audio paths use bounded fixed-point operations, lookup tables, PolyBLEP edges, fixed loop bounds and block-rate parameter preparation. No floating point, heap allocation, or runtime-generated tables are introduced.
- The existing audio-load guard remains authoritative: it reduces the voice cap when a block is late or load exceeds its high threshold, and restores voices only after sustained low load. Do not promise eight voices for every model/FX combination.
- UI geometry is main-loop work; it is not called from the sample loop.

### Measured baseline

The preceding green CI build (before these additions) reported 26,244 bytes of .data + .bss and 317,288 of 368,640 bytes in the pool. The new features above intentionally reuse the pool, but the updated build must be measured again for flash image size, ordinary RAM, pool high-water mark, tests and screenshots. Those post-change numbers—not the earlier baseline—are the acceptance evidence.

## Manuscript and synthesis references

- Yale Beinecke MS 408 record and section descriptions: https://beinecke.library.yale.edu/beinecke/collections/beinecke-cipher-voynich-manuscript
- Yale's high-resolution manuscript access note: https://ask.library.yale.edu/faq/174903
- Digital folio index for the manuscript's sections and surviving leaves: https://www.thevoynich.org/manuscript
- Ensoniq DP/4 musician's manual: four independent processors, parallel/serial routing, feedback paths and a broad algorithm family: https://umlsrt.com/StudioDocuments/Ensoniq%20DP4%20Manual%20.pdf
- Serge Modular La Bestia manual, Wave Multipliers: https://serge-modular.com/docs/Serge%20LaBestia3%20manual.pdf
- Serge TANTRA manual, Wave Multiplier and sequencer concepts: https://serge-modular.com/docs/TANTRA%20user%20manual.pdf
- Research paper on virtual analog models of the Serge middle Wave Multiplier: https://www.mdpi.com/2076-3417/7/12/1328

The circle-of-fifths folio uses concentric rings and a star-path inspired by the manuscript's astronomical circular diagrams (f67v–f68v) and the nine connected rosettes (f85v–86r). The visual is an original musical diagram, not a claim that the manuscript encodes the circle of fifths. Gnostic ideas such as emanation, return, and concentric levels are used only as metaphors for the musical journey; the manuscript's text remains undeciphered.

The folio references used for the UI are based on the manuscript's conventional sectioning: astronomical/zodiac pages (f68r–f73v), bathing pages (around f78v), pharmaceutical/root imagery (around f82v), rosettes (f85v–86r), and starred recipes (f103r–f116r). Folio scans are the visual source; the firmware drawings are original vector interpretations sized for the FM-1 display.
