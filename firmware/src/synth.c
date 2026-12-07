/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL: the Morphic engine and the sound (the design documents' MORPHIC ENGINE and MUSICAL ENGINE).
 *
 * Five dimensions per note: PITCH (the note), TIMBRE (a two-operator phase-modulation voice: its index), MOTION
 * (vibrato, or a bounded random walk in CHAOS), RHYTHM (the note pulses at a division of the tempo) and SPACE (its
 * place in the stereo field). A note's value in each dimension is
 *
 *     value[j] = level[j] + coupling x SUM over i of CPL[i][j] x (value[i] - centre)
 *
 * with the levels from KNOB 1..4, PITCH's value the note itself, and CPL the character's coupling matrix (Morphic
 * Coupling: how pitch colours timbre, how timbre moves space, ...). The key's DNA (events.c) says which dimensions
 * the key drives; one it does not drive stays neutral.
 *
 * Modes (SELECT):
 *   MATRIX     a note's dimensions are fixed when it starts: predictable, the plain basis
 *   MORPH      sounding notes follow the knobs and glide to their new values
 *   ECOSYSTEM  MORPH, and the notes act on each other: a new note pulls the sounding ones' timbre towards its own and
 *              pushes them apart in space; the levels drift slowly by themselves (bounded, seeded: repeatable)
 * Characters (PRESETS): a set of levels, couplings, operator ratio, envelope, mode and key layout (CHARACTERS[]).
 *
 *   synth_note_on(note, vel, zones) / synth_note_off(note) / synth_all_off()   (audio ISR: events.c calls them)
 *   synth_render(out, n)                                                       (audio ISR: n <= CTL frames, Q15 L R)
 *
 * The second core (hal/fm1_cpu1.h): every other sounding voice is rendered on core 1 into its own buses while core 0
 * renders the rest; the block's shared values are settled before the split (blk), a voice's render touches only that
 * voice, so the sum is bit for bit one core's (tests/liminal_test.c). If core 1 never answered, or stopped (it is
 * then held for good), C1_RUN takes nothing and core 0 renders all. */

#ifndef C1_RUN                                   /* (host tests without a second core) */
#define C1_ON() 0
#define C1_RUN(fn, arg) 0
#define C1_WAIT() 0
#endif

/* the dimensions (the zones of the Morphic Keyboard); a key's DNA is a mask of them (events.c) */
enum { D_PITCH, D_TIMBRE, D_MOTION, D_RHYTHM, D_SPACE, ND };
enum { ZONE_PITCH = 1u << D_PITCH, ZONE_TIMBRE = 1u << D_TIMBRE, ZONE_MOTION = 1u << D_MOTION,
       ZONE_RHYTHM = 1u << D_RHYTHM, ZONE_SPACE = 1u << D_SPACE, ZONE_ALL = 31u };
enum { MODE_MATRIX, MODE_MORPH, MODE_ECO, NMODES };
static const char *const MODE_NAME[NMODES] = {"MATRIX", "MORPH", "ECOSYSTEM"};
enum { LAYOUT_ALL, LAYOUT_SPLIT };               /* which keys drive which dimensions (events.c key_dna) */

typedef struct {
    const char *name;
    uint8_t mode, layout, motion_chaos;
    uint8_t ratio_q4;                            /* the modulator's frequency, x 1/16 of the carrier's */
    uint8_t atk, rel;                            /* attack 0..127 (5 ms .. ~1.5 s), release 0..127 (~0.05 .. ~3 s) */
    uint8_t lvl[4];                              /* TIMBRE MOTION RHYTHM SPACE at load */
    int8_t cpl[ND][ND];                          /* from dimension i (row) to j (column), -64..64 */
    uint8_t osc;                                 /* the oscillator model (OSC_*): a folio of the codex, 0 = PM */
} character_t;

/* The oscillator models, one per section of the manuscript (VOYNICH CODEX). The five dimensions keep their roles:
 * TIMBRE shapes the model, MOTION moves it, RHYTHM gates it, SPACE places it.
 *   OSC_PM        the two-operator phase modulation (the basis)
 *   OSC_HERBARIUM the botanical pages: a generative spectral oscillator. Six rays (partials) at f x (1 + k S), k = 0..5;
 *                 the ray spacing S and the brightness come from a sequence of four steps, grown from the last four
 *                 notes played and stepping in eighths of the tempo: a step's interval over the lowest of the four
 *                 sets S (unison 1: the harmonic series, octave 2: odd rays only, a fifth 1.5: a shimmer between),
 *                 its velocity the accent; each bar the order grows into the next form (forward, branching,
 *                 backward, spiral). TIMBRE how far the rays reach (their tilt); loudness kept even
 *   OSC_ASTRA     the astronomical pages: two planets (modulators at 1:1 and 3:2) on orbits in golden ratio, so
 *                 their brightness aligns, parts and realigns; TIMBRE their reach, MOTION the orbits' speed
 *   OSC_ROSETTA   the cosmological rosettes (the mathematical pages): a polygon traced round its circle, 12 corners
 *                 (almost a sine) to 3 (a triangle), between whole numbers a blend; MOTION turns the figure
 *   OSC_BALNEA    the bathing / anatomical pages: a rich source through two connected pools (resonant band-passes,
 *                 the second fed by the first), vowel-like; TIMBRE moves through U O A E I, MOTION ripples them */
enum { OSC_PM, OSC_HERBARIUM, OSC_ASTRA, OSC_ROSETTA, OSC_BALNEA, NOSC };
#define SPECIES_VERSION 1u                       /* (the table's version: a saved state names it) */

/*                  P   T   M   R   S */
static const character_t CHARACTERS[] = {
    {"BASIS", MODE_MATRIX, LAYOUT_ALL, 0, 16, 0, 20, {0, 0, 0, 64},
     {{0}}},
    {"MATRIX", MODE_MATRIX, LAYOUT_SPLIT, 0, 32, 0, 30, {60, 50, 60, 64},
     {{0, 0, 0, 0, 40}, {0}, {0}, {0}, {0}}},
    {"ORGANISM", MODE_MORPH, LAYOUT_ALL, 0, 32, 20, 60, {50, 40, 0, 64},
     {{0, 24, 0, 0, 16}, {0, 0, 20, 0, 0}, {0, 12, 0, 0, 0}, {0}, {0}}},
    {"PULSE", MODE_MATRIX, LAYOUT_ALL, 0, 16, 0, 25, {30, 10, 70, 64},
     {{0, 0, 0, 30, 20}, {0}, {0}, {0, 20, 0, 0, 0}, {0}}},
    {"DREAM", MODE_MORPH, LAYOUT_ALL, 0, 24, 70, 110, {25, 20, 0, 64},
     {{0, 0, 0, 0, 48}, {0}, {0}, {0}, {0, -16, 10, 0, 0}}},
    {"CHAOS", MODE_ECO, LAYOUT_ALL, 1, 56, 5, 70, {70, 60, 40, 64},
     {{0, 20, -16, 24, 30}, {0, 0, 24, -20, 0}, {0, 16, 0, 0, -24}, {0, -12, 0, 0, 16}, {0, 0, 12, 0, 0}}},
    {"RESONANCE", MODE_ECO, LAYOUT_ALL, 0, 16, 10, 90, {40, 15, 0, 64},
     {{0, -20, 0, 0, 24}, {0, 0, 10, 0, 0}, {0}, {0}, {0}}},
    /* the folios of the codex (VOYNICH CODEX): each its own oscillator model (OSC_*) */
    /* HERBARIUM: the plants. Leaves unfold on a stem; higher notes lusher, timbre sets the wind going */
    {"HERBARIUM", MODE_MORPH, LAYOUT_ALL, 0, 16, 30, 90, {70, 30, 0, 64},
     {{0, 16, 0, 0, 30}, {0, 0, 12, 0, 0}, {0}, {0}, {0}}, OSC_HERBARIUM},
    /* ASTRA: the star and zodiac pages. Two planets on golden-ratio orbits; brighter planets wander further */
    {"ASTRA", MODE_MORPH, LAYOUT_ALL, 0, 16, 20, 100, {80, 40, 0, 64},
     {{0, 0, 0, 0, 24}, {0, 0, 0, 0, 20}, {0, 10, 0, 0, 0}, {0}, {0}}, OSC_ASTRA},
    /* ROSETTA: the rosettes, circles and figures. Polygons, exact (MATRIX); higher notes rounder (fewer corners up
     * high: less fold-back) */
    {"ROSETTA", MODE_MATRIX, LAYOUT_ALL, 0, 16, 4, 60, {45, 20, 0, 64},
     {{0, -24, 0, 0, 20}, {0}, {0}, {0}, {0}}, OSC_ROSETTA},
    /* BALNEA: the bathing figures in connected pools. Vowel-like pools, bodies that act on each other (ECOSYSTEM);
     * where a sound sits colours its vowel */
    {"BALNEA", MODE_ECO, LAYOUT_ALL, 0, 16, 40, 100, {50, 35, 0, 64},
     {{0, 0, 0, 0, 24}, {0}, {0, 12, 0, 0, 0}, {0}, {0, 16, 0, 0, 0}}, OSC_BALNEA},
};
#define CHAR_BOOT 7u                             /* what plays when nothing is saved: the first folio, HERBARIUM */
#define NCHAR (sizeof CHARACTERS / sizeof CHARACTERS[0])

/* phase increments per MIDI note at the I2S clock (~44,117.6 Hz): 2^32 x f / fs */
static const uint32_t NOTE_INC[128] = {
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
static const int16_t SINE[257] = {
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


enum { ST_OFF, ST_ATK, ST_SUS, ST_REL };
#define ENV_ONE (1 << 24)
#define ENV_FLOOR (1 << 10)                      /* below this the voice is off (~-84 dB) */
#define LFO_INC 15580000u                        /* the vibrato: ~5 Hz, per block of CTL frames */
#define GATE_PER_BPM 1623u                       /* 2^32 / (60 x 44,117.6): a step a beat at 1 BPM, per sample */
static const uint8_t RHYTHM_STEPS[6] = {1, 2, 3, 4, 6, 8};   /* 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */

#define HERB_RAYS 6u
typedef struct {
    uint8_t stage, note, vel, zones;
    uint32_t cph, mph, inc;                      /* the carrier's and modulator's phases; the note's increment */
    int32_t env;                                 /* 0 .. ENV_ONE */
    uint32_t age;                                /* when it started (the oldest is stolen) */
    int16_t dim[ND];                             /* its value per dimension now (0..127; PITCH: the note) */
    int16_t tgt[ND];                             /* where they go (MORPH, ECOSYSTEM: glide there) */
    int16_t nudge[ND];                           /* ECOSYSTEM: what the other notes did to it */
    uint32_t lfo_ph, rnd, glide;                 /* glide: the increment FLUX glides to */
    int32_t walk;                                /* CHAOS: its random walk, Q15 */
    int32_t gate_g;                              /* RHYTHM: the gate's gain, Q15 */
    /* the folios' oscillators (reset when a voice starts from silence; grow at every note on) */
    uint32_t ph2;                                /* ASTRA's second planet */
    uint32_t orb1, orb2;                         /* ASTRA's two orbits; ROSETTA's turn (orb1) */
    uint32_t ray[HERB_RAYS];                     /* HERBARIUM's rays (ray 0: the note, at cph's place) */
    int32_t spacing;                             /* HERBARIUM: the ray spacing now, Q12, gliding to the step's */
    int32_t p1l, p1b, p2l, p2b;                  /* BALNEA's two pools (state-variable filters: low, band) */
} voice_t;
static voice_t voice[NVOICE];
static uint32_t voice_clock;
static uint32_t c1_blocks;                       /* blocks in which core 1 rendered voices (the screen shows it) */

/* the block's shared values, settled on core 0 before the split; both cores only read them */
static struct {
    const character_t *ch;
    uint8_t mode, coupling;
    int16_t lvl[ND];                             /* the levels (+ ECOSYSTEM's drift), index by dimension */
    uint32_t beat0, beat_inc;                    /* the shared beat (RHYTHM's grid) at the block's start, per sample */
    int32_t atk_step, rel_shift;
    int32_t herb_spacing, herb_accent;           /* HERBARIUM: the sequence's step now: spacing Q12, accent Q15 */
} blk;
static uint32_t synth_beat;                      /* the beat's phase (2^32 a beat); every node's RHYTHM on one grid */
static int32_t beat_nudge;                       /* COLLECTIVE: the phase correction being taken in (audio side) */
static volatile int32_t beat_req;                /* (main loop -> audio: a new correction, beat_req_n counts them) */
static volatile uint32_t beat_req_n;
static uint32_t beat_req_seen;
static uint8_t synth_max = NVOICE;               /* the CPU guard (audio.c): voices allowed now, 4..NVOICE */
static int32_t eco_drift[ND];                    /* ECOSYSTEM: the levels' own slow wander, -24..24 */
static uint32_t eco_rnd = 0x1234567u, eco_t;
/* HERBARIUM's sequence: the last four notes played (oldest first from herb_w), the beats counted for its steps */
static uint8_t herb_mem[4], herb_vel[4], herb_n, herb_w;
static uint32_t herb_beats;
/* the ray spacing per interval over the lowest note, 0..24 semitones: 2^(x/12), Q12 */
static const uint16_t HERB_SPACING[25] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192,
                                          8679, 9195, 9742, 10321, 10935, 11585, 12274, 13004, 13777, 14596, 15464, 16384};
/* the four forms the sequence grows through, one per round of four steps: forward, branching, backward, spiral */
static const uint8_t HERB_FORM[4][4] = {{0, 1, 2, 3}, {0, 2, 1, 3}, {3, 2, 1, 0}, {0, 3, 1, 2}};

/* the step sounding now (core 0, in synth_settle): its spacing and accent into blk */
static void herb_step(void)
{
    uint32_t eighths = herb_beats * 2u + (synth_beat >> 31), i, slot, root = 127;
    if (!herb_n) {                               /* nothing played yet: the harmonic series, full */
        blk.herb_spacing = 4096;
        blk.herb_accent = 32767;
        return;
    }
    for (i = 0; i < herb_n; i++)
        root = herb_mem[i] < root ? herb_mem[i] : root;
    slot = HERB_FORM[(eighths >> 2) & 3u][eighths & 3u] % herb_n;
    slot = (herb_w + 4u - herb_n + slot) & 3u;   /* (the oldest of the notes held first) */
    blk.herb_spacing = HERB_SPACING[clamp((int32_t)herb_mem[slot] - (int32_t)root, 0, 24)];
    blk.herb_accent = 16384 + herb_vel[slot] * 16383 / 127;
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
        dev[j] = base[j] - 64;
    }
    v->tgt[D_PITCH] = v->note;
    for (j = 1; j < ND; j++) {
        int32_t x = base[j], c = 0;
        for (i = 0; i < ND; i++)
            if (i != j)
                c += blk.ch->cpl[i][j] * dev[i];
        x += c * blk.coupling / (64 * 127);
        x += v->nudge[j];
        if (!(v->zones >> j & 1u))               /* a dimension the key does not drive: neutral */
            x = j == D_SPACE ? 64 : 0;
        if (j == D_RHYTHM && (v->zones & 0x80u) && x < 48)   /* (TOTEM's rhythm cell: it pulses anyway) */
            x = 48;
        v->tgt[j] = (int16_t)clamp(x, 0, 127);
    }
}

/* once a block, the voice's own state from its dimensions (on the core that renders it) */
static void voice_block(voice_t *v, uint32_t *cinc, uint32_t *minc, int32_t *idx, int32_t *pan, uint32_t *steps)
{
    int32_t j, m, dev;
    if (blk.mode != MODE_MATRIX) {
        voice_targets(v);
        for (j = 1; j < ND; j++) {               /* glide: a quarter of the way a block (~3 ms), at least a step */
            int32_t d = v->tgt[j] - v->dim[j];
            v->dim[j] += (int16_t)((d + (d > 0 ? 3 : d < 0 ? -3 : 0)) / 4);
        }
    }
    v->lfo_ph += LFO_INC;
    if (blk.ch->motion_chaos) {                  /* CHAOS: a leaky random walk instead of the sine */
        v->walk += (int32_t)(lcg(&v->rnd) >> 20) - 2048;
        v->walk -= v->walk >> 5;
        m = clamp(v->walk * 8, -32767, 32767);
    } else
        m = sine_at(v->lfo_ph);
    dev = ((m * v->dim[D_MOTION]) / 127 * 947) >> 15;   /* MOTION 127: +- 0.5 semitone (0.0289 x 32768 = 947) */
    *cinc = v->inc + (uint32_t)(((int64_t)v->inc * dev) >> 15);
    *minc = (uint32_t)(((uint64_t)*cinc * blk.ch->ratio_q4) >> 4);
    *idx = v->dim[D_TIMBRE] * 258;               /* 0..32766: up to pi radians */
    *pan = v->dim[D_SPACE] * 258;
    *steps = v->dim[D_RHYTHM] ? RHYTHM_STEPS[(v->dim[D_RHYTHM] - 1) * 6 / 127] : 0u;
    if (v->glide != v->inc) {                    /* FLUX: the pitch glides (~25 ms) to the new note */
        int32_t d = (int32_t)(v->glide - v->inc);
        v->inc += d / 6 ? (uint32_t)(d / 6) : (uint32_t)d;
    }
}

/* ---- the folios' oscillators: a block's settings (osc_setup), then one sample (osc_sample) ---- */
#define ORBIT_MIN 467000u                        /* ASTRA: an orbit per block at MOTION 0 (~0.15 Hz) .. */
#define ORBIT_PER 48000u                         /* .. + this x MOTION (127: ~2 Hz) */
#define POOL_Q_SHIFT 2                           /* BALNEA: the pools' damping, 1/4 (Q ~4) */
#define POOL_MAX (1 << 20)                       /* (their state bounded: no run-away whatever comes in) */
/* BALNEA: the two pools' tuning per vowel, U O A E I (F1, F2 ~ 300/870 .. 300/2300 Hz): 2 sin(pi f / fs), Q15 */
static const int16_t POOL_F[5][2] = {{1400, 4058}, {2333, 4663}, {3498, 5686}, {2240, 8840}, {1400, 10686}};

typedef struct {
    uint32_t inc2;                               /* ASTRA's second planet */
    uint32_t rinc[HERB_RAYS];                    /* HERBARIUM: each ray's increment */
    int32_t ramp[HERB_RAYS];                     /* HERBARIUM: each ray's level, Q15 after the loudness norm */
    int32_t i1, i2;                              /* ASTRA: each planet's reach now, Q15 */
    uint32_t n0, step0, step1;                   /* ROSETTA: corners (n0 and n0 + 1), the angle between corners */
    int32_t nf;                                  /* ROSETTA: the blend towards n0 + 1, 0..255 */
    int32_t f1, f2;                              /* BALNEA: the pools' tuning, Q15 */
} osc_t;

static void osc_setup(voice_t *v, osc_t *o, uint32_t cinc)
{
    int32_t tim = v->dim[D_TIMBRE], mot = v->dim[D_MOTION];
    switch (blk.ch->osc) {
    case OSC_HERBARIUM: {
        int32_t k, sum = 0, lv = 32767, tilt = 8192 + tim * 21000 / 127;   /* a ray's level x tilt per step out */
        tilt = tilt * blk.herb_accent >> 15;
        v->spacing += (blk.herb_spacing - v->spacing) / 8;   /* (glides to the step's spacing in ~6 ms) */
        for (k = 0; k < (int32_t)HERB_RAYS; k++) {
            uint64_t inc = cinc + (((uint64_t)cinc * (uint32_t)k * (uint32_t)v->spacing) >> 12);
            o->rinc[k] = (uint32_t)inc;
            o->ramp[k] = inc < 0x7FFFFFFFu ? lv : 0;   /* (a ray above half the sample rate stays dark: no fold-back) */
            sum += o->ramp[k];
            lv = lv * tilt >> 15;
        }
        for (k = 0; k < (int32_t)HERB_RAYS; k++)  /* (even loudness however far the rays reach) */
            o->ramp[k] = (int32_t)((int64_t)o->ramp[k] * 32767 / sum);
        break;
    }
    case OSC_ASTRA: {
        uint32_t rate = ORBIT_MIN + (uint32_t)mot * ORBIT_PER;
        int32_t reach = tim * 258;               /* 0..32766, each planet up to pi (both together 2 pi) */
        v->orb1 += rate;
        v->orb2 += rate + (rate * 158u >> 8);    /* the second orbit 1.618 times as fast */
        o->inc2 = cinc + (cinc >> 1);            /* the second planet at 3:2 */
        o->i1 = reach * ((sine_at(v->orb1) + 32767) >> 1) >> 15;
        o->i2 = reach * ((sine_at(v->orb2) + 32767) >> 1) >> 15;
        break;
    }
    case OSC_ROSETTA: {
        int32_t nq = (12 << 8) - tim * 9 * 256 / 127;   /* corners x 256: 12 at TIMBRE 0 .. 3 at 127 */
        o->n0 = (uint32_t)(nq >> 8);             /* n0 corners blended with n0 + 1 by the fraction */
        o->nf = nq & 255;
        o->step0 = 0xFFFFFFFFu / o->n0;
        o->step1 = 0xFFFFFFFFu / (o->n0 + 1u);
        v->orb1 += (uint32_t)mot * 12000u;       /* the figure turns (MOTION 127: ~0.4 turns a second) */
        break;
    }
    case OSC_BALNEA: {
        int32_t pos = tim * 4 * 256 / 127, k = pos >> 8, f = pos & 255, m;
        if (k >= 4) {
            k = 3;
            f = 256;
        }
        o->f1 = POOL_F[k][0] + ((POOL_F[k + 1][0] - POOL_F[k][0]) * f >> 8);
        o->f2 = POOL_F[k][1] + ((POOL_F[k + 1][1] - POOL_F[k][1]) * f >> 8);
        m = sine_at(v->lfo_ph * 3u + 0x40000000u) * mot / 127;   /* the ripple: up to +-15 % */
        o->f1 += (int32_t)(((int64_t)o->f1 * m * 4915) >> 30);
        o->f2 -= (int32_t)(((int64_t)o->f2 * m * 4915) >> 30);
        break;
    }
    default:
        break;
    }
}

/* one polygon's height at phase ph: the corners on the circle (turned by rot), straight lines between them */
static inline int32_t rosette_at(uint32_t ph, uint32_t n, uint32_t step, uint32_t rot)
{
    uint64_t s = (uint64_t)ph * n;
    uint32_t k = (uint32_t)(s >> 32), fr = (uint32_t)s >> 17, a = k * step + rot;
    int32_t y0 = sine_at(a), y1 = sine_at(k + 1u >= n ? rot : a + step);
    return y0 + (((y1 - y0) * (int32_t)fr) >> 15);
}

static inline int32_t pool_clamp(int32_t x) { return clamp(x, -POOL_MAX, POOL_MAX); }
static inline int32_t pool_mul(int32_t f, int32_t x) { return (int32_t)(((int64_t)f * x) >> 15); }

/* the folio's sample (Q15), and its phases moved on */
static inline int32_t osc_sample(voice_t *v, const osc_t *o, uint32_t cinc, uint32_t minc, int32_t idx)
{
    int32_t c;
    switch (blk.ch->osc) {
    case OSC_HERBARIUM: {
        uint32_t k;
        c = 0;
        for (k = 0; k < HERB_RAYS; k++) {
            c += sine_at(v->ray[k]) * o->ramp[k] >> 15;
            v->ray[k] += o->rinc[k];
        }
        return c;
    }
    case OSC_ASTRA: {
        int32_t t = ((sine_at(v->mph) * o->i1) >> 1) + ((sine_at(v->ph2) * o->i2) >> 1);
        c = sine_at(v->cph + ((uint32_t)t << 2));
        v->cph += cinc;
        v->mph += minc;
        v->ph2 += o->inc2;
        return c;
    }
    case OSC_ROSETTA:
        c = rosette_at(v->cph, o->n0, o->step0, v->orb1);
        if (o->nf)
            c += ((rosette_at(v->cph, o->n0 + 1u, o->step1, v->orb1) - c) * o->nf) >> 8;
        v->cph += cinc;
        return c;
    case OSC_BALNEA: {
        int32_t src = sine_at(v->cph + ((uint32_t)(sine_at(v->mph) * 22000) << 1)), h, in2;   /* a rich, reedy source */
        v->cph += cinc;
        v->mph += cinc;
        v->p1l = pool_clamp(v->p1l + pool_mul(o->f1, v->p1b));             /* the first pool */
        h = src - v->p1l - (v->p1b >> POOL_Q_SHIFT);
        v->p1b = pool_clamp(v->p1b + pool_mul(o->f1, h));
        in2 = src + (v->p1b >> 2);                                         /* the source and a channel from the first */
        v->p2l = pool_clamp(v->p2l + pool_mul(o->f2, v->p2b));
        h = in2 - v->p2l - (v->p2b >> POOL_Q_SHIFT);
        v->p2b = pool_clamp(v->p2b + pool_mul(o->f2, h));
        return clamp((v->p1b + v->p2b) >> 2, -32767, 32767);
    }
    default: {                                   /* OSC_PM */
        int32_t mo = sine_at(v->mph);
        c = sine_at(v->cph + ((uint32_t)(mo * idx) << 1));
        v->mph += minc;
        v->cph += cinc;
        return c;
    }
    }
}

/* one voice, n frames, added into the buses l, r (Q15 x velocity / 128) */
static void voice_render(voice_t *v, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t i, cinc, minc, steps, bph = blk.beat0;
    int32_t idx, pan, g = v->vel + 1;
    osc_t o;
    voice_block(v, &cinc, &minc, &idx, &pan, &steps);
    osc_setup(v, &o, cinc);
    for (i = 0; i < n; i++) {
        int32_t c, a, gt;
        if (v->stage == ST_ATK) {
            v->env += blk.atk_step;
            if (v->env >= ENV_ONE) {
                v->env = ENV_ONE;
                v->stage = ST_SUS;
            }
        } else if (v->stage == ST_REL) {
            v->env -= (v->env >> blk.rel_shift) + 1;
            if (v->env < ENV_FLOOR) {
                v->env = 0;
                v->stage = ST_OFF;
                break;
            }
        }
        c = osc_sample(v, &o, cinc, minc, idx);
        gt = 32767;
        bph += blk.beat_inc;
        if (steps)                               /* RHYTHM: on for the first half of each step of the shared beat */
            gt = bph * steps < 0x80000000u ? 32767 : 0;
        v->gate_g += (gt - v->gate_g) >> 5;
        a = ((((c * (v->env >> 9)) >> 15) * g) >> 7) * v->gate_g >> 15;
        l[i] += (a * (32767 - pan)) >> 15;
        r[i] += (a * pan) >> 15;
    }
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

/* the block's shared values from the knobs (core 0, before the split); also at a note on */
static void synth_settle(void)
{
    uint32_t j, ch = sys.character < NCHAR ? sys.character : 0u, rel;
    blk.ch = &CHARACTERS[ch];
    blk.mode = sys.mode < NMODES ? sys.mode : MODE_MATRIX;
    blk.coupling = sys.coupling & 127u;
    blk.lvl[D_PITCH] = 64;
    for (j = 1; j < ND; j++)
        blk.lvl[j] = (int16_t)clamp((int32_t)(sys.lvl[j - 1] & 127u) + (blk.mode == MODE_ECO ? eco_drift[j] : 0), 0, 127);
    blk.beat_inc = (uint32_t)clamp(sys.bpm, 40, 240) * GATE_PER_BPM;
    blk.beat0 = synth_beat;
    blk.atk_step = ENV_ONE / (220 + blk.ch->atk * blk.ch->atk * 4);   /* ~5 ms .. ~1.5 s */
    rel = blk.ch->rel;
    blk.rel_shift = 10 + (int32_t)(rel * 6u / 127u);   /* time constant ~23 ms .. ~1.5 s */
    herb_step();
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
        if (busy < synth_max)                    /* (the CPU guard: no more voices than it allows) */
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
        if (v->stage == ST_OFF) {                /* (a voice taken over keeps its phases: no click) */
            v->cph = v->mph = 0;
            v->gate_g = 0;
            v->walk = 0;
            v->ph2 = 0;
            for (j = 0; j < HERB_RAYS; j++)
                v->ray[j] = 0;
            v->spacing = blk.herb_spacing;
            v->orb1 = 0;
            v->orb2 = 0x40000000u;               /* (ASTRA: the planets start a quarter orbit apart) */
            v->p1l = v->p1b = v->p2l = v->p2b = 0;
        }
        v->note = (uint8_t)note;
        v->vel = (uint8_t)(vel & 127u);
        v->zones = (uint8_t)(zones | ZONE_PITCH);
        v->inc = v->glide = NOTE_INC[note];
        v->lfo_ph = 0;
        v->rnd = 0x9E3779B9u ^ note * 2654435761u;
        for (j = 0; j < ND; j++)
            v->nudge[j] = 0;
        voice_targets(v);
        for (j = 0; j < ND; j++)
            v->dim[j] = v->tgt[j];
        v->stage = ST_ATK;
        v->age = ++voice_clock;
        if (blk.mode == MODE_ECO)                /* the others hear it: timbre a third of the way to its own, and
                                                  * pushed away from it in space */
            for (k = 0; k < NVOICE; k++) {
                voice_t *o = &voice[k];
                int32_t d;
                if (o == v || o->stage == ST_OFF)
                    continue;
                o->nudge[D_TIMBRE] = (int16_t)clamp(o->nudge[D_TIMBRE] + (v->dim[D_TIMBRE] - o->dim[D_TIMBRE]) / 3, -48, 48);
                d = o->dim[D_SPACE] - v->dim[D_SPACE];
                o->nudge[D_SPACE] = (int16_t)clamp(o->nudge[D_SPACE] + (d >= 0 ? 12 : -12), -48, 48);
            }
    }
    sys.last_note = (uint8_t)note;
    sys.last_vel = (uint8_t)vel;
}

/* FLUX: the voice playing `from` glides to `to` (no new attack); 0 = none was playing it */
static int synth_glide(uint32_t from, uint32_t to)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].note == (from & 127u) && (voice[k].stage == ST_ATK || voice[k].stage == ST_SUS)) {
            voice[k].note = (uint8_t)(to & 127u);
            voice[k].glide = NOTE_INC[to & 127u];
            voice_targets(&voice[k]);            /* (its dimensions follow the new pitch) */
            sys.last_note = (uint8_t)(to & 127u);
            return 1;
        }
    return 0;
}

static void synth_note_off(uint32_t note)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].note == (note & 127u) && (voice[k].stage == ST_ATK || voice[k].stage == ST_SUS))
            voice[k].stage = ST_REL;
}

static void synth_all_off(void)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF)
            voice[k].stage = ST_REL;
}

static void synth_kill(void)                     /* (tests) silence at once */
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++) {
        voice[k].stage = ST_OFF;
        voice[k].env = 0;
        voice[k].p1l = voice[k].p1b = voice[k].p2l = voice[k].p2b = 0;
    }
    herb_n = herb_w = 0;                         /* (HERBARIUM's sequence: empty again) */
    herb_beats = 0;
}

static void synth_render(int32_t *out, uint32_t n)
{
    int32_t l[CTL], r[CTL];
    uint32_t k, i, busy = 0, own = 0, mask = 0, nv = 0;
    synth_settle();
    if (blk.mode == MODE_ECO) {                  /* the levels wander by themselves, slowly, within +-24 */
        if (++eco_t >= 64u) {                    /* (~46 ms) */
            eco_t = 0;
            for (k = 1; k < ND; k++) {
                eco_drift[k] += (int32_t)(lcg(&eco_rnd) >> 30) - 1;   /* -1, 0, +1, +2 .. then pulled back */
                eco_drift[k] -= eco_drift[k] / 16 + (eco_drift[k] > 0);
                eco_drift[k] = clamp(eco_drift[k], -24, 24);
            }
        }
    }
    for (i = 0; i < n; i++)
        l[i] = r[i] = 0;
    {   /* the CPU guard lowered the voices: the oldest over the limit let go, quickly */
        uint32_t busy = 0;
        for (k = 0; k < NVOICE; k++)
            busy += voice[k].stage == ST_ATK || voice[k].stage == ST_SUS;
        while (busy > synth_max) {
            uint32_t o = NVOICE, a = 0xFFFFFFFFu;
            for (k = 0; k < NVOICE; k++)
                if ((voice[k].stage == ST_ATK || voice[k].stage == ST_SUS) && voice[k].age < a) {
                    a = voice[k].age;
                    o = k;
                }
            voice[o].stage = ST_REL;
            busy--;
        }
    }
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF) {
            nv++;
            if (busy++ & 1u)
                mask |= 1u << k;                 /* every other sounding voice: core 1's */
            else
                own |= 1u << k;
        }
    if (!C1_ON() || !mask || !C1_RUN(c1_voices, mask | n << 8)) {
        own |= mask;
        mask = 0;
    }
    c1_blocks += mask != 0;
    for (k = 0; k < NVOICE; k++)
        if (own >> k & 1u)
            voice_render(&voice[k], n, l, r);
    if (mask) {
        if (C1_WAIT())                           /* it stopped answering (held from now on): its voices here */
            c1_voices(mask | n << 8);
        for (i = 0; i < n; i++) {
            l[i] += c1_l[i];
            r[i] += c1_r[i];
        }
    }
    {
        int32_t m = sys.master_q12;
        for (i = 0; i < n; i++) {                /* (8 voices: +6 dB over one, centred; then MASTER) */
            out[2u * i] = clamp(((l[i] >> 1) * m) >> 12, -32767, 32767);
            out[2u * i + 1u] = clamp(((r[i] >> 1) * m) >> 12, -32767, 32767);
        }
    }
    sys.voices = (uint8_t)nv;
    {
        uint32_t was = synth_beat;
        synth_beat += n * blk.beat_inc;
        herb_beats += synth_beat < was;          /* (a beat passed: HERBARIUM's steps count them) */
    }              /* (the beat moves on; COLLECTIVE pulls it in step, an eighth a block) */
    if (beat_req_n != beat_req_seen) {
        beat_req_seen = beat_req_n;
        beat_nudge = beat_req;
    }
    if (beat_nudge) {
        int32_t lim = (int32_t)(n * blk.beat_inc / 8u), d = clamp(beat_nudge, -lim, lim);
        uint32_t was = synth_beat;
        synth_beat += (uint32_t)d;
        herb_beats += d > 0 && synth_beat < was;
        herb_beats -= d < 0 && synth_beat > was;
        beat_nudge -= d;
    }
}
