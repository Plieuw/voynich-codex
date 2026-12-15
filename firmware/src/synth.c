/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the sound (LIMINAL's Morphic engine, the four folios as its oscillators).
 *
 * Five dimensions per note: PITCH (the note), TIMBRE (the folio's oscillator shaped), MOTION (vibrato, or what the
 * folio makes of it), RHYTHM (the note pulses at a division of the tempo) and SPACE (its place in the stereo field).
 * A note's value in each dimension is
 *
 *     value[j] = level[j] + coupling x SUM over i of CPL[i][j] x (value[i] - centre)
 *
 * with the levels from KNOB 1..4, PITCH's value the note itself, and CPL the folio's coupling matrix (how pitch
 * colours timbre, how timbre moves space, ...). Sounding notes follow the knobs and glide to their new values.
 * The folios (PRESETS, CHARACTERS[]): levels, couplings, envelope and the oscillator model (OSC_*), which gives the
 * knobs their meaning per folio.
 *
 *   synth_note_on(note, vel, zones) / synth_note_off(note) / synth_all_off()   (audio ISR: events.c calls them)
 *   synth_render(out, n)                                                       (audio ISR: n <= CTL frames, Q15 L R)
 *
 * The second core (hal/fm1_cpu1.h): part of the sounding voices (cg_split: so both end together) is rendered on core 1 into its own buses while core 0
 * renders the rest; the block's shared values are settled before the split (blk), a voice's render touches only that
 * voice, so the sum is bit for bit one core's (tests/liminal_test.c). If core 1 never answered, or stopped (it is
 * then held for good), C1_RUN takes nothing and core 0 renders all. */

#ifndef C1_RUN                                   /* (host tests without a second core) */
#define C1_ON() 0
#define C1_RUN(fn, arg) 0
#define C1_WAIT() 0
#endif
/* the second core paused (v0.4.1, the user, 13 Dec: the HAND's radio start right after power-on crashed the FM-1 with
 * core 2 working; after that restart, on one core, the same start ran): while synth_c1_hold is set the audio renders
 * every voice on core 0 and core 1 waits in its RAM loop (ui.c ble_mode_safe sets it around the radio's start) */
static volatile uint8_t synth_c1_hold;
#define C1_USE() (C1_ON() && !synth_c1_hold)
#ifndef SYNTH_TICKS                              /* (host tests: no clock; the estimates are set by the tests) */
#define SYNTH_TICKS() 0u
#define SYNTH_TICKS_PER_US 24u
#define SYNTH_NO_CLOCK 1
#endif

/* x / 127 without the hardware divider (v0.3.7: the backend divides even by constants; the knobs' / 127 is in every
 * voice's block setup): the 64-bit multiply's high word, exact for every int32 (div_tests) */
static inline int32_t pr_div127(int32_t n)
{
    int32_t q = ((int32_t)((int64_t)(int32_t)0x81020409u * n >> 32) + n) >> 6;
    return q + (int32_t)((uint32_t)q >> 31);
}

/* the dimensions (the zones of the Morphic Keyboard); a key's DNA is a mask of them (events.c) */
enum { D_PITCH, D_TIMBRE, D_MOTION, D_RHYTHM, D_SPACE, ND };

/* (v0.5.3, the user: the groups in order, no models that sound alike) what ALGORITHM walks through on the folio:
 * SPECTRA, BODIES (strings, bars, tubes, water), WAVES (phase, FM, rings), FOLDS. Left out as near twins: ROOT
 * DISTORTION, ROSETTA HARMONIC FOLD, FOLD CASCADE and the Serge TRIPLEX MIRROR RUNG SLOPE WAVE MULT (the FOLD module
 * and the folds kept do these), ASTRA DUAL PHASE (~ BALNEA), ANIMISTIC and MEDICINE (~ ORBITAL FM, COMPLEX), ROSETTA
 * CROSS-MOD (~ ZODIAC). Their code stays (old saves and presets still sound); they are no longer offered */
static const uint8_t CHAR_ORDER[] = {0, 1, 16, 8,  2, 15, 18, 17, 19,  3, 10, 11, 12, 20, 22, 25,  4, 7, 6, 29};
#define NCHAR_SHOWN (sizeof CHAR_ORDER)
static const uint8_t CHAR_GROUP_START[4] = {0, 4, 9, 16};
static const char *const CHAR_GROUP_NAME[4] = {"SPECTRA", "BODIES", "WAVES", "FOLDS"};
static uint32_t char_pos(uint32_t c)             /* where a model is in the list (not in it: the start) */
{
    uint32_t k;
    for (k = 0; k < NCHAR_SHOWN; k++)
        if (CHAR_ORDER[k] == c) return k;
    return 0;
}
static const char *char_group(uint32_t c)
{
    uint32_t p = char_pos(c), g = 3;
    while (g && p < CHAR_GROUP_START[g]) g--;
    return CHAR_GROUP_NAME[g];
}
enum { ZONE_PITCH = 1u << D_PITCH, ZONE_TIMBRE = 1u << D_TIMBRE, ZONE_MOTION = 1u << D_MOTION,
       ZONE_RHYTHM = 1u << D_RHYTHM, ZONE_SPACE = 1u << D_SPACE, ZONE_ALL = 31u };

typedef struct {
    const char *name;
    uint8_t atk, rel;                            /* attack 0..127 (5 ms .. ~1.5 s), release 0..127 (~0.05 .. ~3 s) */
    uint8_t lvl[4];                              /* TIMBRE MOTION RHYTHM SPACE at load */
    int8_t cpl[ND][ND];                          /* from dimension i (row) to j (column), -64..64 */
    uint8_t osc;                                 /* the oscillator model (OSC_*): which folio of the codex */
    const char *kn[4];                           /* its four knobs' names (shown while one turns) */
} character_t;

/* The oscillator models, one per section of the manuscript (VOYNICH CODEX). The five dimensions keep their roles:
 * TIMBRE shapes the model, MOTION moves it, RHYTHM gates it, SPACE places it.
 *   OSC_HERBARIUM the botanical pages: a generative spectral oscillator. Six rays (partials) at f x (1 + k S), k = 0..5;
 *                 the ray spacing S and the brightness come from a sequence of four steps, grown from the last four
 *                 notes played and stepping in eighths of the tempo: a step's interval over the lowest of the four
 *                 sets S (unison 1: the harmonic series, octave 2: odd rays only, a fifth 1.5: a shimmer between),
 *                 its velocity the accent; each bar the order grows into the next form (forward, branching,
 *                 backward, spiral). TIMBRE how far the rays reach (their tilt); loudness kept even
 *   OSC_ASTRA     the astronomical pages: from entropy to harmony. A clock at D x the note, its every tick jittered
 *                 by noise, counts a divider (D = 2 .. 256: one to eight dividers in series); the count is a
 *                 staircase, one step a tick. ENTROPY (KNOB 1) runs the descent: at the top two divisions, a wildly
 *                 jittered clock and every step a random level (sample-and-hold noise); going down, more dividers in
 *                 series, less jitter, fewer random steps, until at the bottom a clean saw on the note. The pitch is
 *                 the note's on average all the way (the dividers average the jitter out). DRIFT (KNOB 2) lets the
 *                 entropy wander slowly by itself, like a twinkling star (no vibrato here)
 *   OSC_ROSETTA   the rosettes (the mathematical pages): a mathematical string, the sum of its first 24 modes (the
 *                 harmonics 1..24, each dying away, the higher ones sooner). The string is divided in 24: POSITION
 *                 (KNOB 1) strikes it at k/24, k = 1..23, and every harmonic with a node there falls silent (12/24:
 *                 the even ones, 8/24: every third ...), so the harmonics' relations are heard. MIRROR (KNOB 2)
 *                 strikes it at the mirrored point 1 - k/24 as well: the same way (127) only the odd harmonics
 *                 sound, the opposite way (0) only the even ones, 64 no mirror. PLUCK (KNOB 3) strikes it again on
 *                 the tempo's grid (no RHYTHM gate here). Position and mirror act on the sounding string too.
 *                 Mode n's amplitude: sin(n pi p) (1 + m (-1)^(n+1)) / n; the modes by the recursion
 *                 sin((n+1)x) = 2 cos(x) sin(nx) - sin((n-1)x)
 *   OSC_BALNEA    the anatomical / bathing pages: a human bloodstream. Two oscillators that truly morph sine ->
 *                 triangle -> saw (sine to triangle: a waveshaper's curve sin(a t)/sin(a) straightening as a -> 0;
 *                 triangle to saw: its peak moving), cross-modulating each other's phase (phase distortion), the
 *                 second hard-synced to the first, then four all-pass filters mixed with the dry (notches). A heart
 *                 beats on the tempo (lub-dub each beat) and pumps the cross-modulation, the sync, the all-passes and
 *                 a little of the level. The four knobs become the body (the screen names them):
 *                   SIZE (KNOB 1)      the human larger (lower, slower vessels) or smaller (higher, brighter)
 *                   THICK (KNOB 2)     thinner (towards saw) or thicker (towards sine)
 *                   MERIDIAN (KNOB 3)  how far the sound follows a meridian through the body: a figure-of-eight
 *                                      round left/right (the stereo place) and up/down (the vessels' tuning), one
 *                                      round every four beats
 *                   TENSION (KNOB 4)   the muscles tensed: a harder heart, more cross-modulation, narrower vessels
 *                 (no RHYTHM gate, vibrato or SPACE knob here: those knobs are the body's) */
/* (the original model families plus the nineteen folio models, each its own algorithm: osc_models.c) */
enum { OSC_HERBARIUM, OSC_ASTRA, OSC_ROSETTA, OSC_BALNEA,
       OSC_COMPLEX, OSC_PHYLLO, OSC_ROOTD, OSC_BLOOM, OSC_CHEBY, OSC_RCHAOS, OSC_DUAL, OSC_ORBFM, OSC_ZODIAC,
       OSC_VECTOR, OSC_HFOLD, OSC_XMOD, OSC_MODAL, OSC_FRACTAL, OSC_HYDRO, OSC_TUBE, OSC_MPULSE, OSC_ANIMISTIC, OSC_TRIPTYCH, OSC_CASCADE, OSC_MEDICINE, OSC_RELIGION,
       OSC_SERGE_TRIPLEX, OSC_SERGE_MIRROR, OSC_SERGE_RUNG, OSC_SERGE_TRIPLE, OSC_SERGE_SLOPE, OSC_SERGE_WAVEMULT, NOSC };

/* every model owns its four knobs (v0.1.6: no vibrato, RHYTHM gate, SPACE pan or couplings any more); kn: their
 * names, shown while a knob turns */
static const character_t CHARACTERS[] = {
    /* HERBARIUM: six rays, their spacing from the four notes played; REACH the rays' tilt, WIND a shimmer of their
     * tuning, SEQ DEPTH how far the sequence moves the spacing (64: as played, 0: the harmonic series, 127: doubled),
     * STEP RATE quarters / eighths / sixteenths */
    {"HERBARIUM", 30, 90, {70, 30, 64, 64}, {{0}}, OSC_HERBARIUM, {"REACH", "WIND", "SEQ DEPTH", "STEP RATE"}},
    /* ASTRA: entropy to harmony; SERIES how many dividers at the most (127: up to 256), SUB a square an octave down
     * from the dividers' last stage */
    {"ASTRA", 10, 90, {64, 30, 127, 0}, {{0}}, OSC_ASTRA, {"ENTROPY", "DRIFT", "SERIES", "SUB"}},
    /* ROSETTA: the string of 24 modes; DECAY how long it rings (64: as before) */
    {"ROSETTA", 0, 70, {23, 64, 0, 64}, {{0}}, OSC_ROSETTA, {"POSITION", "MIRROR", "PLUCK", "DECAY"}},
    /* BALNEA: the body, a heart on the tempo */
    {"BALNEA", 30, 90, {64, 64, 40, 50}, {{0}}, OSC_BALNEA, {"SIZE", "THICK", "MERIDIAN", "TENSION"}},
    /* the families' new models (osc_models.c: what each knob does), after them; PRESETS turns through all */
    {"PHYLLOTAXIS FOLD", 20, 80, {64, 64, 40, 30}, {{0}}, OSC_PHYLLO, {"STAGES", "SYMMETRY", "LEAF SPACING", "CROSS-MOD"}},
    {"ROOT DISTORTION", 10, 70, {50, 80, 50, 40}, {{0}}, OSC_ROOTD, {"CURVATURE", "POS/NEG FOLD", "ROOT MOD", "SATURATION"}},
    {"BLOOM MULTIPLIER", 5, 80, {64, 90, 50, 70}, {{0}}, OSC_BLOOM, {"STAGES", "BLOOM DEPTH", "SPREAD", "BLOOM TIME"}},
    {"CHEBYSHEV BLOOM", 5, 80, {64, 40, 30, 80}, {{0}}, OSC_CHEBY, {"HARMONICS", "ODD/EVEN", "FOLD", "BLOOM"}},
    {"ROOT CHAOS", 20, 90, {40, 50, 30, 60}, {{0}}, OSC_RCHAOS, {"COUPLING", "RATIO", "FEEDBACK", "TAME"}},
    {"ASTRA DUAL PHASE", 10, 80, {30, 50, 0, 40}, {{0}}, OSC_DUAL, {"RATIO", "PHASE DIST", "SYNC", "CROSS-PM"}},
    {"ORBITAL FM", 5, 80, {20, 50, 20, 20}, {{0}}, OSC_ORBFM, {"RATIO", "INDEX", "DRIFT", "FEEDBACK"}},
    {"ZODIAC RINGMOD", 10, 80, {0, 0, 40, 64}, {{0}}, OSC_ZODIAC, {"SCALE", "RING / AM", "STEP RATE", "SIDEBAND"}},
    {"VECTOR PHASE TERRAIN", 20, 90, {40, 50, 70, 40}, {{0}}, OSC_VECTOR, {"RATIO", "TERRAIN", "ORBIT", "MOTION"}},
    {"ROSETTA HARMONIC FOLD", 20, 80, {40, 20, 40, 30}, {{0}}, OSC_HFOLD, {"FOLD", "PHASE OFFSET", "SYMMETRY", "REFOLD"}},
    {"ROSETTA CROSS-MOD", 20, 90, {50, 30, 80, 90}, {{0}}, OSC_XMOD, {"CROSS-PM", "FEEDBACK", "SPREAD", "TONE"}},
    {"MODAL ARCHITECTURE", 0, 90, {30, 30, 70, 60}, {{0}}, OSC_MODAL, {"STRUCTURE", "COUPLING", "DECAY", "EXCITATION"}},
    {"FRACTAL PHASE", 20, 90, {50, 50, 40, 60}, {{0}}, OSC_FRACTAL, {"DEPTH", "AMOUNT", "EVOLVE", "SCALE"}},
    {"HYDROPHONE", 40, 100, {70, 80, 50, 40}, {{0}}, OSC_HYDRO, {"PRESSURE", "RESONANCE", "FLUID", "COUPLING"}},
    {"TUBE NETWORK", 10, 90, {40, 40, 80, 40}, {{0}}, OSC_TUBE, {"TUBE LENGTHS", "COUPLING", "REFLECTION", "EXCITATION"}},
    {"MERIDIAN PULSE", 10, 100, {40, 80, 90, 30}, {{0}}, OSC_MPULSE, {"ORBIT RATE", "PULSE", "RESONANCE", "PHASE"}},
    {"VOYNICH COMPLEX", 10, 80, {70, 40, 30, 40}, {{0}}, OSC_COMPLEX, {"RATIO", "MOD", "FOLD", "MATRIX"}},
    {"ANIMISTIC", 10, 90, {54, 72, 48, 64}, {{0}}, OSC_ANIMISTIC, {"RATIO", "CROSS", "BIAS", "RETURN"}},
    {"TRIPTYCH", 15, 85, {40, 64, 80, 48}, {{0}}, OSC_TRIPTYCH, {"THREE TONES", "WEAVE", "PHASE", "BALANCE"}},
    {"FOLD CASCADE", 10, 85, {72, 52, 64, 40}, {{0}}, OSC_CASCADE, {"STAGES", "BEND", "COUPLING", "RETURN"}},
    /* MEDICINE: Serge wave-multiplier stages and a three-vessel spectral blend; pharmacy folio f89r. */
    {"MEDICINE", 15, 85, {48, 64, 56, 72}, {{0}}, OSC_MEDICINE, {"POTENCY", "DOSE", "BLEND", "VIAL RATIO"}},
    /* RELIGION: a three-orbit canon, Serge cross-multiplication and a bounded return; cosmological folio f85v. */
    {"RELIGION", 15, 85, {48, 52, 64, 24}, {{0}}, OSC_RELIGION, {"CANON", "CHOIR", "HALO", "RETURN"}},
    /* New Serge folios (branch experiment/serge-cross-multiply): distinct signal paths, shared primitives only. */
    {"SERGE TRIPLEX", 8, 75, {48, 76, 82, 64}, {{0}}, OSC_SERGE_TRIPLEX, {"RATIO", "COUPLING", "FOLD", "MATRIX"}},
    {"SERGE MIRROR", 12, 80, {64, 42, 72, 50}, {{0}}, OSC_SERGE_MIRROR, {"SHAPE", "PHASE", "FOLD", "MIRROR"}},
    {"SERGE RUNG", 8, 78, {52, 72, 80, 64}, {{0}}, OSC_SERGE_RUNG, {"CLOCK RATIO", "RUNG", "FOLD", "PULSE"}},
    {"SERGE TRIPLE", 5, 92, {56, 88, 72, 82}, {{0}}, OSC_SERGE_TRIPLE, {"RATIO", "COUPLING", "FOLD", "DECAY"}},
    {"SERGE SLOPE", 8, 82, {52, 72, 76, 80}, {{0}}, OSC_SERGE_SLOPE, {"RATIO", "SLOPE", "FOLD", "COUPLING"}},
    {"SERGE WAVE MULT", 10, 85, {64, 80, 72, 64}, {{0}}, OSC_SERGE_WAVEMULT, {"RATIO", "MULTIPLY", "FOLD", "STAGES"}},
};
/* MODEL_TRIM (v0.3.9, the user, 13 Dec: every model about as loud as the others): each character's level, Q8 (256:
 * as it was), from the host survey (build/survey: mean |x| at the default knobs and at five knob sets, notes 36..72,
 * target 1000, about where HERBARIUM was, so the FX and the presets keep their headroom). Indexed by the character; folded into the velocity gain once a block (no cost per sample) */
#ifndef MODEL_TRIM_OF
#define MODEL_TRIM_OF(ch) ((int32_t)MODEL_TRIM[ch])
#endif
static const uint16_t MODEL_TRIM[] = {
     274,  210,  540,  501,  /* HERBARIUM, ASTRA, ROSETTA, BALNEA */
     208,  145,  275,  182,  /* PHYLLOTAXIS FOLD, ROOT DISTORTION, BLOOM MULTIPLIER, CHEBYSHEV BLOOM */
     216,  224,  122,  168,  /* ROOT CHAOS, ASTRA DUAL PHASE, ORBITAL FM, ZODIAC RINGMOD */
     223,  104,  133,  158,  /* VECTOR PHASE TERRAIN, ROSETTA HARMONIC FOLD, ROSETTA CROSS-MOD, MODAL ARCHITECTURE */
     251,  96,  84,  157,  /* FRACTAL PHASE, HYDROPHONE, TUBE NETWORK, MERIDIAN PULSE */
     200,  206,  170,  264,  /* VOYNICH COMPLEX, ANIMISTIC, TRIPTYCH, FOLD CASCADE */
     170,  190,  267,  156,  /* MEDICINE, RELIGION, SERGE TRIPLEX, SERGE MIRROR */
     184,  286,  145,  267,  /* SERGE RUNG, SERGE TRIPLE, SERGE SLOPE, SERGE WAVE MULT */
};
#define CHAR_BOOT 0u                             /* what plays when nothing is saved: the first folio, HERBARIUM */
#define NCHAR (sizeof CHARACTERS / sizeof CHARACTERS[0])

/* phase increments per MIDI note at the I2S clock (~44,117.6 Hz): 2^32 x f / fs */
static uint32_t NOTE_INC[128] = {           /* (v0.3.5: in SRAM (.data), not the flash: read every block) */
    795935u, 843264u, 893407u, 946532u, 1002816u, 1062446u, 1125622u, 1192555u,
    1263468u, 1338598u, 1418195u, 1502526u, 1591870u, 1686528u, 1786814u, 1893064u,
    2005631u, 2124892u, 2251245u, 2385111u, 2526937u, 2677196u, 2836391u, 3005051u,
    3183741u, 3373056u, 3573628u, 3786127u, 4011262u, 4249784u, 4502490u, 4770221u,
    5053874u, 5354393u, 5672781u, 6010102u, 6367482u, 6746112u, 7147257u, 7572255u,
    8022524u, 8499568u, 9004979u, 9540443u, 10107747u, 10708785u, 11345563u, 12020205u,
    12734963u, 13492224u, 14294513u, 15144509u, 16045049u, 16999137u, 18009958u, 19080886u,
    20215494u, 21417570u, 22691125u, 24040410u, 25469927u, 26984448u, 28589026u, 30289018u,
    32090097u, 33998274u, 36019916u, 38161772u, 40430989u, 42835141u, 45382251u, 48080820u,
    50939854u, 53968895u, 57178053u, 60578037u, 64180194u, 67996547u, 72039832u, 76323544u,
    80861978u, 85670281u, 90764501u, 96161639u, 101879708u, 107937791u, 114356106u, 121156073u,
    128360388u, 135993094u, 144079665u, 152647087u, 161723955u, 171340562u, 181529002u, 192323278u,
    203759416u, 215875581u, 228712211u, 242312147u, 256720777u, 271986189u, 288159329u, 305294175u,
    323447911u, 342681124u, 363058004u, 384646557u, 407518831u, 431751162u, 457424422u, 484624294u,
    513441554u, 543972377u, 576318658u, 610588349u, 646895822u, 685362249u, 726116009u, 769293114u,
    815037663u, 863502324u, 914848844u, 969248588u, 1026883108u, 1087944755u, 1152637316u, 1221176698u,
};
/* one sine period, 256 steps and the first again (for the interpolation), Q15 */
static int16_t SINE[257] = {                   /* (v0.3.5: in SRAM (.data): every oscillator reads it every sample;
                                                  * from the flash a cache miss goes out to the SPI chip) */
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285, 32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
    30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683, 27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
    23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868, 18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
    12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179, 6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
    0, -804, -1608, -2410, -3212, -4011, -4808, -5602, -6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530, -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790, -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971, -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285, -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683, -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868, -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179, -6393, -5602, -4808, -4011, -3212, -2410, -1608, -804,
    0,
};


enum { ST_OFF, ST_ATK, ST_DEC, ST_SUS, ST_REL };
#define ST_HELD(st) ((st) == ST_ATK || (st) == ST_DEC || (st) == ST_SUS)   /* (a key or a MIDI note holds it) */
#define ENV_ONE (1 << 24)
#define ENV_FLOOR (1 << 10)                      /* below this the voice is off (~-84 dB) */
#define LFO_INC 15580000u                        /* the vibrato: ~5 Hz, per block of CTL frames */
#define GATE_PER_BPM 1623u                       /* 2^32 / (60 x 44,117.6): a step a beat at 1 BPM, per sample */
static const uint8_t RHYTHM_STEPS[6] = {1, 2, 3, 4, 6, 8};   /* 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */

#define HERB_RAYS 6u
#define STR_MODES 24u                            /* ROSETTA: the string's modes */
#define BODY_AP 4u                               /* BALNEA: all-pass stages */
typedef struct {
    uint8_t stage, note, vel, zones;
    uint32_t cph, inc;                           /* the oscillator's phase; the note's increment */
    int32_t env;                                 /* 0 .. ENV_ONE */
    uint32_t age;                                /* when it started (the oldest is stolen) */
    int16_t dim[ND];                             /* its value per dimension now (0..127; PITCH: the note) */
    int16_t tgt[ND];                             /* where they go (they glide there) */
    uint32_t lfo_ph, rnd;
    int32_t walk;                                /* ASTRA: the entropy's drift, a random walk, Q15 */
    int32_t gate_g;                              /* RHYTHM: the gate's gain, Q15 */
    /* the folios' oscillators (reset when a voice starts from silence; grow at every note on) */
    uint32_t ph2;                                /* BALNEA's second oscillator */
    int32_t mdec[STR_MODES];                     /* ROSETTA: each mode's decay since the strike, Q15 */
    uint32_t pluck;                              /* ROSETTA: the grid step it was last struck on (PLUCK) */
    uint32_t clk, rate, cnt;                     /* ASTRA: the jittered clock, its rate till the next tick, the count */
    int32_t level;                               /* ASTRA: the staircase's level now, Q15 */
    uint32_t ray[HERB_RAYS];                     /* HERBARIUM's rays (ray 0: the note, at cph's place) */
    int32_t spacing;                             /* HERBARIUM: the ray spacing now, Q12, gliding to the step's */
    int32_t ya, yb;                              /* BALNEA: the two oscillators' last outputs (cross-modulation) */
    int32_t apx[BODY_AP], apy[BODY_AP];          /* BALNEA: the all-passes' last in and out */
    int32_t bl_y, bl_c, bl_last;                 /* polyBLEP (ASTRA, BALNEA): the sample held back, its correction, the
                                                  * last value (to see a step's height) */
    /* the new models (osc_models.c): their phases and states; reset when a voice starts from silence */
    uint32_t pa, pb, pc;
    int32_t ms[18];                              /* (each model its own use; [17]: the strike's samples left) */
    int32_t modal_return;                        /* MODAL: previous-sample return from mode 7 to mode 0 */
    uint8_t model_id;                             /* OSC_* whose state currently occupies this voice */
    int32_t bloom;                               /* BLOOM / CHEBYSHEV: the bloom, opened at each note, Q15 */
    uint16_t tw[3];                              /* TUBE NETWORK: the three tubes' write places */
    int32_t qprev[10];                           /* (v0.4.2) the new models' q[0..9] of the block before (Q_RAMP) */
    int32_t rmamp[STR_MODES];                    /* (v0.4.8) ROSETTA: the modes' amplitudes of the block before, glided
                                                  * from there sample by sample (POSITION, MIRROR, DECAY stepped them) */
    int32_t soft;                                /* (v0.4.8) the SOFT low-pass's state */
    uint8_t rm_ok, qn_prev;                      /* (rmamp valid; the stage count of the block before, Q_FRAC) */
    uint8_t qprev_ok;                            /* (0 at a note's start, a model change: no glide then) */
    int32_t fold_x0, fold_fb, fold_dc;           /* the FOLD module: ADAA's last in, the last out, the rectifiers' DC */
    int32_t fl[16];                              /* filter.c: the filters' state ([12]: the last out, [13]: the FM) */
    uint32_t fph;                                /* filter.c: FORMANT's wandering */
    uint32_t serge_phase;                         /* shared Serge cross-multiplier orbit: all oscillator families */
    uint16_t pw;                                 /* filter.c: PIPE's write place */
    int32_t last_out, xfade_from;                  /* de-click state at note/model boundaries */
    uint8_t xfade_left;                            /* 32-sample transition from the previous output */
    uint8_t quick;                               /* let go by the CPU guard: a short release (~10 ms) */
} voice_t;
static voice_t voice[NVOICE];
static uint32_t voice_clock;
static uint32_t c1_blocks;                       /* blocks in which core 1 rendered voices (the screen shows it) */

/* the block's shared values, settled on core 0 before the split; both cores only read them */
static struct {
    const character_t *ch;
    uint8_t coupling;
    int16_t lvl[ND];                             /* the levels, index by dimension */
    uint32_t beat0, beat_inc;                    /* the shared beat (RHYTHM's grid) at the block's start, per sample */
    int32_t atk_step, dec_shift, sus, rel_shift; /* ADSR: attack per sample, decay and release time constants (2^n
                                                  * samples), the sustain level (of ENV_ONE) */
    int32_t vca_curve, vca_velo;                 /* VCA: the curve, -64 (log) .. 0 (linear) .. 63 (exp); velocity 0..127 */
    int32_t lfo_val[4];                          /* LFO: the four LFOs now, Q15 (the drawing shows them too) */
    int32_t mod_src[11];                         /* the Voynich Matrix's sources: LFO A-D, velocity, pitch, beat, S&H, SEQ, ARP, LOGIC */
    int16_t mod[13];                             /* the Voynich Matrix: block-rate modulation, signed destination units */
    int32_t spot_dt;                             /* (v0.5.1) the page's dark spot: TIMBRE's small offset */
    uint32_t fold_type;                          /* FOLD: the type (FOLD_*, 0: none), drive Q8, bias, mix Q15 */
    int32_t fold_g, fold_bias, fold_mix;
    uint32_t filt_world;                         /* filter.c: the world (FW_*) */
    int32_t herb_spacing, herb_accent;           /* HERBARIUM: the sequence's step now: spacing Q12, accent Q15 */
    int32_t herb_slot;                           /* HERBARIUM: which of herb_mem sounds now (-1: none yet; the screen) */
    int32_t heart;                               /* BALNEA: the heart now (lub-dub on the beat), 0..32767 */
    uint32_t round;                              /* BALNEA: the meridian's round (a turn every four beats) */
    uint32_t slope_dest;                         /* SLOPE: where it goes (SL_*), and how far now, in knob units Q8 */
    int32_t slope_q8;
} blk;
static uint32_t synth_beat;                      /* the beat's phase (2^32 a beat): RHYTHM's grid */
static uint8_t synth_max = NVOICE;               /* the CPU guard (audio.c): voices allowed now, 4..NVOICE */
/* The self-calibrating guard (v0.3.7, the user's wish 13 Dec: heavy folio + FX combinations stuttered). Each block
 * synth_render times itself: core 0's voices (ticks per voice: cg_voice) and what follows the voices on core 0 alone
 * (collective filter, FX, reverb, master: cg_post). From these it splits the voices so both cores end together (the FX
 * on core 0, so core 1 takes more voices) and sets synth_fit, the voices that fit in CG_TARGET of a block; a new note
 * past min(synth_max, synth_fit) takes the oldest voice, and voices over it are let go quickly. Estimates rise at
 * once and fall slowly (a heavy moment is believed, a light one only after a while). */
#define CG_BLOCK ((uint32_t)((uint64_t)CTL * 1000000u * SYNTH_TICKS_PER_US / FS))   /* a block, in ticks */
#define CG_TARGET (CG_BLOCK * 7u / 10u)          /* (the rest: keys, events, the output copy, nested timers) */
static uint32_t cg_voice, cg_post;               /* ticks: one voice a block; core 0's work after the voices */
static uint8_t synth_fit = NVOICE;               /* voices that fit now (3..NVOICE) */
static uint16_t cg_cool __attribute__((unused));
static uint32_t cg_t_post;                       /* (the tick the voices ended)*/
static __attribute__((unused)) uint32_t cg_rise(uint32_t est, uint32_t s) { return s > est ? est + ((s - est + 1u) >> 1) : est - ((est - s) >> 5); }
static uint32_t synth_limit(void) { return synth_fit < synth_max ? synth_fit : synth_max; }
/* how many of nv voices core 0 renders, so that k cv + post and (nv - k) cv are as equal as they can be */
static uint32_t cg_split(uint32_t nv, uint32_t cv, uint32_t post)
{
    int32_t k;
    if (!cv)
        return (nv + 1u) >> 1;                   /* (no estimate yet: every other voice, as before) */
    if (cv > 0x01000000u || post > 0x08000000u)   /* (32 bits: no 64-bit division on the FM-1) */
        return post >= nv * cv ? 0u : (nv + 1u) >> 1;
    k = ((int32_t)(nv * cv) - (int32_t)post + (int32_t)cv) / (int32_t)(2u * cv);
    return (uint32_t)clamp(k, 0, (int32_t)nv);
}
/* the voices that fit in the target: both cores (core 0 also carries post), or core 0 alone */
static uint32_t cg_fit(uint32_t cv, uint32_t post, int two)
{
    uint32_t cap = two ? 2u * CG_TARGET : CG_TARGET, room;
    if (!cv)
        return NVOICE;
    room = post >= cap ? 0u : (cap - post) / cv;   /* (32 bits) */
    return room < 3u ? 3u : room > NVOICE ? NVOICE : room;
}
/* HERBARIUM's sequence: the last four notes played (oldest first from herb_w), the beats counted for its steps */
static uint8_t herb_mem[4], herb_vel[4], herb_n, herb_w;
static uint32_t beat_count;                      /* beats since the start (HERBARIUM's steps, BALNEA's meridian) */
static uint32_t synth_clock;                     /* samples rendered (the external clock's time base, keys.c) */
static uint32_t ext_beat_inc;                    /* an external MIDI clock's beat step per sample (0: none; keys.c) */
static uint8_t tempo(void) { return sys.bpm_ext ? sys.bpm_ext : sys.bpm; }   /* the tempo that plays (external first) */
/* SYNC (v0.5.2, the user, 14 Dec: "as much of the DSP as possible synced to the note gate and the BPM"): the slow
 * motions (the LFOs, the SLOPE's CYCLE, the FX's inner motion) take their phase from the beat, not their own clocks.
 * beat_shr(j): the beat position as a phase of a cycle of 2^j beats (j < 0: 2^-j cycles a beat). beat_m192(m): the
 * phase of a cycle of 192 / m beats (m = 3: 64 beats .. 1152: six a beat), the triplets included; computed from the
 * beat each block (no drift), a little short of exact only in the lowest bits. sync_pll: a phase that runs at the
 * locked rate and is pulled to the target over ~50 ms, so a knob turned (a new division) or the beat restarted (a
 * first note) glides instead of jumping */
static uint32_t beat_shr(int32_t j)
{
    if (j <= 0)
        return synth_beat << (uint32_t)-j;
    return (uint32_t)((((uint64_t)beat_count << 32) | synth_beat) >> (uint32_t)j);
}
static uint32_t beat_m192(uint32_t m)
{
    uint32_t r = (beat_count % 192u) * m % 192u;   /* (block rate: the divider is fine here) */
    uint32_t whole = r * 22369621u + r / 3u;     /* (r x 2^32 / 192) */
    return whole + (uint32_t)(((uint64_t)synth_beat * (m * 10923u)) >> 21);   /* (+ beat x m / 192) */
}
static uint32_t sync_pll(uint32_t ph, uint32_t inc_n, uint32_t target)
{
    ph += inc_n;
    return ph + (uint32_t)((int32_t)(target - ph) >> 6);
}
/* the ray spacing per interval over the lowest note, 0..24 semitones: 2^(x/12), Q12 */
static const uint16_t HERB_SPACING[25] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192,
                                          8679, 9195, 9742, 10321, 10935, 11585, 12274, 13004, 13777, 14596, 15464, 16384};
/* the four forms the sequence grows through, one per round of four steps: forward, branching, backward, spiral */
static const uint8_t HERB_FORM[4][4] = {{0, 1, 2, 3}, {0, 2, 1, 3}, {3, 2, 1, 0}, {0, 3, 1, 2}};

/* the step sounding now (core 0, in synth_settle): its spacing and accent into blk */
static void herb_step(void)
{
    uint32_t per = (sys.lvl[3] & 127u) < 43u ? 1u : (sys.lvl[3] & 127u) < 86u ? 2u : 4u;   /* STEP RATE: 1/4 1/8 1/16 */
    uint32_t eighths = beat_count * per + (uint32_t)(((uint64_t)synth_beat * per) >> 32), i, slot, root = 127;
    if (!herb_n) {                               /* nothing played yet: the harmonic series, full */
        blk.herb_spacing = 4096;
        blk.herb_accent = 32767;
        blk.herb_slot = -1;
        return;
    }
    for (i = 0; i < herb_n; i++)
        root = herb_mem[i] < root ? herb_mem[i] : root;
    slot = HERB_FORM[(eighths >> 2) & 3u][eighths & 3u] % herb_n;
    slot = (herb_w + 4u - herb_n + slot) & 3u;   /* (the oldest of the notes held first) */
    blk.herb_spacing = HERB_SPACING[clamp((int32_t)herb_mem[slot] - (int32_t)root, 0, 24)];
    blk.herb_accent = 16384 + pr_div127((int32_t)(herb_vel[slot] * 16383));
    blk.herb_slot = (int32_t)slot;
}

static inline uint32_t lcg(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s; }

static inline int32_t sine_at(uint32_t ph)
{
    uint32_t i = ph >> 24, f = (ph >> 9) & 0x7FFFu;
    int32_t a = SINE[i], b = SINE[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 15);
}

/* the note's values in every dimension from the levels and the couplings (one pass, from the levels: no feedback) */
static void voice_targets(voice_t *v)
{
    int32_t base[ND], dev[ND], j, i;
    base[D_PITCH] = v->note;
    dev[D_PITCH] = clamp(((int32_t)v->note - 60) * 2, -64, 64);
    for (j = 1; j < ND; j++) {
        base[j] = blk.lvl[j];
        if (j == D_TIMBRE) base[j] += blk.mod[0] + blk.spot_dt;
        if (j == D_MOTION) base[j] += blk.mod[1];
        if (j == D_SPACE) base[j] += blk.mod[2];
        base[j] = clamp(base[j], 0, 127);
        dev[j] = base[j] - 64;
    }
    v->tgt[D_PITCH] = v->note;
    for (j = 1; j < ND; j++) {
        int32_t x = base[j], c = 0;
        for (i = 0; i < ND; i++)
            if (i != j)
                c += blk.ch->cpl[i][j] * dev[i];
        x += c * blk.coupling / (64 * 127);
        if (!(v->zones >> j & 1u))               /* a dimension the note does not drive: neutral */
            x = j == D_SPACE ? 64 : 0;
        v->tgt[j] = (int16_t)clamp(x, 0, 127);
    }
}

/* once a block, the voice's own state from its dimensions (on the core that renders it) */
static void voice_block(voice_t *v, uint32_t *cinc, int32_t *pan, uint32_t *steps)
{
    int32_t j, dev;
    voice_targets(v);
    for (j = 1; j < ND; j++) {                   /* glide: a quarter of the way a block (~3 ms), at least a step */
        int32_t d = v->tgt[j] - v->dim[j];
        v->dim[j] += (int16_t)((d + (d > 0 ? 3 : d < 0 ? -3 : 0)) / 4);
    }
    v->lfo_ph += LFO_INC;
    dev = (pr_div127((int32_t)((sine_at(v->lfo_ph) * v->dim[D_MOTION]))) * 947) >> 15;   /* MOTION 127: +- 0.5 semitone */
    *cinc = v->inc + (uint32_t)(((int64_t)v->inc * dev) >> 15);
    *pan = v->dim[D_SPACE] * 258;
    *steps = v->dim[D_RHYTHM] ? RHYTHM_STEPS[(v->dim[D_RHYTHM] - 1) * 6 / 127] : 0u;
}

/* ---- the folios' oscillators: a block's settings (osc_setup), then one sample (osc_sample) ---- */
#define BODY_AP_MAX 60000                        /* BALNEA: (the all-passes' state bounded) */
typedef struct {
  union {
   struct {
    uint32_t base, div, step;                    /* ASTRA: the clock's mean rate, the division D, the staircase's step */
    int32_t sub;                                 /* ASTRA: SUB's level, Q15 */
    int32_t jit, prand;                          /* ASTRA: the jitter (Q15 of the rate), the chance a step is random
                                                  * (of 65536) */
    uint32_t rinc[HERB_RAYS];                    /* HERBARIUM: each ray's increment */
    int32_t ramp[HERB_RAYS];                     /* HERBARIUM: each ray's level, Q15 after the loudness norm */
    uint32_t nm;                                 /* ROSETTA: the modes below half the sample rate */
    int32_t mamp[STR_MODES];                     /* ROSETTA: each mode's amplitude now, Q15, summing to <= 32767 */
    int32_t dmamp[STR_MODES];                    /* (v0.4.8) ROSETTA: their step a sample */
    uint32_t incb, w16, up_g, dn_g;              /* BALNEA: B's increment; the peak (Q16), the slopes */
    int32_t kq, invs, xm, amp;                   /* BALNEA: the curve (1 - k, Q15; 0: straight), its gain, the
                                                  * cross-modulation, the level (Q15) */
    int32_t ap[BODY_AP];                         /* BALNEA: the all-passes' coefficients, Q15 */
   };
   struct {                                      /* the new models (osc_models.c), each its own use */
    uint32_t u[3];
    int32_t q[12], rc[16], rs[16], ga[8];
   };
  };
} osc_t;

/* ROSETTA's strike point: k of 24 (1..23) from POSITION 0..127 (the screen shows it too) */
static uint32_t rosetta_pos(int32_t lvl) { return 1u + (uint32_t)pr_div127((int32_t)((uint32_t)clamp(lvl, 0, 127) * 22u)); }

#include "dsp_prim.h"                            /* (the shared small functions: phases, folds, Chebyshev) */
#include "osc_models.c"                          /* (the seventeen models of 7 Dec) */
/* the SLOPE's places and its knob readers (the rest of it: before synth_settle) */
enum { SL_FILT_A, SL_FILT_B, SL_FX_A, SL_FX_B, SL_FX_C, SL_FX_MIX, SL_FOLD, SL_ORGAN, NSL };
enum { SLOPE_GATE, SLOPE_TRIG, SLOPE_CYCLE, SLOPE_FOLLOW, NSLOPE };
static const char *const SLOPE_DEST_NAME[NSL] = {"FILTER A", "FILTER B", "FX A", "FX B", "FX C", "FX MIX", "FOLD DRIVE",
                                                 "ORGANISM"};
static const char *const SLOPE_ALGO_NAME[NSLOPE] = {"SLOPE GATE", "SLOPE TRIGGER", "SLOPE CYCLE", "SLOPE FOLLOW"};
static int32_t slope_knob_q8(uint32_t knob, uint32_t dest)   /* a knob as the SLOPE moves it, 0 .. 127 << 8 */
{
    int32_t v = (int32_t)(knob & 127u) << 8;
    if (blk.slope_dest == dest)
        v += blk.slope_q8;
    return clamp(v, 0, 127 << 8);
}
static int32_t slope_knob(uint32_t knob, uint32_t dest) { return (slope_knob_q8(knob, dest) + 128) >> 8; }
#include "filter.c"                              /* (the filter's five worlds and the ORGANISM, 8 Dec) */

static void osc_setup(voice_t *v, osc_t *o, uint32_t *cincp, int32_t *pan, uint32_t *steps)
{
    uint32_t cinc = *cincp;
    int32_t tim = v->dim[D_TIMBRE], mot = v->dim[D_MOTION];
    switch (blk.ch->osc) {
    case OSC_HERBARIUM: {
        int32_t k, sum = 0, lv = 32767, tilt = 8192 + pr_div127((int32_t)(tim * 21000));   /* a ray's level x tilt per step out */
        int32_t sp = 4096 + (blk.herb_spacing - 4096) * v->dim[D_RHYTHM] / 64;   /* SEQ DEPTH: 0 .. 2 x the step's */
        cinc = *cincp = v->inc;                  /* (the knobs are the model's: no vibrato, gate or knob pan) */
        *steps = 0;
        *pan = mo_pan(v);
        tilt = tilt * blk.herb_accent >> 15;
        v->spacing += (clamp(sp, 1024, 20000) - v->spacing) / 8;   /* (glides to the step's spacing in ~6 ms) */
        for (k = 0; k < (int32_t)HERB_RAYS; k++) {
            uint64_t inc = cinc + (((uint64_t)cinc * (uint32_t)k * (uint32_t)v->spacing) >> 12);
            if (k)                               /* WIND: each ray's tuning shimmers, up to ~1.5 %, at its own rate */
                inc += (uint64_t)(int64_t)(((int64_t)inc * sine_at(v->lfo_ph * (uint32_t)(k + 1) + (uint32_t)k * 0x28F5C28Fu) * mot) >> 28);
            o->rinc[k] = (uint32_t)inc;
            o->ramp[k] = inc < 0x7FFFFFFFu ? lv : 0;   /* (a ray above half the sample rate stays dark: no fold-back) */
            sum += o->ramp[k];
            lv = lv * tilt >> 15;
        }
        for (k = 0; k < (int32_t)HERB_RAYS; k++)  /* (even loudness however far the rays reach) */
            o->ramp[k] = o->ramp[k] * 32767 / sum;   /* (32-bit: the FM-1's toolchain has no 64-bit division) */
        break;
    }
    case OSC_ASTRA: {
        int32_t x, d, tq;                        /* x: the entropy now, 0 (harmony) .. 32767 (noise) */
        uint32_t dmax;
        cinc = *cincp = v->inc;                  /* (no vibrato: MOTION is the drift here) */
        *steps = 0;                              /* (no gate, no knob pan: SERIES and SUB are KNOB 3 and 4) */
        *pan = mo_pan(v);
        o->sub = v->dim[D_SPACE] * 258;
        v->walk += (int32_t)(lcg(&v->rnd) >> 22) - 512;   /* DRIFT: a slow, leaky random walk of the entropy */
        v->walk -= v->walk >> 8;
        x = clamp(tim * 258 + pr_div127((int32_t)(clamp(v->walk, -32767, 32767) * mot)) / 2, 0, 32767);
        /* the dividers: D = 2^(1 + 7 (1 - x)), 2 .. 256, as fine as whole numbers allow; the clock at most half the
         * sample rate (high notes: fewer dividers) */
        tq = pr_div127((int32_t)((32767 - x) * 7)) * v->dim[D_RHYTHM];   /* (SERIES: how far the division may go, 127: all) */
        d = tq / 32767;                          /* whole octaves of division .. */
        o->div = (2u << d) + (2u << d) * (uint32_t)(tq % 32767) / 32767u;   /* .. and between */
        dmax = 0x7FFFFFFFu / (cinc ? cinc : 1u);
        if (o->div > dmax)
            o->div = dmax < 2u ? 2u : dmax;
        o->base = cinc * o->div;
        o->step = 65534u / (o->div - 1u);
        o->jit = (int32_t)((int64_t)x * x >> 15) * 19661 >> 15;   /* the jitter, up to 0.6 of a tick either way */
        o->prand = (int32_t)(((int64_t)x * x >> 15) * x >> 14);   /* random steps: x^3, all of them at the top */
        if (v->cnt >= o->div)
            v->cnt = 0;
        if (!v->rate)
            v->rate = o->base;
        break;
    }
    case OSC_ROSETTA: {
        uint32_t kq = 256u + (uint32_t)pr_div127((int32_t)((uint32_t)clamp(tim, 0, 127) * 22u * 256u)), n, st, tms;
        /* (v0.4.8: the strike point in Q8. POSITION moved it from node to node in jumps, a click each; now it rests on
         * each k/24 for three quarters of the way (the nodes exact, as rosetta_pos) and slides to the next in the
         * last quarter, the modes' amplitudes glided per sample) */
        kq = (kq & 255u) < 192u ? kq & ~255u : (kq & ~255u) + ((kq & 255u) - 192u) * 4u;
        int32_t m = clamp((mot - 64) * 32767 / 63, -32767, 32767), exc[STR_MODES], sum = 0;
        cinc = *cincp = v->inc;                  /* (no vibrato: MOTION is the mirror here) */
        if (*steps) {                            /* PLUCK: struck again on each step of the tempo's grid */
            st = (uint32_t)(((uint64_t)blk.beat0 * *steps) >> 32) + beat_count * *steps;
            if (st != v->pluck) {
                v->pluck = st;
                for (n = 0; n < STR_MODES; n++)
                    v->mdec[n] = 32767;
            }
        }
        *steps = 0;                              /* (no RHYTHM gate: PLUCK is the string's) */
        *pan = mo_pan(v);                        /* (no knob pan: KNOB 4 is DECAY) */
        o->nm = cinc ? 0x7FFFFFFFu / cinc : STR_MODES;   /* (modes at or above half the sample rate: silent) */
        if (o->nm > STR_MODES)
            o->nm = STR_MODES;
        /* the string's ring: ~4 s at C4, shorter up high; mode n's (1 + 0.08 n) times shorter */
        tms = (uint32_t)clamp(4000 - ((int32_t)v->note - 60) * 40, 600, 8000);
        tms = tms * (uint32_t)(32 + v->dim[D_SPACE]) / 96u;   /* DECAY: 1/3 .. 1.7 x (64: as it was) */
        for (n = 0; n < STR_MODES; n++) {
            int32_t sn = sine_at((n + 1u) * kq * 349525u);   /* sin((n+1) pi k / 24), k in Q8 (2^32 / 48 / 256) */
            int32_t g = 32768 + (n & 1u ? -m : m);   /* the mirror: (1 + m (-1)^(n+1)), n + 1 the harmonic */
            exc[n] = n < o->nm ? (int32_t)((int64_t)sn * g >> 15) / (int32_t)(n + 1u) : 0;
            sum += exc[n] < 0 ? -exc[n] : exc[n];
            v->mdec[n] = v->mdec[n] * (32767 - (int32_t)(164000u * (100u + 8u * n) / 100u / tms)) >> 15;
        }
        if (sum < 4096)                          /* (a struck node: nothing much rings; not blown up) */
            sum = 4096;
        for (n = 0; n < STR_MODES; n++) {        /* (v0.4.8: from the last block's amplitude to this one's, by samples) */
            int32_t t = exc[n] * (v->mdec[n] >> 1) / (sum >> 1);
            o->mamp[n] = v->rm_ok ? v->rmamp[n] : t;
            o->dmamp[n] = v->rm_ok ? pr_div2k(t - o->mamp[n], 5) : 0;
            v->rmamp[n] = t;
        }
        v->rm_ok = 1;
        while (o->nm > 1u && v->rmamp[o->nm - 1u] < 6 && v->rmamp[o->nm - 1u] > -6 &&
               o->mamp[o->nm - 1u] < 6 && o->mamp[o->nm - 1u] > -6)
            o->nm--;                             /* (the modes that have died away: not computed, v0.2.7) */
        break;
    }
    case OSC_BALNEA: {
        int32_t size = v->dim[D_TIMBRE], thick = v->dim[D_MOTION], mer = v->dim[D_RHYTHM], tens = v->dim[D_SPACE];
        int32_t hp = blk.heart * (12000 + tens * 162) >> 15;   /* the heart, harder as the muscles tense */
        int32_t m = pr_div127((int32_t)((127 - thick) * 65534));  /* the morph 0 (sine) .. 32767 (triangle) .. 65534 (saw) */
        int32_t mx = sine_at(blk.round), my = sine_at(blk.round * 2u + 0x40000000u);   /* the meridian: an eight */
        int32_t f, k;
        cinc = *cincp = v->inc;                  /* (no vibrato: THICK is the body's) */
        *steps = 0;                              /* (no RHYTHM gate: MERIDIAN is the body's) */
        *pan = 16384 + (mx * mer / 127) / 2;     /* left / right along the meridian */
        o->kq = m < 32767 ? 32767 - m : 0;
        if (o->kq < 2048)                        /* (all but straight: straight, the curve's gain would be huge) */
            o->kq = 0;
        o->invs = o->kq ? 1073709056 / sine_at((uint32_t)o->kq * 32767u) : 32768;
        o->w16 = 32768u + (uint32_t)((m > 32767 ? m - 32767 : 0) * 31457 >> 15);   /* the peak: 0.5 .. ~0.98 */
        o->up_g = 0xFFFE0000u / o->w16;              /* (65534 x 65536 / w16) */
        o->dn_g = 0xFFFE0000u / (65536u - o->w16);
        /* the vessels: B synced to A, its ratio 1 (large) .. 4 (small), stretched by the heart */
        o->incb = (uint32_t)(((uint64_t)cinc * (uint32_t)(4096 + pr_div127((int32_t)((127 - size) * 12288)) + (hp * 2048 >> 15))) >> 12);
        o->xm = tens * 170 + (hp * 8000 >> 15);  /* the cross-modulation: up to ~1/2 turn either way */
        o->amp = 26000 + (hp * 6767 >> 15);      /* (the heart in the level: a little) */
        /* the all-passes: 150 Hz (large) .. 1.8 kHz (small), up/down the meridian, the pulse wave, the tension */
        f = 150 + (127 - size) * (127 - size) * 1650 / 16129;
        f += f * (pr_div127((int32_t)(my * mer))) / 65536;
        f += f * hp / 81920 + f * tens / 254;
        for (k = 0; k < (int32_t)BODY_AP; k++) {
            int32_t wq = clamp(f, 40, 8000) * 23334 / 10000;   /* pi f / fs, Q15 */
            o->ap[k] = -(32768 - wq) * 32768 / (32768 + wq);   /* (tan - 1) / (tan + 1): its 90 degrees at f */
            f = f * 13 / 8;                      /* (each stage ~1.6 x the one before) */
        }
        break;
    }
    default:
        model_setup(v, o, cincp, pan, steps);
        break;
    }
    if (blk.ch->osc == OSC_XMOD)                 /* the matrix's X-MOD destination moves the peer depth */
        o->q[0] = clamp(o->q[0] + blk.mod[5] * 80, 0, 32767);
}

/* polyBLEP (v0.3.6, the user's wish 12 Dec: BLEP on): a step of height h that came d16 / 65536 of a sample before
 * this sample is smoothed by the two-sample polynomial residual: the sample before it gets h d^2 / 2, the one after
 * -h (1 - d)^2 / 2. The sample before has already gone, so the output is one sample late (22.7 us). ASTRA's staircase
 * steps and BALNEA's hard sync are the folios' discontinuities; between steps it passes the signal unchanged */
static inline int32_t blep_step(voice_t *v, int32_t y, int32_t h, uint32_t d16)
{
    int32_t out;
#ifdef BLEP_OFF                                  /* (host measurement only: the naive steps, tools/blep_check) */
    (void)v; (void)h; (void)d16;
    return y;
#endif
    out = v->bl_y + v->bl_c;
    v->bl_c = 0;
    if (h) {
        uint32_t d2 = (d16 * d16) >> 17, e = 65536u - d16, e2 = ((e >> 1) * (e >> 1)) >> 15;   /* d^2/2, (1-d)^2/2 */
        out += (int32_t)((int64_t)h * (int32_t)d2 >> 16);
        v->bl_c = -(int32_t)((int64_t)h * (int32_t)e2 >> 16);
    }
    v->bl_y = y;
    return out;
}
static inline uint32_t blep_frac(uint32_t past, uint32_t inc)   /* how long ago the step was: past / inc, Q16 */
{
    uint32_t q = inc >> 16;
    if (!q)
        return 0u;
    q = (past >> 16 << 16) / q;                  /* (once per step only: the divider is fine here) */
    return q > 65535u ? 65535u : q;
}

/* BALNEA's morphing wave at phase ph: a triangle with its peak at w16 (0.5: symmetric .. ~1: a saw), through the
 * curve sin(a t) / sin(a) (a = pi/2 x kq: a sine from the symmetric triangle; kq 0: straight) */
static inline int32_t body_wave(uint32_t ph, const osc_t *o)
{
    uint32_t u = ph >> 16;
    int32_t t = u < o->w16 ? -32767 + (int32_t)(((uint64_t)u * o->up_g) >> 16)
                           : 32767 - (int32_t)(((uint64_t)(u - o->w16) * o->dn_g) >> 16);
    t = clamp(t, -32767, 32767);
    if (!o->kq)
        return t;
    return clamp((int32_t)(((int64_t)sine_at((uint32_t)(t * o->kq)) * o->invs) >> 15), -32767, 32767);
}

/* the folio's sample (Q15), and its phases moved on */
static inline int32_t osc_sample(voice_t *v, const osc_t *o, uint32_t cinc, uint32_t i, uint32_t vid)
{
    int32_t c;
    switch (blk.ch->osc) {
    case OSC_HERBARIUM: {
        uint32_t k;
        int32_t rays[HERB_RAYS], linked = 0;
        c = 0;
        for (k = 0; k < HERB_RAYS; k++) {
            rays[k] = sine_at(v->ray[k]);
            c += rays[k] * o->ramp[k] >> 15;
            v->ray[k] += o->rinc[k];
        }
        /* Each botanical ray is a distinct Serge signal. Neighbouring leaves
           cross-multiply; the final ray closes the ring back to the first. */
        for (k = 0; k < HERB_RAYS; k++) {
            uint32_t next = k + 1u;
            if (next == HERB_RAYS)
                next = 0;
            linked += pf_serge_cross(rays[k], rays[next],
                                     256 + v->dim[D_TIMBRE] * 4);
        }
        linked = pr_div6(linked);              /* (v0.3.3: was linked /= 6u, an unsigned division of a
                                                  * signed sum: a negative sum became a huge positive one) */
        c += (int32_t)(((int64_t)(linked - c) * (v->dim[D_TIMBRE] * 129)) >> 15);
        return clamp(c, -32767, 32767);
    }
    case OSC_ASTRA: {
        uint32_t was = v->clk, d16 = 0, old_rate = v->rate;
        int32_t tick = 0;
        v->clk += v->rate;
        if (v->clk < was) {                      /* a tick: the divider counts, the next interval is drawn */
            tick = 1;
            d16 = blep_frac(v->clk, old_rate);
            uint32_t r = lcg(&v->rnd);
            int32_t rn = (int32_t)(r >> 17) - 16384;   /* -16384 .. 16383 */
            if (++v->cnt >= o->div) {
                v->cnt = 0;
                v->ms[16] = v->ms[16] > 0 ? -1 : 1;   /* (SUB: the last stage's square, an octave down) */
            }
            v->level = (int32_t)(r & 0xFFFFu) < o->prand ? (int32_t)(lcg(&v->rnd) >> 16) - 32768   /* a random step */
                                                          : -32767 + (int32_t)(v->cnt * o->step);
            v->rate = o->base + (uint32_t)(((int64_t)o->base * o->jit >> 15) * rn >> 14);
            if (v->rate > 0x7FFFFFFFu)
                v->rate = 0x7FFFFFFFu;
        }
        {
            int32_t carrier = o->sub
                ? clamp(v->level + pr_div32767((v->ms[16] * 16000 - pr_div2k(v->level, 1)) * o->sub), -32767, 32767)
                : clamp(v->level, -32767, 32767);
            int32_t step = tick ? carrier - v->bl_last : 0;
            v->bl_last = carrier;
            carrier = blep_step(v, carrier, step, d16);   /* (the staircase's steps band-limited, v0.3.6) */
            /* The entropy staircase is the carrier; a separate 3:2 orbit is
               the modulator, so the Serge product moves from noise to harmony. */
            int32_t modulator, linked, mix = v->dim[D_TIMBRE] * 258;
            uint32_t inc2 = cinc + (cinc >> 1);
            if (inc2 > 0x7FFFFFFFu) inc2 = 0x7FFFFFFFu;
            v->pa += inc2;
            modulator = sine_at(v->pa);
            linked = pf_serge_cross(carrier, modulator, 256 + v->dim[D_TIMBRE] * 4);
            return clamp(carrier + ((linked - carrier) * mix >> 15), -32767, 32767);
        }
    }
    case OSC_ROSETTA: {                          /* the modes by sin((n+1)x) = 2 cos(x) sin(nx) - sin((n-1)x) */
        int32_t s1 = sine_at(v->cph), c2 = sine_at(v->cph + 0x40000000u), sp = 0, sn = s1, acc = 0, even = 0, odd = 0, t;
        uint32_t n;
        for (n = 0; n < o->nm; n++) {
            int32_t part = sn * o->mamp[n] >> 15;
            acc += part;
            if (n & 1u) odd += part; else even += part;
            t = ((c2 * sn + 8192) >> 14) - sp;
            sp = sn;
            sn = t;                              /* (no clamp: the recursion stays within its rounding, ~1 %) */
        }
        v->cph += cinc;
        {
            /* The two interleaved modal families become separate Serge
               buses; their product adds nonlinear coupling without erasing
               the string's position, mirror, or decay envelope. */
            int32_t linked = pf_serge_cross(even, odd, 384 + v->dim[D_TIMBRE] * 3);
            int32_t mix = v->dim[D_TIMBRE] * 129;
            return clamp(acc + (int32_t)(((int64_t)(linked - acc) * mix) >> 15), -32767, 32767);
        }
    }
    case OSC_BALNEA: {
        uint32_t was = v->cph, k, d16 = 0;
        int32_t x, y, h = 0, cont = 0;
        v->cph += cinc;
        if (v->cph < was) {                      /* (hard sync: B starts again with A) */
            d16 = blep_frac(v->cph, cinc);
            cont = body_wave(v->ph2 + o->incb + ((uint32_t)(v->ya * o->xm) << 1), o);   /* (B, had it gone on) */
            v->ph2 = 0;
            h = 1;
        } else
            v->ph2 += o->incb;
        v->ya = body_wave(v->cph + ((uint32_t)(v->yb * o->xm) << 1), o);   /* each warps the other's phase */
        v->yb = body_wave(v->ph2 + ((uint32_t)(v->ya * o->xm) << 1), o);
        x = (v->ya + v->yb) >> 1;
        x = blep_step(v, x, h ? (v->yb - cont) >> 1 : 0, d16);   /* (the sync's jump band-limited, v0.3.6) */
        y = x;
        for (k = 0; k < BODY_AP; k++) {          /* y = a x + x[-1] - a y[-1] */
            int32_t out = clamp((o->ap[k] * y >> 15) + v->apx[k] - (o->ap[k] * v->apy[k] >> 15), -BODY_AP_MAX, BODY_AP_MAX);
            v->apx[k] = y;
            v->apy[k] = out;
            y = out;
        }
        {
            int32_t body = (x + y) >> 1;
            int32_t vascular = clamp(v->ya - v->yb, -32767, 32767);
            int32_t linked = pf_serge_cross(body, vascular, 256 + v->dim[D_SPACE] * 4);
            int32_t mix = v->dim[D_SPACE] * 258;
            body += (int32_t)(((int64_t)(linked - body) * mix) >> 15);
            return clamp(body * o->amp >> 15, -32767, 32767);
        }
    }
    default:
        return clamp(model_sample(v, o, cinc, i, vid), -32767, 32767);
    }
}

/* Q_RAMP (v0.4.2, the user, 13 Dec: clicks with PHYLLOTAXIS FOLD; the HAND, on from power-on, moves two of the
 * model's knobs a step at a time): the models whose q[0..3] are continuous amounts (a bias in a fold, a depth, a
 * gain) get them glided from the last block's to this one's over the block, a sample at a time, not a jump at the
 * block's edge. A bit per q; discrete ones (XMOD's mode, ...) are left out */
static uint32_t q_ramp_mask(uint32_t osc)
{
    switch (osc) {
    case OSC_RCHAOS: case OSC_DUAL: case OSC_VECTOR: case OSC_COMPLEX: return 7u;
    case OSC_PHYLLO: case OSC_CASCADE: return 0x1Fu;   /* (+ q3 q4: the last stage's weight, 1 / count; q_frac_slot) */
    case OSC_ROOTD: return 15u;
    case OSC_ORBFM: case OSC_ZODIAC: case OSC_HFOLD: case OSC_XMOD: return 3u;
    case OSC_BLOOM: return 15u;                  /* (BLOOM: v0.4.7; + q2 q3, its last tier's weight, 1 / count) */
    case OSC_TRIPTYCH: case OSC_ANIMISTIC: case OSC_SERGE_TRIPLEX: case OSC_SERGE_MIRROR: case OSC_SERGE_RUNG:
    case OSC_SERGE_SLOPE: return 7u;   /* (v0.4.8) */
    case OSC_SERGE_WAVEMULT: return 7u;      /* (+ q2, the last stage's weight) */
    case OSC_MEDICINE: return 3u;
    case OSC_RELIGION: case OSC_MPULSE: return 15u;
    case OSC_HYDRO: return 0x1Fu;
    case OSC_TUBE: return 0xE7u;                 /* (v0.4.8: + the three lengths, q5..7: they glide) */
    case OSC_SERGE_TRIPLE: return 0xEFu;
    case OSC_CHEBY: return 0x3FFu;            /* (v0.4.7: its eight weights, the drive, the mix) */
    case OSC_FRACTAL: return 1u;              /* (v0.4.7: q[1], the scale, is a choice of three) */
    default: return 0u;
    }
}

/* SOFT (v0.4.8, the user, 14 Dec: "go through every model for crackle"): the models whose waveform has hard corners
 * (folds, sync, wave multipliers at full drive: a sample-to-sample change up to a third of full scale, aliasing heard
 * as crackle) run through a one-pole low-pass at ~11 kHz per voice: the corners rounded, the colour kept. The smooth
 * ones (HERBARIUM, ROSETTA, the bloom family, ZODIAC, MODAL, HYDROPHONE, TUBE, MERIDIAN, TRIPTYCH ...) not */
#define SOFT_MODELS ((1ull << OSC_ASTRA) | (1ull << OSC_BALNEA) | (1ull << OSC_COMPLEX) | (1ull << OSC_RCHAOS) | \
                     (1ull << OSC_DUAL) | (1ull << OSC_ORBFM) | (1ull << OSC_VECTOR) | (1ull << OSC_HFOLD) | \
                     (1ull << OSC_FRACTAL) | (1ull << OSC_ANIMISTIC) | (1ull << OSC_CASCADE) | (1ull << OSC_MEDICINE) | \
                     (1ull << OSC_RELIGION) | (1ull << OSC_SERGE_TRIPLEX) | (1ull << OSC_SERGE_MIRROR) | \
                     (1ull << OSC_SERGE_RUNG) | (1ull << OSC_SERGE_TRIPLE) | (1ull << OSC_SERGE_SLOPE) | \
                     (1ull << OSC_SERGE_WAVEMULT))

/* the models whose stage count fades its last stage in (osc_models.c mo_frac_count): the count's u index, the
 * weight's q index (v0.4.8) */
static int q_frac_slot(uint32_t osc, uint32_t *cnt, uint32_t *w)
{
    switch (osc) {
    case OSC_PHYLLO: case OSC_CASCADE: *cnt = 0u; *w = 3u; return 1;
    case OSC_BLOOM: *cnt = 0u; *w = 2u; return 1;
    case OSC_SERGE_WAVEMULT: *cnt = 1u; *w = 2u; return 1;
    default: return 0;
    }
}

/* one voice, n frames, added into the buses l, r (Q15 x velocity / 128) */
static void voice_render(voice_t *v, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t i, cinc, steps, bph = blk.beat0, vid = (uint32_t)(v - voice);
    int32_t pan, g = (128 - pr_div127((int32_t)(blk.vca_velo * (127 - (int32_t)v->vel))))   /* (VELO 0: every note the same) */
                     * MODEL_TRIM_OF(sys.character % NCHAR) >> 3;   /* (Q12, the model's level, v0.3.9) */
    osc_t o;
    filt_t fi;
    int32_t dq[10];
    uint32_t qm, rmr, soft;
    if (v->model_id != blk.ch->osc) {          /* a live voice may outlast a folio change */
        v->xfade_from = v->last_out;
        v->xfade_left = 32u;
        model_clear(v);
        v->model_id = blk.ch->osc;
        model_strike(v);
    }
    voice_block(v, &cinc, &pan, &steps);
    osc_setup(v, &o, &cinc, &pan, &steps);
    {   /* (Q_RAMP: start where the last block ended, a step a sample towards this block's) */
        uint32_t k, mk = q_ramp_mask(blk.ch->osc), cs, wi;
        if (q_frac_slot(blk.ch->osc, &cs, &wi)) {   /* (a count with a fading last stage: when the count moved, the
                                                  * weight starts from where that stage was: 0 new, whole leaving) */
            uint32_t nn = o.u[cs];
            if (v->qprev_ok && nn != v->qn_prev)
                v->qprev[wi] = nn > v->qn_prev ? 0 : 32768;
            v->qn_prev = (uint8_t)nn;
        }
        for (k = 0; k < 10u; k++) {
            int32_t t = o.q[k];
            dq[k] = 0;
            if (!(mk >> k & 1u))
                continue;
            if (v->qprev_ok) {
                o.q[k] = v->qprev[k];
                dq[k] = pr_div2k(t - v->qprev[k], 5);
            }
            v->qprev[k] = t;
        }
        qm = mk;
        v->qprev_ok = mk ? 1u : 0u;
        rmr = blk.ch->osc == OSC_ROSETTA;
        soft = SOFT_MODELS >> blk.ch->osc & 1u;
    }
    filter_setup(v, &fi);
    for (i = 0; i < n; i++) {
        int32_t c, a, gt;
        if (v->stage == ST_ATK) {                /* ADSR: up to the top ... */
            v->env += blk.atk_step;
            if (v->env >= ENV_ONE) {
                v->env = ENV_ONE;
                v->stage = ST_DEC;
            }
        } else if (v->stage == ST_DEC) {         /* ... down towards the sustain level (a curve) ... */
            int32_t d = v->env - blk.sus;
            v->env -= (d >> blk.dec_shift) + (d > 0);
            if (v->env <= blk.sus) {
                v->env = blk.sus;
                v->stage = ST_SUS;
            }
        } else if (v->stage == ST_SUS) {         /* ... held there (it follows the S knob) ... */
            v->env += (blk.sus - v->env) >> 10;
        } else if (v->stage == ST_REL) {         /* ... and away when let go (quickly: the CPU guard's) */
            v->env -= (v->env >> (v->quick ? 6 : blk.rel_shift)) + 1;
            if (v->env < ENV_FLOOR) {
                v->env = 0;
                v->stage = ST_OFF;
                break;
            }
        }
        c = osc_sample(v, &o, cinc + (uint32_t)((int64_t)(int32_t)(cinc >> 1) * v->fl[13] >> 14), i, vid);   /* (ORGANISM's
                                                  * feedback in the frequency) */
        if (soft) {                              /* (v0.4.8, the user: no crackle: the sharp models' edges rounded) */
            v->soft += (c - v->soft) * 26000 >> 15;
            c = v->soft;
        }
        if (rmr) {                               /* (ROSETTA's amplitudes, v0.4.8) */
            uint32_t k;
            for (k = 0; k < o.nm; k++)
                o.mamp[k] += o.dmamp[k];
        }
        if (qm) {                                /* (Q_RAMP) */
            uint32_t k, m;
            for (k = 0, m = qm; m; k++, m >>= 1)
                if (m & 1u)
                    o.q[k] += dq[k];
        }
        if (blk.ch->osc == OSC_XMOD)              /* (only CROSS-MOD reads the voices' history: one model at a time) */
            xmod_capture(vid, i, c);
        if (blk.fold_mix) {                       /* ten living fold types; DRY at 0 skips the work (v0.2.7) */
            int32_t f = pf_fold(blk.fold_type, c, blk.fold_g, blk.fold_bias, xbus[i], v->fold_fb, &v->fold_x0, &v->fold_dc);
            f = clamp(f, -32767, 32767);
            v->fold_fb = f;
            c += (f - c) * blk.fold_mix >> 15;
        }
        c = filter_voice(v, &fi, c, &v->fl[13], vid);  /* the filter (and the ORGANISM round it) */
        gt = 32767;
        bph += blk.beat_inc;
        if (steps)                               /* RHYTHM: on for the first half of each step of the shared beat */
            gt = bph * steps < 0x80000000u ? 32767 : 0;
        v->gate_g += (gt - v->gate_g) >> 5;
        {   /* VCA: the envelope through its curve, the velocity as much as VELO says */
            int32_t e = v->env >> 9, e2 = (e >> 1) * (e >> 1) >> 13;   /* (e Q15; e2 = e^2) */
            e += blk.vca_curve >= 0 ? (e2 - e) * blk.vca_curve / 63 : (e - e2) * -blk.vca_curve / 64;
            a = (int32_t)(((int64_t)((c * e) >> 15) * g >> 12) * v->gate_g >> 15);   /* (64 bits: the trim may lift it) */
        }
        /* A model reset, retrigger or voice steal must not step the DAC from an
           unrelated old sample to a new oscillator value. Blend over 32 samples. */
        if (v->xfade_left) {
            uint32_t left = v->xfade_left;
            a = pr_div2k(v->xfade_from * (int32_t)left + a * (int32_t)(32u - left), 5);   /* (32-bit: the FM-1 has no
                                                  * 64-bit division; |a| < 2^16, so it fits) */
            v->xfade_left--;
        }
        v->last_out = a;
        l[i] += (a * (32767 - pan)) >> 15;
        r[i] += (a * pan) >> 15;
    }
    /* Publish once per voice; the next block reads after both cores finish. */
    xmod_publish(vid, i);
}

/* core 1's job: the voices in arg's low 8 bits (NVOICE <= 8), n = arg >> 8 frames, into its buses */
static int32_t c1_l[CTL], c1_r[CTL];
static void c1_voices(uint32_t arg)
{
    uint32_t k, n = arg >> 8, i;
    for (i = 0; i < n; i++)
        c1_l[i] = c1_r[i] = 0;
    for (k = 0; k < NVOICE; k++)
        if (arg >> k & 1u)
            voice_render(&voice[k], n, c1_l, c1_r);
}

/* LFO (the rosettes): four coupled LFOs, one on each of the folio's knobs (TIMBRE MOTION RHYTHM SPACE, or what the
 * folio makes of them). RATE ~0.03 .. ~7 Hz; DEPTH up to +-64 on the knob; SPREAD sets them apart: their phases a
 * quarter turn each and their rates 1, 1.25, 1.5, 1.75 times the first at 127; SHAPE morphs sine -> triangle ->
 * square -> sample-and-hold. On core 0, once a block (synth_render moves it on): both cores read the result */
static uint32_t lfo_ph[4];
static int32_t lfo_sh[4];
static uint32_t lfo_rnd = 0x51A5u;
static int32_t lfo_shape(uint32_t ph, uint32_t k, uint32_t shape)   /* one LFO's value, Q15 */
{
    int32_t w[4], f;
    uint32_t z;
    w[0] = sine_at(ph);
    w[1] = ph < 0x80000000u ? -32767 + (int32_t)(ph >> 15) : 32767 - (int32_t)((ph - 0x80000000u) >> 15);   /* (a triangle) */
    w[1] = clamp(w[1], -32767, 32767);
    w[2] = ph < 0x80000000u ? 32767 : -32767;
    w[3] = lfo_sh[k];
    z = shape * 3u;                              /* (0 .. 381: which pair, and how far between them) */
    f = (int32_t)(z % 127u) * 258;
    z /= 127u;
    if (z >= 3u)
        return w[3];
    return w[z] + (int32_t)((int64_t)(w[z + 1u] - w[z]) * f >> 15);
}
static void lfo_settle(void)
{
    uint32_t k, depth = sys.lfo[1] & 127u, spread = sys.lfo[2] & 127u, shape = sys.lfo[3] & 127u;
    for (k = 0; k < 4u; k++) {
        uint32_t ph = lfo_ph[k] + k * spread * (0x40000000u / 127u);
        blk.lfo_val[k] = depth ? lfo_shape(ph, k, shape) : 0;
    }
}
/* (v0.5.2) RATE in sixteen steps of the beat: 64 48 32 24 16 12 8 6 4 3 2 1 beats a cycle, then 2 3 4 6 cycles a
 * beat (cycles per 192 beats below); SPREAD: the other three at whole multiples of the first (x1..x4 at 127) */
static const uint16_t LFO_M192[16] = {3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 192, 384, 576, 768, 1152};
static uint32_t lfo_base;
static void lfo_advance(uint32_t n)              /* (core 0, after the block: the beat already moved on) */
{
    uint32_t k, m = LFO_M192[(sys.lfo[0] & 127u) >> 3], spread = sys.lfo[2] & 127u;
    uint32_t inc = (uint32_t)(((uint64_t)blk.beat_inc * (m * 10923u)) >> 21);
    lfo_base = sync_pll(lfo_base, inc * n, beat_m192(m));
    for (k = 0; k < 4u; k++) {
        uint32_t was = lfo_ph[k];
        lfo_ph[k] = lfo_base * (1u + (k * spread + 63u) / 127u);
        if (lfo_ph[k] < was && was - lfo_ph[k] > 0x80000000u)   /* (a round: sample-and-hold takes a new value) */
            lfo_sh[k] = (int32_t)(lcg(&lfo_rnd) >> 16) - 32768;
    }
}

/* the SLOPE (v0.3.0, the user's wish 11 Dec): a second envelope after Serge's slope generators, a rise and a fall,
 * sent to one place the knobs of the other modules cannot reach while they play: the filter's first two knobs, the
 * FX's three and its MIX, the FOLD's drive, the ORGANISM's feedback. ALGORITHM: GATE (up while a key is held, down
 * after: AR), TRIGGER (a note starts a whole rise and fall: AD), CYCLE (rising and falling on its own: a slow
 * oscillator), FOLLOW (it slews toward the last note's pitch: the keyboard, glided). RISE and FALL ~1 ms .. ~7 s;
 * DEPTH: 64 none, under it down, over it up (a whole knob each way); DEST: one of eight. It moves once a block on
 * core 0 (slope_advance, after the block); synth_settle hands the offset to both cores in blk. Readers take their
 * knob through slope_knob_q8 */
static int32_t slope_v;                          /* now, 0..32767 */
static uint8_t slope_up;                         /* TRIGGER, CYCLE: rising */
static uint32_t slope_trig, slope_seen;          /* note ons counted (synth_note_on); those the SLOPE has seen */
static uint32_t slope_grid;                      /* (CYCLE: the grid point last seen, and its size) */
static int8_t slope_gj;
static uint8_t slope_note = 60;                  /* the last note played (FOLLOW) */
static uint16_t slope_tab[128];                  /* (v0.3.5: the step a block for each knob value, made once: synth_init) */
static int32_t slope_step_calc(uint32_t knob, uint32_t n)   /* full scale per block: ~1 ms .. ~7 s, exponential */
{
    uint32_t k = knob & 127u, len = 44u << (k / 10u);
    len += len * (k % 10u) / 10u;
    return (int32_t)clamp((int32_t)(32767u * n / len), 1, 32767);
}
static int32_t slope_step(uint32_t knob, uint32_t n)
{
    return n == CTL && slope_tab[knob & 127u] ? slope_tab[knob & 127u] : slope_step_calc(knob, n);
}
static void slope_advance(uint32_t n)            /* (core 0, after the block) */
{
    uint32_t k, gate = 0, trig = slope_trig != slope_seen;
    int32_t up = slope_step(sys.slope[0], n), dn = slope_step(sys.slope[1], n), target;
    slope_seen = slope_trig;
    for (k = 0; k < NVOICE; k++)
        gate |= voice[k].stage != ST_OFF && voice[k].stage != ST_REL;
    switch (sys.slope_algo % NSLOPE) {
    case SLOPE_GATE:
        target = gate ? 32767 : 0;
        break;
    case SLOPE_TRIG:
        if (trig)
            slope_up = 1;
        if (slope_up && slope_v >= 32767)
            slope_up = 0;
        target = slope_up ? 32767 : 0;
        break;
    case SLOPE_CYCLE: {                          /* (v0.5.2: a rise and fall from every point of a beat grid: the
                                                  * grid the shortest of 1/4 .. 16 beats the whole rise and fall fits) */
        uint32_t len = 32767u / (uint32_t)up * n + 32767u / (uint32_t)dn * n, beat = 0xFFFFFFFFu / blk.beat_inc;
        int32_t j = -2;
        uint32_t idx;
        while (j < 4 && (j < 0 ? beat >> (uint32_t)-j : beat << (uint32_t)j) < len)
            j++;
        idx = j < 0 ? synth_beat >> (32u + (uint32_t)j) : beat_count >> (uint32_t)j;
        if (idx != slope_grid || j != slope_gj) {
            if (idx != slope_grid)
                slope_up = 1;
            slope_grid = idx;
            slope_gj = (int8_t)j;
        }
        if (slope_up && slope_v >= 32767)
            slope_up = 0;
        target = slope_up ? 32767 : 0;
        break;
    }
    default:                                     /* FOLLOW: two octaves under C4 .. two over, as 0 .. 1 */
        target = clamp(((int32_t)slope_note - 36) * 32767 / 48, 0, 32767);
        break;
    }
    slope_v = slope_v < target ? (slope_v + up > target ? target : slope_v + up)
                               : (slope_v - dn < target ? target : slope_v - dn);
}

/* the block's shared values from the knobs (core 0, before the split); also at a note on */
/* THE DARK SPOT (v0.5.1, the user, 14 Dec: "a dark spot in the background, moving with each of the 128 presets; its
 * place reused for small deviations in the DSP"): folio_ui.c bakes the sheepskin from the preset's number and finds its
 * darkest stain; its x (left .. right) tunes the notes started after it by -6 .. +6 cents (synth_spot_dx, /4096), its y
 * (top .. bottom) moves TIMBRE by -3 .. +3 (synth_spot_dt). Main loop writes, the audio reads (single words) */
static volatile int32_t synth_spot_dx, synth_spot_dt;
static void synth_settle(void)
{
    uint32_t j, ch = sys.character < NCHAR ? sys.character : 0u, rel;
    blk.ch = &CHARACTERS[ch];
    blk.coupling = sys.coupling & 127u;
    blk.spot_dt = synth_spot_dt;
    blk.lvl[D_PITCH] = 64;
    for (j = 1; j < ND; j++)
        blk.lvl[j] = (int16_t)(sys.lvl[j - 1] & 127u);
    blk.beat_inc = ext_beat_inc ? ext_beat_inc : (uint32_t)clamp(sys.bpm, 40, 240) * GATE_PER_BPM;   /* (external first) */
    blk.beat0 = synth_beat;
    rel = sys.adsr[0] & 127u;                    /* ADSR (the page's knobs; a folio sets them when it is chosen) */
    blk.atk_step = ENV_ONE / (90 + (int32_t)(rel * rel) * 5);   /* A: ~2 ms .. ~1.8 s */
    blk.dec_shift = 7 + pr_div127((int32_t)((sys.adsr[1] & 127u) * 9));      /* D: time constant ~3 ms .. ~1.5 s */
    blk.sus = (int32_t)(sys.adsr[2] & 127u) * (ENV_ONE / 127);   /* S: 0 .. the top */
    blk.rel_shift = 9 + pr_div127((int32_t)((sys.adsr[3] & 127u) * 8));      /* R: time constant ~12 ms .. ~3 s */
    blk.vca_curve = (int32_t)(sys.vca[1] & 127u) - 64;
    blk.vca_velo = sys.vca[2] & 127u;
    pr_zero = (int32_t)(sys.master_q12 >> 15);   /* (always 0: dsp_prim.h PR_OPAQUE) */
    blk.slope_dest = (sys.slope[3] & 127u) * NSL / 128u;   /* SLOPE: DEPTH 64 none, a whole knob each way */
    blk.slope_q8 = slope_v * (((int32_t)(sys.slope[2] & 127u) - 64) * 512) / 32768;   /* (32 bits: |x| < 2^30) */
    blk.filt_world = sys.filt_world < NFW ? sys.filt_world : 0u;
    blk.fold_type = fold_type_of(sys.fold[3]);   /* (v0.5.3: eight folds, dsp_prim.h FOLD_ORDER) */
    blk.fold_g = 256 + slope_knob_q8(sys.fold[1], SL_FOLD) * 28 / 256;   /* DRIVE: 1 .. ~15 x */
    blk.fold_bias = ((int32_t)(sys.fold[2] & 127u) - 64) * 512;
    blk.fold_mix = (int32_t)(sys.fold[0] & 127u) * 258;
    lfo_settle();
    {   /* the Voynich Matrix (HOME): four lanes, source -> destination x signed depth, once a block */
        uint32_t b;
        for (j = 0; j < 4; j++)
            blk.mod_src[j] = blk.lfo_val[j];
        blk.mod_src[4] = sys.last_note < 128u ? ((int32_t)(sys.last_vel & 127u) - 64) * 512 : 0;
        blk.mod_src[5] = ((int32_t)((sys.last_note < 128u) ? sys.last_note : 60u) - 60) * 512;
        blk.mod_src[6] = blk.beat0 < 0x80000000u ? (int32_t)(blk.beat0 >> 15) - 32767
                                                 : 32767 - (int32_t)((blk.beat0 - 0x80000000u) >> 15);
        blk.mod_src[7] = lfo_sh[0];
        blk.mod_src[8] = sys.player_seq_mod;
        blk.mod_src[9] = sys.player_arp_mod;
        blk.mod_src[10] = sys.player_logic_mod;
        memset(blk.mod, 0, sizeof blk.mod);
        for (b = 0; b < 4u; b++) {
            uint32_t k = b * 3u, src = sys.matrix[k] % 11u, dst = sys.matrix[k + 1u] % 13u;
            int32_t depth = (int32_t)(sys.matrix[k + 2u] & 127u) - 64;
            blk.mod[dst] = (int16_t)clamp(blk.mod[dst] + blk.mod_src[src] * depth / 32767, -64, 63);
        }
        blk.fold_g = clamp(blk.fold_g + blk.mod[3] * 32, 256, 4096);
        blk.fold_bias = clamp(blk.fold_bias + blk.mod[4] * 256, -32768, 32767);
    }
    for (j = 1; j < ND; j++)                     /* (the LFOs on the four knobs: DEPTH 127 is +-64) */
        blk.lvl[j] = (int16_t)clamp(blk.lvl[j] + blk.lfo_val[j - 1] * (int32_t)(sys.lfo[1] & 127u) / 65026, 0, 127);
    herb_step();
    {   /* BALNEA's heart: lub at the beat, dub at 0.28 of it, each a quick rise and a falling curve */
        uint32_t p = blk.beat0 >> 16, q, L = 9830u;   /* (0.15 of a beat each) */
        int32_t h = 0;
        q = p < L ? p : p >= 18350u && p < 18350u + L ? p - 18350u : L;
        if (q < L) {
            h = q < L / 8u ? (int32_t)(q * 32767u / (L / 8u))
                           : (int32_t)((((L - q) * 32767u / (L * 7u / 8u)) * ((L - q) * 32767u / (L * 7u / 8u))) >> 15);
            if (p >= 18350u)
                h = h * 3 / 5;
        }
        blk.heart = clamp(h, 0, 32767);
        blk.round = ((beat_count & 3u) << 30) + (blk.beat0 >> 2);
    }
}

/* HERBARIUM's sequence grows from what the player plays (events.c: the keys, USB, TRS, BLE; not echoes or peers) */
static void synth_seed(uint32_t note, uint32_t vel)
{
    herb_mem[herb_w] = (uint8_t)(note & 127u);
    herb_vel[herb_w] = (uint8_t)(vel & 127u);
    herb_w = (herb_w + 1u) & 3u;
    herb_n += herb_n < 4u;
}

static void synth_note_on(uint32_t note, uint32_t vel, uint32_t zones)
{
    uint32_t k, pick = NVOICE, oldest = 0xFFFFFFFFu;
    note &= 127u;
    if (!ext_beat_inc && !(sys.seq[0] >= 8u || sys.arp[0] != 0u)) {   /* (v0.5.2: the note gate starts the beat: the
                                                  * first note out of silence, no external clock, no player running) */
        for (k = 0; k < NVOICE && voice[k].stage == ST_OFF; k++)
            ;
        if (k == NVOICE)
            synth_beat = beat_count = 0;
    }
    slope_trig++;                                /* (the SLOPE's TRIGGER; FOLLOW's note) */
    slope_note = (uint8_t)note;
    synth_settle();
    for (k = 0; k < NVOICE; k++)                 /* the same note again: its voice (never two of one note) */
        if (voice[k].stage != ST_OFF && voice[k].note == note) {
            pick = k;
            break;
        }
    if (pick == NVOICE) {
        uint32_t busy = 0;
        for (k = 0; k < NVOICE; k++)
            busy += voice[k].stage != ST_OFF;
        if (busy < synth_limit())                /* (the CPU guard: no more voices than it allows) */
            for (k = 0; k < NVOICE; k++)
                if (voice[k].stage == ST_OFF) {
                    pick = k;
                    break;
                }
    }
    if (pick == NVOICE)                          /* all busy: the oldest */
        for (k = 0; k < NVOICE; k++)
            if (voice[k].stage != ST_OFF && voice[k].age < oldest) {
                oldest = voice[k].age;
                pick = k;
            }
    {
        voice_t *v = &voice[pick];
        uint32_t j;
        /* Also cover an active voice stolen for a new note: fade from its last
           emitted sample and restart the new note's envelope from silence. */
        v->xfade_from = v->last_out;
        v->xfade_left = 32u;
        v->env = 0;
        v->quick = 0;
        if (v->stage == ST_OFF) {                /* (a voice taken over keeps its phases: no click) */
            v->cph = 0;
            v->gate_g = 0;
            v->walk = 0;
            v->ph2 = 0;
            for (j = 0; j < HERB_RAYS; j++)
                v->ray[j] = 0;
            v->spacing = blk.herb_spacing;
            v->clk = v->rate = v->cnt = 0;
            v->level = 0;
            v->ya = v->yb = 0;
            v->bl_y = v->bl_c = v->bl_last = 0;
            v->qprev_ok = 0;
            v->rm_ok = 0;
            v->soft = 0;
            v->fold_x0 = v->fold_fb = v->fold_dc = 0;  /* each new note gets its own clean fold orbit */
            for (j = 0; j < BODY_AP; j++)
                v->apx[j] = v->apy[j] = 0;
            model_clear(v);
            v->model_id = blk.ch->osc;
            filter_clear(v);
        }
        model_strike(v);                         /* (the new models: the bloom opens, the string is struck) */
        for (j = 0; j < STR_MODES; j++)          /* (ROSETTA: every note strikes the string) */
            v->mdec[j] = 32767;
        v->pluck = 0xFFFFFFFFu;
        v->note = (uint8_t)note;
        v->vel = (uint8_t)(vel & 127u);
        v->zones = (uint8_t)(zones | ZONE_PITCH);
        v->inc = (uint32_t)((uint64_t)NOTE_INC[note] * (uint32_t)(4096 + synth_spot_dx) >> 12);   /* (v0.5.1: the dark
                                                  * spot's place across the page: a few cents, per preset) */
        v->lfo_ph = 0;
        v->rnd = 0x9E3779B9u ^ note * 2654435761u;
        voice_targets(v);
        for (j = 0; j < ND; j++)
            v->dim[j] = v->tgt[j];
        v->stage = ST_ATK;
        v->age = ++voice_clock;
    }
    sys.last_note = (uint8_t)note;
    sys.last_vel = (uint8_t)vel;
}

static void synth_note_off(uint32_t note)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].note == (note & 127u) && ST_HELD(voice[k].stage))
            voice[k].stage = ST_REL;
}

static void synth_all_off(void)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF)
            voice[k].stage = ST_REL;
}

static void fx_reset(void);                      /* (fx.c, below) */
static void ear_reset(void);                      /* (below: the EAR) */
static void rev_reset(void);                     /* (the second FX layer, fx.c) */
static void tables_init(void);
static void synth_kill(void)                     /* silence at once: shared by boot and tests */
{
    tables_init();
    uint32_t k;
    uint32_t j;
    for (k = 0; k < NVOICE; k++) {
        voice[k].stage = ST_OFF;
        voice[k].env = 0;
        /* Test reset must also clear the de-click history: otherwise a
           previous render leaks into the next seeded render and makes
           one-core/two-core comparisons depend on test order. */
        voice[k].last_out = 0;
        voice[k].xfade_from = 0;
        voice[k].xfade_left = 0;
        voice[k].ya = voice[k].yb = 0;
        voice[k].pluck = 0xFFFFFFFFu;
        for (j = 0; j < BODY_AP; j++)
            voice[k].apx[j] = voice[k].apy[j] = 0;
        model_clear(&voice[k]);
        voice[k].model_id = 0xFFu;             /* force a clean model state on the next note */
        filter_clear(&voice[k]);
    }
    filter_reset();
    for (j = 0; j < CTL; j++)
        xbus[j] = 0;
    xmod_clear();
    herb_n = herb_w = 0;                         /* (HERBARIUM's sequence: empty again) */
    for (j = 0; j < 4u; j++) {                   /* (the LFOs from the start: runs repeat) */
        lfo_ph[j] = 0;
        lfo_sh[j] = 0;
    }
    lfo_rnd = 0x51A5u;
    fx_reset();
    rev_reset();
    slope_v = 0; slope_up = 0; slope_trig = slope_seen = 0; slope_note = 60;   /* (the SLOPE: from rest) */
    slope_grid = 0; slope_gj = 0; lfo_base = 0;   /* (v0.5.2: the synced phases from rest) */
    ear_reset();                                 /* (v0.5.3: the EAR from rest) */
    beat_count = 0;
    synth_beat = 0;                              /* (v0.5.2: the beat from its start too: the LFOs read it) */
    synth_clock = 0;
}

static void synth_init(void)                     /* called after settings_boot, before ALNK0 starts */
{
    synth_kill();                                /* reset voices, filters, cross-mod buses and the selected FX */
}

#include "fx.c"                                  /* (the FX atlas: one hybrid on the voices' sum) */
#include "patches.c"                             /* (PRESETS: the 128 composed sounds) */

/* THE SUM IN FIVE STEPS (v0.5.3, the user, 14 Dec: "look at the DSP blocks and their order; choose a new clear
 * structure"): per voice BRON (model, soft, fold) and VORM (filter + ORGANISM, VCA, pan); on the sum (core 0) MATERIE
 * (COLLECTIVE, then the DRIVE: before the space, so a room's tail is not distorted with it), RUIMTE (FX, reverb), OOR
 * (BINAURAL: each ear its own pitch, after the space, which mixes the ears) and UIT (level, expression, the matrix's
 * LEVEL, the soft knee).
 *
 * MATERIE's DRIVE: the curve as before (v - 4/27 v^3 up to 1.5), at the level it had at the master (VCA LEVEL x MASTER),
 * and back to the sum's scale after it, so the FX see what they saw */
static void matter_drive(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t lv = (int32_t)(sys.vca[0] & 127u), drive = sys.vca[3] & 127u, md, k8 = 256 + drive * 6;
    uint32_t i, inv, c;
    if (!drive)
        return;
    md = sys.master_q12 * (lv <= 100 ? lv : 100 + (lv - 100) * 300 / 27) / 100;
    if (md <= 0)
        return;
    inv = (1u << 28) / (uint32_t)md;             /* (block rate: one division) */
    for (i = 0; i < n; i++)
        for (c = 0; c < 2u; c++) {
            int32_t *x = c ? &r[i] : &l[i], v = ((*x >> 1) * md) >> 12, sq, t3;
            v = clamp((v * k8) >> 8, -49151, 49151);
            sq = (v >> 1) * (v >> 1) >> 13;
            t3 = (sq >> 1) * (v >> 1) >> 13;
            v -= pr_div27(t3 * 4);
            *x = (int32_t)((int64_t)v * inv >> 15);
        }
}

/* OOR: BINAURAL (v0.5.3). Each channel through a Hilbert pair (two chains of four all-passes in z^-2, Olli
 * Niemitalo's coefficients: 90 degrees apart within a degree from ~20 Hz to ~22 kHz; the second chain a sample late);
 * then a frequency shift, the left down and the right up by half the BEAT, so the pitch stays where it was and the
 * ears differ by the BEAT. BEAT is the tempo x 1/8 .. 16 (at most 40 Hz: an octave down instead), its phase taken from
 * the beat (sync_pll), so the pulse sits on the tempo. FOCUS: only the part below ~250 Hz .. 4 kHz is shifted (a
 * binaural beat is heard on low carriers); the part above goes through the same chain unshifted (a one-pole split:
 * ~-20 dB of the low part stays unshifted); 127 ALL: everything shifted. Off: no work; on or
 * off fades over ~45 ms. Core 0, after the reverb */
static const int32_t EAR_C[2][4] = {             /* (a^2, Q30) */
    {514752760, 940832443, 1048613677, 1071056671},
    {173686865, 787083823, 1015061512, 1063647745}};
typedef struct { int32_t x1[2][4], x2[2][4], y1[2][4], y2[2][4], bd, li, lq; } ear_ch_t;
static ear_ch_t ear_ch[2];
static uint32_t ear_ph;
static int32_t ear_fade;                         /* Q15: 0 dry .. 32767 shifted */
static int32_t ear_chain(ear_ch_t *e, uint32_t k, int32_t x)
{
    uint32_t s;
    for (s = 0; s < 4u; s++) {
        int32_t y = (int32_t)(((int64_t)EAR_C[k][s] * (x + e->y2[k][s]) + (1 << 29)) >> 30) - e->x2[k][s];
        e->x2[k][s] = e->x1[k][s];
        e->x1[k][s] = x;
        e->y2[k][s] = e->y1[k][s];
        e->y1[k][s] = y;
        x = y;
    }
    return x;
}
static void ear_reset(void)
{
    uint32_t i;
    uint8_t *b = (uint8_t *)ear_ch;
    for (i = 0; i < sizeof ear_ch; i++)
        b[i] = 0;
    ear_ph = 0;
    ear_fade = 0;
}
static void ear_block(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t bt = sys.bin[0] & 127u, i, c, step = bt ? 1u + bt * 8u / 128u : 0u, inc = 0, lp;
    int32_t j = 0, want = step ? 32767 : 0;
    if (!step && !ear_fade)
        return;                                  /* (off: nothing to do) */
    if (step) {                                  /* BEAT = 2^(step - 4) beats a second-ish: a half of it per ear */
        uint32_t lim = 3894000u;                 /* (40 Hz) */
        j = 4 - (int32_t)step;                   /* (the half beat: a cycle of 2^(5 - step) beats) */
        j++;
        for (;;) {
            inc = j >= 0 ? blk.beat_inc >> (uint32_t)j : blk.beat_inc << (uint32_t)-j;
            if (inc * 2u <= lim || j >= 6)
                break;
            j++;                                 /* (over 40 Hz: an octave down) */
        }
    }
    lp = (sys.bin[1] & 127u) >= 127u ? 0u : 2300u + (uint32_t)(sys.bin[1] & 127u) * 200u;   /* (FOCUS: the one-pole's
                                                  * coefficient, Q16: ~250 Hz .. ~4 kHz; 127 ALL) */
    for (i = 0; i < n; i++) {
        int32_t cs, sn;
        ear_ph += inc;
        cs = sine_at(ear_ph + 0x40000000u);
        sn = sine_at(ear_ph);
        ear_fade += want > ear_fade ? (ear_fade + 16 > want ? want - ear_fade : 16) : want < ear_fade ? -(ear_fade - 16 < want ? ear_fade - want : 16) : 0;
        for (c = 0; c < 2u; c++) {
            ear_ch_t *e = &ear_ch[c];
            int32_t *x = c ? &r[i] : &l[i], a, q, sh;
            a = e->bd;                           /* (the first chain a sample late: in quadrature with the second;
                                                  * measured: the wrong side -42 dB at 300 Hz) */
            e->bd = ear_chain(e, 0, *x);
            q = ear_chain(e, 1, *x);
            if (lp) {
                e->li += (int32_t)(((int64_t)(a - e->li) * lp) >> 16);
                e->lq += (int32_t)(((int64_t)(q - e->lq) * lp) >> 16);
            } else {
                e->li = a;                       /* (FOCUS 127: ALL, the whole sound shifted) */
                e->lq = q;
            }
            sh = (int32_t)(((int64_t)e->li * cs + (c ? (int64_t)e->lq : -(int64_t)e->lq) * sn) >> 15);   /* (left down, right up) */
            sh += a - e->li;                     /* (the part above FOCUS: through the chain, not shifted) */
            *x += (int32_t)((int64_t)(sh - *x) * ear_fade >> 15);
        }
    }
    if (step)
        ear_ph = sync_pll(ear_ph - inc * n, inc * n, beat_shr(j));   /* (pulled to the beat once a block) */
}

static void synth_render(int32_t *out, uint32_t n)
{
    int32_t l[CTL], r[CTL];
    uint32_t k, i, busy = 0, own = 0, mask = 0, nv = 0;
    synth_settle();
    for (i = 0; i < n; i++)
        l[i] = r[i] = 0;
    xmod_prepare(n);                           /* clear this block's per-voice send field */
    {   /* the CPU guard lowered the voices: the oldest over the limit let go, quickly (a tail being let go by it
         * no longer counts; a held one or one in its own release does) */
        uint32_t busy = 0, lim = synth_limit();
        for (k = 0; k < NVOICE; k++)
            busy += voice[k].stage != ST_OFF && !(voice[k].stage == ST_REL && voice[k].quick);
        while (busy > lim) {
            uint32_t o = NVOICE, a = 0xFFFFFFFFu;
            for (k = 0; k < NVOICE; k++)
                if (voice[k].stage != ST_OFF && !(voice[k].stage == ST_REL && voice[k].quick) && voice[k].age < a) {
                    a = voice[k].age;
                    o = k;
                }
            if (o == NVOICE)
                break;
            voice[o].stage = ST_REL;
            voice[o].quick = 1;
            busy--;
        }
    }
    {   /* the split: core 0 the first k0 sounding voices, core 1 the rest (bit for bit the same sum either way) */
        uint32_t nsound = 0, k0;
        for (k = 0; k < NVOICE; k++)
            nsound += voice[k].stage != ST_OFF;
        k0 = C1_USE() ? cg_split(nsound, cg_voice, cg_post) : nsound;
        for (k = 0; k < NVOICE; k++)
            if (voice[k].stage != ST_OFF) {
                nv++;
                if (busy++ < k0)
                    own |= 1u << k;
                else
                    mask |= 1u << k;             /* core 1's */
            }
    }
    if (!C1_USE() || !mask || !C1_RUN(c1_voices, mask | n << 8)) {
        own |= mask;
        mask = 0;
    }
    c1_blocks += mask != 0;
    {
        uint32_t t0 = SYNTH_TICKS(), nown = 0;
        for (k = 0; k < NVOICE; k++)
            if (own >> k & 1u) {
                voice_render(&voice[k], n, l, r);
                nown++;
            }
#ifndef SYNTH_NO_CLOCK
        if (nown && n == CTL)                    /* (ticks per voice, from core 0's own) */
            cg_voice = cg_rise(cg_voice, (SYNTH_TICKS() - t0) / nown);
#else
        (void)t0;
#endif
    }
    if (mask) {
        if (C1_WAIT())                           /* it stopped answering (held from now on): its voices here */
            c1_voices(mask | n << 8);
        for (i = 0; i < n; i++) {
            l[i] += c1_l[i];
            r[i] += c1_r[i];
        }
    }
    cg_t_post = SYNTH_TICKS();
    for (i = 0; i < n; i++)                      /* (the voices' sum for the next block: CROSS FOLD) */
        xbus[i] = clamp((l[i] + r[i]) >> 2, -32767, 32767);
    xmod_advance();                              /* publish this block only after both cores have finished */
    filter_collective(l, r, n);                  /* (COLLECTIVE RESONANCE: the shared field, core 0) */
    matter_drive(l, r, n);                       /* MATERIE: the DRIVE, before the space (v0.5.3) */
    fx_block(l, r, n);                           /* RUIMTE: first layer, the FX atlas */
    rev_block(l, r, n);                           /* second layer: reverb over the complete FX return */
    ear_block(l, r, n);                          /* OOR: BINAURAL, each ear its own pitch (v0.5.3) */
    {
        int32_t lv = (int32_t)(sys.vca[0] & 127u), m;   /* VCA LEVEL: 100 is as it was; above it up to 4 x (v0.1.8) */
        m = sys.master_q12 * (lv <= 100 ? lv : 100 + (lv - 100) * 300 / 27) / 100;
        m = pr_div127((int32_t)(m * (int32_t)(sys.midi_expr & 127u)));   /* MIDI CC 11: expression, no note or gate side effects */
        m = pr_div127((int32_t)(m * clamp(127 + blk.mod[12], 0, 190)));  /* (the matrix's LEVEL destination) */
        for (i = 0; i < n; i++) {                /* UIT (8 voices: +6 dB over one, centred; then MASTER) */
            int32_t x[2], c;
            x[0] = ((l[i] >> 1) * m) >> 12;
            x[1] = ((r[i] >> 1) * m) >> 12;
            for (c = 0; c < 2; c++) {
                int32_t v = x[c];
                if (v > 24576 || v < -24576) {   /* (v0.3.9: a soft knee over 3/4, not the hard edge:
                                                  * y = k + t - t^2 / 32768, flat at full scale; v0.5.3: the DRIVE
                                                  * moved to MATERIE, before the space) */
                    int32_t t = (v < 0 ? -v : v) - 24576;
                    t = t > 16384 ? 16384 : t;
                    t = 24576 + t - (t * t >> 15);
                    v = v < 0 ? -t : t;
                }
                out[2u * i + (uint32_t)c] = clamp(v, -32767, 32767);
            }
        }
    }
    sys.voices = (uint8_t)nv;
    {
        uint32_t was = synth_beat;
        synth_clock += n;
        synth_beat += n * blk.beat_inc;          /* (the beat moves on) */
        beat_count += synth_beat < was;          /* (a beat passed: HERBARIUM's steps, BALNEA's meridian count them) */
    }
    lfo_advance(n);
    slope_advance(n);
#ifndef SYNTH_NO_CLOCK
    if (n == CTL) {                              /* core 0's work after the voices; then what fits */
        uint32_t fit;
        cg_post = cg_rise(cg_post, SYNTH_TICKS() - cg_t_post);
        fit = cg_fit(cg_voice, cg_post, C1_USE() != 0);
        if (fit < synth_fit) {                   /* (down at once) */
            synth_fit = (uint8_t)fit;
            cg_cool = 0;
        } else if (fit > synth_fit && ++cg_cool >= 700u) {   /* (up one, after ~0.5 s of room) */
            synth_fit++;
            cg_cool = 0;
        }
    }
#endif
}

/* the lookup tables made once at start (v0.3.5, the user's wish 12 Dec: lookup tables wherever they pay), in SRAM:
 * the SLOPE's step per knob value (two divisions a block), the filter's tan(pi f / fs) (a division per coefficient;
 * filter.c svf_tan). Made from the same formulas, so the values at the table's points are the ones computed before */
static void tables_init(void)                    /* (once: synth_kill, at boot and in the tests) */
{
    static uint8_t made;
    uint32_t k;
    if (made)
        return;
    made = 1;
    for (k = 0; k < 128u; k++)
        slope_tab[k] = (uint16_t)slope_step_calc(k, CTL);
    svf_tan_init();
}
