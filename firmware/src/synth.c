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
    /* Acoustic Species (docs/engineering blueprint §3.3): what a world adds to a character. 0: leave as it is */
    uint8_t model_p1, world_p1;                  /* the play model, the visual world, + 1 */
    uint32_t seed;                               /* its generative seed (ECOSYSTEM's drift, MYCELIUM's branches) */
} character_t;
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
    /* worlds as Species on this synth (blueprint §15: parameter configurations first, no new DSP) */
    /* HERBARIUM: growth. Notes branch (play model MYCELIUM), pitch opens the spectrum and widens the field, timbre
     * and motion feed each other slowly; seen as an ORGANISM */
    {"HERBARIUM", MODE_MORPH, LAYOUT_ALL, 0, 32, 40, 90, {30, 25, 0, 64},
     {{0, 20, 0, 0, 30}, {0, 0, 16, 0, 0}, {0, 10, 0, 0, 0}, {0}, {0}}, 2 + 1, 1 + 1, 0x00485242u},
    /* TESLA: coupled electrical resonance. An inharmonic operator ratio (2.81), bright, a restless random-walk
     * motion that timbre drives and that drives timbre back (reciprocal coupling), sparking across the field */
    {"TESLA", MODE_MORPH, LAYOUT_ALL, 1, 45, 0, 40, {85, 30, 0, 64},
     {{0, 30, 0, 0, 0}, {0, 0, 32, 0, -12}, {0, 24, 0, 0, 20}, {0}, {0}}, 0 + 1, 0 + 1, 0x0054534Cu},
    /* MYCELIUM: distributed interaction. ECOSYSTEM (notes act on each other), the keyboard as a harmonic network
     * (play model ORBIT), place colours tone, tone sets the pulse; seen as TERRAIN */
    {"MYCELIUM", MODE_ECO, LAYOUT_ALL, 0, 24, 10, 70, {40, 20, 30, 64},
     {{0, 0, 0, 0, 40}, {0, 0, 0, 20, 0}, {0}, {0, -12, 0, 0, 0}, {0, 16, 0, 0, 0}}, 1 + 1, 2 + 1, 0x004D5943u},
};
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
} blk;
static uint32_t synth_beat;                      /* the beat's phase (2^32 a beat); every node's RHYTHM on one grid */
static int32_t beat_nudge;                       /* COLLECTIVE: the phase correction being taken in (audio side) */
static volatile int32_t beat_req;                /* (main loop -> audio: a new correction, beat_req_n counts them) */
static volatile uint32_t beat_req_n;
static uint32_t beat_req_seen;
static uint8_t synth_max = NVOICE;               /* the CPU guard (audio.c): voices allowed now, 4..NVOICE */
static uint8_t synth_max_min = NVOICE;           /* (the lowest it went: the DIAG view) */
static int32_t eco_drift[ND];                    /* ECOSYSTEM: the levels' own slow wander, -24..24 */
static uint32_t eco_rnd = 0x1234567u, eco_t;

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

/* one voice, n frames, added into the buses l, r (Q15 x velocity / 128) */
static void voice_render(voice_t *v, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t i, cinc, minc, steps, bph = blk.beat0;
    int32_t idx, pan, g = v->vel + 1;
    voice_block(v, &cinc, &minc, &idx, &pan, &steps);
    for (i = 0; i < n; i++) {
        int32_t mo, c, a, gt;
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
        mo = sine_at(v->mph);
        c = sine_at(v->cph + ((uint32_t)(mo * idx) << 1));
        v->mph += minc;
        v->cph += cinc;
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
    }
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
    synth_beat += n * blk.beat_inc;              /* (the beat moves on; COLLECTIVE pulls it in step, an eighth a block) */
    if (beat_req_n != beat_req_seen) {
        beat_req_seen = beat_req_n;
        beat_nudge = beat_req;
    }
    if (beat_nudge) {
        int32_t lim = (int32_t)(n * blk.beat_inc / 8u), d = clamp(beat_nudge, -lim, lim);
        synth_beat += (uint32_t)d;
        beat_nudge -= d;
    }
}
