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
enum { OSC_PM, OSC_HERBARIUM, OSC_ASTRA, OSC_ROSETTA, OSC_BALNEA, NOSC };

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
    /* ASTRA: the star pages. Entropy to harmony through dividers in series; ENTROPY and DRIFT on KNOB 1 and 2 */
    {"ASTRA", MODE_MORPH, LAYOUT_ALL, 0, 16, 10, 90, {64, 30, 0, 64},
     {{0, 0, 0, 0, 24}}, OSC_ASTRA},
    /* ROSETTA: the rosettes. A mathematical string of 24 modes, struck at k/24 and its mirror; MORPH (the knobs act
     * on the sounding string), no couplings; POSITION 1/5 of the way (5/24), no mirror */
    {"ROSETTA", MODE_MORPH, LAYOUT_ALL, 0, 16, 0, 70, {23, 64, 0, 64},
     {{0}}, OSC_ROSETTA},
    /* BALNEA: the body. A bloodstream with a heart on the tempo; the knobs are SIZE THICK MERIDIAN TENSION, glided
     * (MORPH), no couplings: each knob the body itself */
    {"BALNEA", MODE_MORPH, LAYOUT_ALL, 0, 16, 30, 90, {64, 64, 40, 50},
     {{0}}, OSC_BALNEA},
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
#define STR_MODES 24u                            /* ROSETTA: the string's modes */
#define BODY_AP 4u                               /* BALNEA: all-pass stages */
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
    uint32_t ph2;                                /* BALNEA's second oscillator */
    int32_t mdec[STR_MODES];                     /* ROSETTA: each mode's decay since the strike, Q15 */
    uint32_t pluck;                              /* ROSETTA: the grid step it was last struck on (PLUCK) */
    uint32_t clk, rate, cnt;                     /* ASTRA: the jittered clock, its rate till the next tick, the count */
    int32_t level;                               /* ASTRA: the staircase's level now, Q15 */
    uint32_t ray[HERB_RAYS];                     /* HERBARIUM's rays (ray 0: the note, at cph's place) */
    int32_t spacing;                             /* HERBARIUM: the ray spacing now, Q12, gliding to the step's */
    int32_t ya, yb;                              /* BALNEA: the two oscillators' last outputs (cross-modulation) */
    int32_t apx[BODY_AP], apy[BODY_AP];          /* BALNEA: the all-passes' last in and out */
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
    int32_t heart;                               /* BALNEA: the heart now (lub-dub on the beat), 0..32767 */
    uint32_t round;                              /* BALNEA: the meridian's round (a turn every four beats) */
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
static uint32_t beat_count;                      /* beats since the start (HERBARIUM's steps, BALNEA's meridian) */
/* the ray spacing per interval over the lowest note, 0..24 semitones: 2^(x/12), Q12 */
static const uint16_t HERB_SPACING[25] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192,
                                          8679, 9195, 9742, 10321, 10935, 11585, 12274, 13004, 13777, 14596, 15464, 16384};
/* the four forms the sequence grows through, one per round of four steps: forward, branching, backward, spiral */
static const uint8_t HERB_FORM[4][4] = {{0, 1, 2, 3}, {0, 2, 1, 3}, {3, 2, 1, 0}, {0, 3, 1, 2}};

/* the step sounding now (core 0, in synth_settle): its spacing and accent into blk */
static void herb_step(void)
{
    uint32_t eighths = beat_count * 2u + (synth_beat >> 31), i, slot, root = 127;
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
#define BODY_AP_MAX 60000                        /* BALNEA: (the all-passes' state bounded) */
typedef struct {
    uint32_t base, div, step;                    /* ASTRA: the clock's mean rate, the division D, the staircase's step */
    int32_t jit, prand;                          /* ASTRA: the jitter (Q15 of the rate), the chance a step is random
                                                  * (of 65536) */
    uint32_t rinc[HERB_RAYS];                    /* HERBARIUM: each ray's increment */
    int32_t ramp[HERB_RAYS];                     /* HERBARIUM: each ray's level, Q15 after the loudness norm */
    uint32_t nm;                                 /* ROSETTA: the modes below half the sample rate */
    int32_t mamp[STR_MODES];                     /* ROSETTA: each mode's amplitude now, Q15, summing to <= 32767 */
    uint32_t incb, w16, up_g, dn_g;              /* BALNEA: B's increment; the peak (Q16), the slopes */
    int32_t kq, invs, xm, amp;                   /* BALNEA: the curve (1 - k, Q15; 0: straight), its gain, the
                                                  * cross-modulation, the level (Q15) */
    int32_t ap[BODY_AP];                         /* BALNEA: the all-passes' coefficients, Q15 */
} osc_t;

/* ROSETTA's strike point: k of 24 (1..23) from POSITION 0..127 (the screen shows it too) */
static uint32_t rosetta_pos(int32_t lvl) { return 1u + (uint32_t)clamp(lvl, 0, 127) * 22u / 127u; }

static void osc_setup(voice_t *v, osc_t *o, uint32_t *cincp, int32_t *pan, uint32_t *steps)
{
    uint32_t cinc = *cincp;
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
        int32_t x, d;                            /* x: the entropy now, 0 (harmony) .. 32767 (noise) */
        uint32_t dmax;
        cinc = *cincp = v->inc;                  /* (no vibrato: MOTION is the drift here) */
        v->walk += (int32_t)(lcg(&v->rnd) >> 22) - 512;   /* DRIFT: a slow, leaky random walk of the entropy */
        v->walk -= v->walk >> 8;
        x = clamp(tim * 258 + (int32_t)((int64_t)clamp(v->walk, -32767, 32767) * mot / 127 / 2), 0, 32767);
        /* the dividers: D = 2^(1 + 7 (1 - x)), 2 .. 256, as fine as whole numbers allow; the clock at most half the
         * sample rate (high notes: fewer dividers) */
        d = (32767 - x) * 7 / 32767;             /* whole octaves of division .. */
        o->div = (2u << d) + (uint32_t)(((uint64_t)(2u << d) * (uint32_t)(((32767 - x) * 7) % 32767)) / 32767u);   /* .. and between */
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
        uint32_t k = rosetta_pos(tim), n, st, tms;
        int32_t m = clamp((mot - 64) * 32767 / 63, -32767, 32767), exc[STR_MODES], sum = 0;
        if (*steps) {                            /* PLUCK: struck again on each step of the tempo's grid */
            st = (uint32_t)(((uint64_t)blk.beat0 * *steps) >> 32) + beat_count * *steps;
            if (st != v->pluck) {
                v->pluck = st;
                for (n = 0; n < STR_MODES; n++)
                    v->mdec[n] = 32767;
            }
        }
        *steps = 0;                              /* (no RHYTHM gate: PLUCK is the string's) */
        o->nm = cinc ? 0x7FFFFFFFu / cinc : STR_MODES;   /* (modes at or above half the sample rate: silent) */
        if (o->nm > STR_MODES)
            o->nm = STR_MODES;
        /* the string's ring: ~4 s at C4, shorter up high; mode n's (1 + 0.08 n) times shorter */
        tms = (uint32_t)clamp(4000 - ((int32_t)v->note - 60) * 40, 600, 8000);
        for (n = 0; n < STR_MODES; n++) {
            int32_t sn = sine_at((uint32_t)((n + 1u) * k) * (0xFFFFFFFFu / 48u));   /* sin((n+1) pi k / 24) */
            int32_t g = 32768 + (n & 1u ? -m : m);   /* the mirror: (1 + m (-1)^(n+1)), n + 1 the harmonic */
            exc[n] = n < o->nm ? (int32_t)((int64_t)sn * g >> 15) / (int32_t)(n + 1u) : 0;
            sum += exc[n] < 0 ? -exc[n] : exc[n];
            v->mdec[n] = v->mdec[n] * (32767 - (int32_t)(164000u * (100u + 8u * n) / 100u / tms)) >> 15;
        }
        if (sum < 4096)                          /* (a struck node: nothing much rings; not blown up) */
            sum = 4096;
        for (n = 0; n < STR_MODES; n++)
            o->mamp[n] = (int32_t)((int64_t)exc[n] * v->mdec[n] / sum);
        break;
    }
    case OSC_BALNEA: {
        int32_t size = v->dim[D_TIMBRE], thick = v->dim[D_MOTION], mer = v->dim[D_RHYTHM], tens = v->dim[D_SPACE];
        int32_t hp = blk.heart * (12000 + tens * 162) >> 15;   /* the heart, harder as the muscles tense */
        int32_t m = (127 - thick) * 65534 / 127;  /* the morph 0 (sine) .. 32767 (triangle) .. 65534 (saw) */
        int32_t mx = sine_at(blk.round), my = sine_at(blk.round * 2u + 0x40000000u);   /* the meridian: an eight */
        int32_t f, k;
        cinc = *cincp = v->inc;                  /* (no vibrato: THICK is the body's) */
        *steps = 0;                              /* (no RHYTHM gate: MERIDIAN is the body's) */
        *pan = 16384 + (mx * mer / 127) / 2;     /* left / right along the meridian */
        o->kq = m < 32767 ? 32767 - m : 0;
        if (o->kq < 2048)                        /* (all but straight: straight, the curve's gain would be huge) */
            o->kq = 0;
        o->invs = o->kq ? (int32_t)(32767LL * 32768 / sine_at((uint32_t)o->kq * 32767u)) : 32768;
        o->w16 = 32768u + (uint32_t)((m > 32767 ? m - 32767 : 0) * 31457 >> 15);   /* the peak: 0.5 .. ~0.98 */
        o->up_g = (uint32_t)(65534ull * 65536u / o->w16);
        o->dn_g = (uint32_t)(65534ull * 65536u / (65536u - o->w16));
        /* the vessels: B synced to A, its ratio 1 (large) .. 4 (small), stretched by the heart */
        o->incb = (uint32_t)(((uint64_t)cinc * (uint32_t)(4096 + (127 - size) * 12288 / 127 + (hp * 2048 >> 15))) >> 12);
        o->xm = tens * 170 + (hp * 8000 >> 15);  /* the cross-modulation: up to ~1/2 turn either way */
        o->amp = 26000 + (hp * 6767 >> 15);      /* (the heart in the level: a little) */
        /* the all-passes: 150 Hz (large) .. 1.8 kHz (small), up/down the meridian, the pulse wave, the tension */
        f = 150 + (127 - size) * (127 - size) * 1650 / 16129;
        f += f * (my * mer / 127) / 65536;
        f += f * hp / 81920 + f * tens / 254;
        for (k = 0; k < (int32_t)BODY_AP; k++) {
            int32_t wq = clamp(f, 40, 8000) * 23334 / 10000;   /* pi f / fs, Q15 */
            o->ap[k] = -(32768 - wq) * 32768 / (32768 + wq);   /* (tan - 1) / (tan + 1): its 90 degrees at f */
            f = f * 13 / 8;                      /* (each stage ~1.6 x the one before) */
        }
        break;
    }
    default:
        break;
    }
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
        uint32_t was = v->clk;
        v->clk += v->rate;
        if (v->clk < was) {                      /* a tick: the divider counts, the next interval is drawn */
            uint32_t r = lcg(&v->rnd);
            int32_t rn = (int32_t)(r >> 17) - 16384;   /* -16384 .. 16383 */
            if (++v->cnt >= o->div)
                v->cnt = 0;
            v->level = (int32_t)(r & 0xFFFFu) < o->prand ? (int32_t)(lcg(&v->rnd) >> 16) - 32768   /* a random step */
                                                          : -32767 + (int32_t)(v->cnt * o->step);
            v->rate = o->base + (uint32_t)(((int64_t)o->base * o->jit >> 15) * rn >> 14);
            if (v->rate > 0x7FFFFFFFu)
                v->rate = 0x7FFFFFFFu;
        }
        return clamp(v->level, -32767, 32767);
    }
    case OSC_ROSETTA: {                          /* the modes by sin((n+1)x) = 2 cos(x) sin(nx) - sin((n-1)x) */
        int32_t s1 = sine_at(v->cph), c2 = sine_at(v->cph + 0x40000000u), sp = 0, sn = s1, acc = 0, t;
        uint32_t n;
        for (n = 0; n < o->nm; n++) {
            acc += sn * o->mamp[n] >> 15;
            t = ((c2 * sn + 8192) >> 14) - sp;
            sp = sn;
            sn = clamp(t, -32767, 32767);
        }
        v->cph += cinc;
        return clamp(acc, -32767, 32767);
    }
    case OSC_BALNEA: {
        uint32_t was = v->cph, k;
        int32_t x, y;
        v->cph += cinc;
        if (v->cph < was)                        /* (hard sync: B starts again with A) */
            v->ph2 = 0;
        else
            v->ph2 += o->incb;
        v->ya = body_wave(v->cph + ((uint32_t)(v->yb * o->xm) << 1), o);   /* each warps the other's phase */
        v->yb = body_wave(v->ph2 + ((uint32_t)(v->ya * o->xm) << 1), o);
        x = (v->ya + v->yb) >> 1;
        y = x;
        for (k = 0; k < BODY_AP; k++) {          /* y = a x + x[-1] - a y[-1] */
            int32_t out = clamp((o->ap[k] * y >> 15) + v->apx[k] - (o->ap[k] * v->apy[k] >> 15), -BODY_AP_MAX, BODY_AP_MAX);
            v->apx[k] = y;
            v->apy[k] = out;
            y = out;
        }
        return clamp(((x + y) >> 1) * o->amp >> 15, -32767, 32767);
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
    osc_setup(v, &o, &cinc, &pan, &steps);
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
    {   /* BALNEA's heart: lub at the beat, dub at 0.28 of it, each a quick rise and a falling curve */
        uint32_t p = blk.beat0 >> 16, q, L = 9830u;   /* (0.15 of a beat each) */
        int32_t h = 0;
        q = p < L ? p : p >= 18350u && p < 18350u + L ? p - 18350u : L;
        if (q < L) {
            h = q < L / 8u ? (int32_t)(q * 32767u / (L / 8u))
                           : (int32_t)((uint64_t)(L - q) * (L - q) * 32767u / ((uint64_t)(L * 7u / 8u) * (L * 7u / 8u)));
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
            v->clk = v->rate = v->cnt = 0;
            v->level = 0;
            v->ya = v->yb = 0;
            for (j = 0; j < BODY_AP; j++)
                v->apx[j] = v->apy[j] = 0;
        }
        for (j = 0; j < STR_MODES; j++)          /* (ROSETTA: every note strikes the string) */
            v->mdec[j] = 32767;
        v->pluck = 0xFFFFFFFFu;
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
    uint32_t j;
    for (k = 0; k < NVOICE; k++) {
        voice[k].stage = ST_OFF;
        voice[k].env = 0;
        voice[k].ya = voice[k].yb = 0;
        voice[k].pluck = 0xFFFFFFFFu;
        for (j = 0; j < BODY_AP; j++)
            voice[k].apx[j] = voice[k].apy[j] = 0;
    }
    herb_n = herb_w = 0;                         /* (HERBARIUM's sequence: empty again) */
    beat_count = 0;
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
        beat_count += synth_beat < was;          /* (a beat passed: HERBARIUM's steps count them) */
    }              /* (the beat moves on; COLLECTIVE pulls it in step, an eighth a block) */
    if (beat_req_n != beat_req_seen) {
        beat_req_seen = beat_req_n;
        beat_nudge = beat_req;
    }
    if (beat_nudge) {
        int32_t lim = (int32_t)(n * blk.beat_inc / 8u), d = clamp(beat_nudge, -lim, lim);
        uint32_t was = synth_beat;
        synth_beat += (uint32_t)d;
        beat_count += d > 0 && synth_beat < was;
        beat_count -= d < 0 && synth_beat > was;
        beat_nudge -= d;
    }
}
