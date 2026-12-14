/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the nineteen new oscillator models (the user's architecture, 7 Dec). Each its own algorithm and
 * signal order; only the small functions of dsp_prim.h are shared. Each uses its four knobs as its own (no vibrato,
 * no RHYTHM gate, no SPACE pan: the voices spread a little across the field by themselves).
 *
 *   VOYNICH COMPLEX     two oscillators, equal: A -> B FM, B -> A PM, each folding the other (Buchla 259 + Serge)
 *                       K1 RATIO (B to A: -2 .. +3 octaves)  K2 MOD (A <-> B)  K3 FOLD (crossed)
 *                       K4 MATRIX: A, A+B, A-B, ring, Serge cross-multiply, phase warp, spectral blend
 *   HERBARIUM family
 *     PHYLLOTAXIS FOLD  (f17v) a sine through 1..6 parallel fold stages, each a leaf
 *                       K1 STAGES  K2 SYMMETRY  K3 LEAF SPACING  K4 CROSS-MOD (a stage's out drives the next's depth)
 *     ROOT DISTORTION   (f49r) phase distortion + asymmetric folding, the curve moved by a root an octave down
 *                       K1 CURVATURE  K2 POS/NEG FOLD  K3 ROOT MOD  K4 ASYM SATURATION
 *     BLOOM MULTIPLIER  (f9v) wave multiplication stages, opened by a bloom envelope at each note
 *                       K1 STAGES  K2 BLOOM DEPTH  K3 SPREAD  K4 BLOOM TIME
 *     CHEBYSHEV BLOOM   (f53r) Chebyshev polynomials T1..T8 weighted, then folded, the drive blooming
 *                       K1 HARMONICS  K2 ODD/EVEN  K3 FOLD  K4 BLOOM
 *     ROOT CHAOS        (f49v) two oscillators driving each other's frequency through a nonlinear feedback
 *                       K1 COUPLING  K2 RATIO  K3 FEEDBACK  K4 TAME
 *   ASTRA family
 *     ASTRA DUAL PHASE  (f68r) two phase orbits, each distorted by their difference; sync; cross-PM
 *                       K1 RATIO  K2 PHASE DISTORTION  K3 SYNC  K4 CROSS-PM
 *     ORBITAL FM        (f69r) carrier and modulator circling in a drifting ratio, locked to whole numbers or not
 *                       K1 RATIO  K2 INDEX (linear, then exponential)  K3 DRIFT  K4 FEEDBACK
 *     ZODIAC RINGMOD    (f71r) a ring modulator stepping through ratios of a scale on the tempo; single sidebands
 *                       K1 SCALE (musical .. inharmonic)  K2 RING .. AM  K3 STEP RATE  K4 SIDEBAND (lower .. upper)
 *     VECTOR PHASE TERRAIN (f68v3) two oscillators move a point over a 2D phase surface (wave terrain)
 *                       K1 RATIO  K2 TERRAIN  K3 ORBIT  K4 MOTION
 *   ROSETTA family
 *     ROSETTA HARMONIC FOLD (f85v-86r, the middle) 16 partials (phase-offset), folded in three groups, summed, refolded
 *                       K1 FOLD  K2 PHASE OFFSET  K3 SYMMETRY (odd/even)  K4 REFOLD
 *     ROSETTA CROSS-MOD (the eight round it) each voice phase-modulated by the others (the last block's sound)
 *                       K1 CROSS-PM  K2 FEEDBACK  K3 SPREAD  K4 TONE
 *     MODAL ARCHITECTURE (the towers, the rings) eight modes, harmonic .. bar .. bell, coupled, plucked
 *                       K1 STRUCTURE  K2 COUPLING  K3 DECAY  K4 EXCITATION
 *     FRACTAL PHASE     (f86v) phase distortion applied to itself, level after level, slowly changing
 *                       K1 DEPTH  K2 AMOUNT  K3 EVOLVE  K4 SCALE (2, golden, 3)
 *   BALNEA family
 *     HYDROPHONE        (f76v) pressure (breath noise and a tone) into two coupled resonances that move like water
 *                       K1 PRESSURE  K2 RESONANCE  K3 FLUID  K4 COUPLING
 *     TUBE NETWORK      (f82v) three waveguides of different lengths, cross-coupled, reflecting, excited
 *                       K1 TUBE LENGTHS  K2 COUPLING  K3 REFLECTION  K4 EXCITATION
 *     MERIDIAN PULSE    (f68v3) two phase cycles on a figure of eight; where they cross, a pulse rings resonators
 *                       K1 ORBIT RATE (on the tempo)  K2 PULSE  K3 RESONANCE  K4 PHASE
 * Audio side: per voice, bounded loops, every state clamped, reset when a voice starts from silence.
 * Folio map: docs/VOYNICH_FOLIO_SELECTION.md (schermvergelijking PDF). */

#define TUBE_LEN 1024u
static int16_t tube_mem[NVOICE][3][TUBE_LEN] __attribute__((section(".pool"), aligned(4)));
static int32_t xbus[CTL];                        /* the last block's sound, mono (CROSS FOLD) */

/* A two-buffer, one-block-delayed voice field. Each voice publishes its raw
 * oscillator output; CROSS-MOD reads a neighbouring voice from the immutable
 * previous block. Unique voice slots make writes safe across the two cores. */
static int16_t xmod_history[2][NVOICE][CTL];
/* Number of valid samples per voice in each bank. This replaces clearing the
 * entire inactive audio bank every block; voices that end early expose no
 * stale tail from an older block. Each voice has exactly one rendering core. */
static uint16_t xmod_written[2][NVOICE];
static uint8_t xmod_read;

static void xmod_prepare(uint32_t n)
{
    uint32_t v;
    uint8_t write = (uint8_t)(xmod_read ^ 1u);
    (void)n;
    for (v = 0; v < NVOICE; v++)
        xmod_written[write][v] = 0;
}

static inline void xmod_capture(uint32_t index, uint32_t i, int32_t sample)
{
    uint8_t write = (uint8_t)(xmod_read ^ 1u);
    /* index is computed once by voice_render and is always a valid voice slot. */
    if (i < CTL)
        xmod_history[write][index][i] = (int16_t)clamp(sample, -32767, 32767);
}

static inline void xmod_publish(uint32_t index, uint32_t count)
{
    if (count <= CTL)
        xmod_written[xmod_read ^ 1u][index] = (uint16_t)count;
}

static inline int32_t xmod_neighbour(uint32_t index, uint32_t i, uint32_t offset)
{
    /* Both operands are below NVOICE, so one conditional wrap replaces a
     * per-sample integer remainder without changing the circular voice ring. */
    uint32_t peer = index + offset;
    if (peer >= NVOICE)
        peer -= NVOICE;
    return i < xmod_written[xmod_read][peer] ? xmod_history[xmod_read][peer][i] : 0;
}

static void xmod_advance(void)
{
    xmod_read ^= 1u;
}

static void xmod_clear(void)
{
    uint32_t b, v;
    for (b = 0; b < 2u; b++)
        for (v = 0; v < NVOICE; v++)
            xmod_written[b][v] = 0;
    xmod_read = 0;
}

/* ratio for semitones -24 .. +36, Q12 (from the note table: exact equal temperament) */
static inline uint32_t mo_ratio(int32_t semi)
{
    semi = clamp(semi, -24, 36);
    return NOTE_INC[60 + semi] / (NOTE_INC[60] >> 12);
}
static inline uint32_t mo_mul(uint32_t inc, uint32_t r12)   /* (at most half the sample rate) */
{
    uint64_t x = ((uint64_t)inc * r12) >> 12;
    return x < 0x7FFFFFFFu ? (uint32_t)x : 0x7FFFFFFFu;
}

static const uint16_t MODAL_R[3][8] = {          /* the modes' ratios x 256: harmonic, a free bar, a bell */
    {256, 512, 768, 1024, 1280, 1536, 1792, 2048},
    {256, 706, 1383, 2287, 3415, 4772, 6352, 8159},
    {256, 512, 614, 768, 1152, 1331, 1690, 2150}};
static const uint16_t ZOD_MUS[8] = {4096, 5120, 6144, 8192, 4608, 6827, 10240, 12288};   /* 1 5/4 3/2 2 9/8 5/3 5/2 3 */

/* HARMONIC MODULATORS (v0.4.8, the user, 14 Dec: "every modulator in a harmonic relation with the carrier"): a model's
 * second oscillator / modulator runs at one of these ratios to the note (Q12): whole numbers and the simple fractions
 * between them. mo_harm puts the knob's place between lo and hi on the nearest one inside that range; a turn steps from
 * ratio to ratio (the phase runs on: no jump) */
static const uint16_t MO_HARM[18] = {1024, 1365, 2048, 2731, 3072, 4096, 5120, 5461, 6144, 6827, 8192, 10240, 12288,
                                     16384, 20480, 24576, 28672, 32768};   /* 1/4 1/3 1/2 2/3 3/4 1 5/4 4/3 3/2 5/3 2 5/2 3 4 5 6 7 8 */
static uint32_t mo_harm(int32_t k, uint32_t lo, uint32_t hi)
{
    uint32_t t = lo + (uint32_t)pr_div127((int32_t)((hi - lo) * (uint32_t)clamp(k, 0, 127))), i, best = lo, bd = 0xFFFFFFFFu;
    for (i = 0; i < 18u; i++) {
        uint32_t r = MO_HARM[i], d = r > t ? r - t : t - r;
        if (r >= lo && r <= hi && d < bd) {
            bd = d;
            best = r;
        }
    }
    return best;
}

/* a count that a knob sets (stages, tiers), made continuous (v0.4.8: a step of the count was a click): n = the
 * stages to run, the last weighted by frac (Q15), inv = 1 / the fractional count (Q15), for averaging the stages */
static void mo_frac_count(int32_t k, uint32_t extra, uint32_t *n, int32_t *frac, int32_t *inv)
{
    int32_t nf8 = 256 + pr_div127(k * (int32_t)extra * 256);   /* 1 .. 1 + extra, Q8 */
    *n = (uint32_t)(nf8 + 255) >> 8;
    *frac = (nf8 - (int32_t)(*n - 1u) * 256) << 7;
    *inv = (int32_t)((1u << 23) / (uint32_t)nf8);
}

static int32_t mo_pan(const voice_t *v)          /* (the voices spread a little: by their place in the table) */
{
    return 16384 + ((int32_t)(v - voice) % 4 - 2) * 2600 + 1300;
}

/* a voice starting from silence: every state at rest (synth_note_on, synth_kill) */
static void model_clear(voice_t *v)
{
    uint32_t j, k;
    v->pa = v->pb = v->pc = 0;
    v->serge_phase = 0;                         /* reset the shared Serge orbit with the model's other phases */
    for (j = 0; j < 18u; j++)
        v->ms[j] = 0;
    v->modal_return = 0;
    v->bloom = 0;
    v->fold_x0 = v->fold_fb = v->fold_dc = 0;
    v->qprev_ok = 0;                            /* (Q_RAMP: another model's q mean other things) */
    v->rm_ok = 0;
    v->soft = 0;
    for (k = 0; k < 3u; k++)
        v->tw[k] = 0;
    /* The three 1K-sample waveguides are the only large per-voice reset.
       Most folios never touch them, so do not clear 6 KB on every note
       start or every change between unrelated oscillator models. When the
       previous model was TUBE, clear its lines before that voice can reuse
       them; synth_kill() reaches this same path. */
    if (v->model_id == OSC_TUBE || v->model_id == OSC_SERGE_TRIPLE)
        for (k = 0; k < 3u; k++)
            for (j = 0; j < TUBE_LEN; j++)
                tube_mem[v - voice][k][j] = 0;
}
/* every note on: the bloom opens, the modes and the tubes are struck */
static void model_strike(voice_t *v)
{
    v->modal_return = 0;                       /* a new strike must not inherit the previous note's delayed loop */
    v->bloom = 32767;
    v->ms[17] = 64;
    if (v->model_id == OSC_SERGE_RUNG)
        v->ms[0] = 0xACE1;                 /* nonzero 16-bit rungler seed */
}

/* ---------------------------------------------------------- per block --- */
static void model_setup(voice_t *v, osc_t *o, uint32_t *cincp, int32_t *pan, uint32_t *steps)
{
    int32_t k1 = v->dim[D_TIMBRE], k2 = v->dim[D_MOTION], k3 = v->dim[D_RHYTHM], k4 = v->dim[D_SPACE];
    uint32_t cinc = *cincp = v->inc;             /* (no vibrato, no gate, no knob pan: the knobs are the model's) */
    *steps = 0;
    *pan = mo_pan(v);
    switch (blk.ch->osc) {
    case OSC_COMPLEX:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 1024u, 32768u));   /* B's increment: 1/4 .. 8, harmonic (v0.4.8) */
        o->q[0] = k2 * 258;                      /* shared coupling: B->A PM, A->B signed ratio-FM */
        o->q[1] = 256 + k3 * 20;                 /* the folds' drive */
        o->q[2] = pr_div127((int32_t)(k4 * 6 * 256));            /* the matrix position, 0 .. 6 x 256 */
        break;
    case OSC_PHYLLO:
        mo_frac_count(k1, 5u, &o->u[0], &o->q[3], &o->q[4]);   /* (1 .. 6 leaves; the last fades in) */
        o->q[0] = (k2 - 64) * 200;               /* symmetry: a bias */
        o->q[1] = k3 * 120;                      /* leaf spacing: the offset from stage to stage */
        o->q[2] = k4 * 258;                      /* cross-mod */
        break;
    case OSC_ROOTD:
        o->q[0] = k1 * 200;                      /* curvature */
        o->q[1] = 256 + k2 * 16;                 /* the positive half's fold */
        o->q[2] = 256 + (127 - k2) * 16;         /* the negative's */
        o->q[3] = k3 * 258;                      /* root modulation and cross-multiply depth */
        o->q[4] = k4 * 258;                      /* saturation */
        break;
    case OSC_BLOOM: case OSC_CHEBY: {
        int32_t t = blk.ch->osc == OSC_BLOOM ? k4 : 40;   /* (bloom's time: BLOOM's K4; CHEBYSHEV: fixed) */
        v->bloom -= (v->bloom >> (4 + t / 16)) + 1;   /* the bloom closes again after the note starts */
        if (v->bloom < 0)
            v->bloom = 0;
        if (blk.ch->osc == OSC_BLOOM) {
            mo_frac_count(k1, 3u, &o->u[0], &o->q[2], &o->q[3]);   /* (1 .. 4 tiers; the last fades in) */
            o->u[1] = mo_mul(cinc, mo_harm(k3, 4096u, 12288u)); /* second orbit: 1 .. 3, harmonic; SPREAD sets its phase */
            o->q[0] = 256 + (int32_t)((int64_t)v->bloom * k2 * 24 >> 15);   /* the folds opened by the bloom */
            o->q[1] = k3 * 258;
        } else {
            uint32_t n;
            o->u[0] = mo_mul(cinc, 6144u);       /* CHEBY's independent 3:2 Serge orbit */
            int32_t w = 32767, tilt = 9000 + k1 * 180;
            for (n = 0; n < 8u; n++) {           /* the weights: falling by the tilt; even ones by ODD/EVEN */
                o->q[n] = (n & 1u) ? pr_div127((int32_t)(w * k2)) : w;
                w = w * tilt >> 15;
            }
            o->q[8] = 256 + k3 * 16;
            o->q[9] = 12000 + (int32_t)((int64_t)v->bloom * k4 >> 8);   /* Q15 drive, stays below 28256 */
        }
        break;
    }
    case OSC_RCHAOS:
        o->q[0] = k1 * 460;                     /* relative FM depth 0 .. 0.89; negative swing cannot stop the oscillator */
        o->u[0] = mo_mul(cinc, mo_harm(k2, 2048u, 12288u));   /* B: 1/2 .. 3, harmonic (v0.4.8) */
        if (o->u[0] > 0x3FFFFFFFu)
            o->u[0] = 0x3FFFFFFFu;
        o->q[1] = k3 * 200;                      /* nonlinear feedback */
        o->q[2] = 32767 - k4 * 240;              /* TAME: a low-pass */
        break;
    case OSC_DUAL:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 4096u, 8192u));   /* 1 .. 2, harmonic (v0.4.8) */
        o->q[0] = k2 * 180;
        o->q[1] = k3 * 258;
        o->q[2] = k4 * 120;
        break;
    case OSC_ORBFM: {
        int32_t r = (512 + k1 * 60 + 128) & ~255;   /* (x 256: the whole ratios 2 .. 32; v0.4.8: always whole) */
        v->pc += 200000u + (uint32_t)k3 * 6000u;   /* (the drift's own slow phase: now it sways the index, not the
                                                  * ratio, so the modulator stays harmonic) */
        o->u[0] = (uint32_t)(((uint64_t)cinc * (uint32_t)clamp(r, 64, 8192)) >> 8);
        if (o->u[0] > 0x40000000u)
            o->u[0] = 0x40000000u;
        o->q[0] = clamp(k2 * 258 + (sine_at(v->pc) * k3 >> 9), 0, 32767);   /* the index, swayed by DRIFT */
        o->q[1] = k4 * 200;
        break;
    }
    case OSC_ZODIAC: {
        uint32_t steps8 = RHYTHM_STEPS[(uint32_t)k3 * 6u / 128u], pos, idx;
        static const uint16_t ZOD_OCT[4] = {2048, 4096, 8192, 12288};   /* (v0.4.8: SCALE picks 1/2 1 2 3 x the set) */
        pos = k3 ? beat_count * steps8 + (uint32_t)(((uint64_t)blk.beat0 * steps8) >> 32) : 0u;
        idx = (pos + (v->note % 8u)) & 7u;
        o->u[0] = mo_mul(cinc, (uint32_t)ZOD_MUS[idx] * ZOD_OCT[(uint32_t)k1 >> 5] >> 12);   /* (harmonic only) */
        o->q[0] = k2 * 258;                      /* ring .. AM */
        o->q[1] = k4 * 258;                      /* lower .. upper */
        break;
    }
    case OSC_VECTOR:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 8192u));   /* 1/2 .. 2, harmonic (v0.4.8: no longer a hair off) */
        o->q[0] = 256 + k2 * 24;
        o->q[1] = 4000 + k3 * 220;
        v->pc += 100000u + (uint32_t)k4 * 40000u;
        o->q[2] = pr_div127((int32_t)(sine_at(v->pc) * k4));
        break;
    case OSC_HFOLD: {
        uint32_t n;
        o->u[0] = cinc ? 0x7FFFFFFFu / cinc : 16u;   /* (the partials under half the sample rate) */
        if (o->u[0] > 16u)
            o->u[0] = 16u;
        for (n = 0; n < 16u; n++) {              /* each partial: 1/n, odd and even by SYMMETRY, its phase offset */
            int32_t a = pr_div127((int32_t)(32767 / (int32_t)(n + 1u) * (n & 1u ? k3 : 127 - k3 / 2)));
            uint32_t phi = (uint32_t)(n * n) * (uint32_t)k2 * 8388607u;
            o->rc[n] = a * sine_at(phi + 0x40000000u) >> 15;   /* (the sine's share and the cosine's) */
            o->rs[n] = a * sine_at(phi) >> 15;
        }
        o->q[0] = 256 + k1 * 24;
        o->q[1] = 256 + k4 * 16;
        break;
    }
    case OSC_XMOD:
        o->q[0] = k1 * 200;                    /* CROSS-PM: peer oscillator into this voice's phase */
        o->q[1] = k2 * 160;                    /* FEEDBACK: this voice's own previous output */
        o->u[0] = 1u + (uint32_t)pr_div127((int32_t)((uint32_t)k3 * (NVOICE - 1u))); /* SPREAD: which neighbour in the voice ring */
        o->q[2] = 12000;                       /* fixed bounded state smoothing */
        o->q[3] = k4 * 4 / 128;               /* SERGE / RING / THROUGH-ZERO / RECIPROCAL */
        *pan = mo_pan(v);
        break;
    case OSC_MODAL: {
        uint32_t n;
        int32_t st = k1 * 2, from = st < 128 ? 0 : 1, f = st < 128 ? st * 2 : (st - 128) * 2;
        int32_t T = 300 + k3 * 30;               /* (decay, ms: ~0.3 .. ~4 s) */
        for (n = 0; n < 8u; n++) {
            uint32_t r8 = (uint32_t)(MODAL_R[from][n] + ((MODAL_R[from + 1][n] - MODAL_R[from][n]) * f >> 8));
            uint32_t inc = (uint32_t)(((uint64_t)cinc * r8) >> 8);
            int32_t Tn = T * 4 / (4 + (int32_t)n), rq;
            if (inc >= 0x60000000u || ((uint64_t)cinc * r8 >> 8) > 0x60000000u) {
                o->rc[n] = 0;                    /* (above ~0.37 fs: silent) */
                o->rs[n] = 0;
                o->ga[n] = 0;
                continue;
            }
            rq = 16777216 - 117440512 / (Tn * 44 + 7);   /* r, Q24: 1 - ~6.9 / (T fs) */
            o->rc[n] = (int32_t)((int64_t)2 * rq * sine_at(inc + 0x40000000u) >> 15);   /* 2 r cos w, Q24 */
            o->rs[n] = (int32_t)((int64_t)rq * rq >> 24);    /* r^2, Q24 */
            o->ga[n] = sine_at(inc);                     /* sin w: the input's scale (the level the same at every
                                                          * pitch) */
        }
        {
            int32_t ring = k2 > 96 ? (k2 - 96) * (k2 - 96) * 4096 / (31 * 31) : 0;
            o->q[2] = ring;                  /* a sparse return emerges only in the upper COUPLING range */
            o->q[0] = k2 * 100 - ring;       /* trade forward gain for return: keep the total link budget bounded */
        }
        o->q[1] = k4;
        for (n = 0; n < 8u; n++) {               /* (v0.3.7: the links' gains, once a block, not every sample) */
            int32_t g2 = o->ga[n] * o->ga[n] >> 15;
            o->rc[8u + n] = o->q[0] * g2;        /* forward, Q30 */
            o->rs[8u + n] = o->q[2] * g2;        /* back, Q30 */
        }
        break;
    }
    case OSC_FRACTAL:
        v->pc += 30000u + (uint32_t)k3 * 9000u;
        o->u[0] = 1u + (uint32_t)pr_div127((int32_t)((uint32_t)k1 * 4u));
        o->q[0] = k2 * 130 * (24576 + (sine_at(v->pc) >> 2)) >> 15;
        o->q[1] = k4 < 43 ? 512 : k4 < 86 ? 384 : 768;   /* the scale from level to level (x 256): 2, 3/2, 3 (v0.4.8) */
        break;
    case OSC_HYDRO: {
        int32_t f1 = sine_at(cinc >> 1) * 2;     /* 2 sin(pi f / fs), Q15 */
        v->pc += 120000u + (uint32_t)k3 * 9000u;
        f1 += (int32_t)((int64_t)f1 * (pr_div127((int32_t)(sine_at(v->pc) * k3))) >> 18);
        o->q[0] = clamp(f1, 50, 20000);
        o->q[1] = clamp(f1 * 3 / 2, 50, 24000);
        o->q[2] = clamp(8000 + k1 * 240, 8000, 30000); /* pressure: a real floor at a closed inlet */
        o->q[3] = 16000 - k2 * 120;              /* damping: the resonance up as it goes down */
        o->q[4] = k4 * 100;
        break;
    }
    case OSC_TUBE: {
        uint32_t L = (uint32_t)(0xFFFFFFFFu / (cinc >> 8 ? cinc >> 8 : 1u));   /* a period, samples x 256 */
        uint32_t L2 = L * (256u + (uint32_t)k1 * 3u) >> 8, L3 = L * (256u + (uint32_t)k1 * 5u) >> 8;
        uint32_t mx = (TUBE_LEN - 4u) << 8;
        o->q[5] = (int32_t)(L < mx ? L : mx);   /* (v0.4.8: the lengths in q, so Q_RAMP glides them: no jump) */
        o->q[6] = (int32_t)(L2 < mx ? L2 : mx);
        o->q[7] = (int32_t)(L3 < mx ? L3 : mx);
        o->q[1] = 15000 + k3 * 45;               /* reflection: retain a bounded loop budget */
        o->q[0] = pr_div127((int32_t)(k2 * (30000 - o->q[1])));  /* coupling shares that budget; the loop stays below unity */
        o->q[2] = (7000 + k4 * 40) * (32767 - o->q[1] - o->q[0]) >> 14; /* excitation uses the remaining energy */
        break;
    }
    case OSC_ANIMISTIC:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 14336u));   /* (harmonic, v0.4.8) */
        o->q[0] = k2 * 258;
        o->q[1] = (k3 - 64) * 220;
        o->q[2] = k4 * 220;
        break;
    case OSC_TRIPTYCH:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 3072u, 11264u));
        o->u[1] = mo_mul(cinc, mo_harm(k1, 5120u, 10240u));
        o->q[0] = k2 * 258;
        o->q[1] = k3 * 258;
        o->q[2] = k4 * 258;
        break;
    case OSC_CASCADE:
        mo_frac_count(k1, 3u, &o->u[0], &o->q[3], &o->q[4]);   /* (1 .. 4 stages; the last fades in) */
        o->q[0] = 256 + k2 * 24;
        o->q[1] = k3 * 258;
        o->q[2] = k4 * 258;
        break;
    case OSC_MEDICINE:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 4096u, 20480u)); /* second vessel: 1..5, harmonic */
        o->u[1] = mo_mul(cinc, mo_harm(k4, 8192u, 16384u));  /* third vessel: 2..4, harmonic */
        o->q[0] = 256 + k2 * 20;             /* dose: Serge wave-multiplier drive */
        o->q[1] = k3 * 258;                  /* blend from first vessel to the multiplied chain */
        break;
    case OSC_RELIGION:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 4096u, 16384u)); /* canon B: 1..4, harmonic */
        o->u[1] = mo_mul(cinc, mo_harm(k2, 6144u, 16384u)); /* choir C: 1.5..4, harmonic */
        o->q[0] = k2 * 150;                  /* choir coupling */
        o->q[1] = 256 + k3 * 18;             /* halo: wave multiplier depth */
        o->q[2] = k3 * 258;                  /* Serge cross-product mix */
        o->q[3] = k4 * 220;                  /* bounded local return */
        break;
    case OSC_MPULSE: {
        uint32_t per = RHYTHM_STEPS[(uint32_t)k1 * 6u / 128u];
        o->u[0] = blk.beat_inc * per / 2u;       /* the orbit: a round every 2 / per beats */
        o->q[0] = clamp(sine_at(cinc >> 1) * 2, 50, 20000);
        o->q[1] = clamp(sine_at(mo_mul(cinc, 6144u) >> 1) * 2, 50, 20000);
        o->q[2] = k2 * 258;
        o->q[3] = 8000 - k3 * 60;
        o->u[1] = (uint32_t)k4 * (0x80000000u / 127u);
        break;
    }
    case OSC_SERGE_TRIPLEX:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 14336u)); /* B: 1/2 .. 3.5, harmonic */
        o->u[1] = mo_mul(cinc, mo_harm(k4, 3072u, 13312u)); /* C: 3/4 .. 3, harmonic */
        o->q[0] = k2 * 220;             /* reciprocal phase/frequency coupling */
        o->q[1] = 256 + k3 * 20;        /* bounded fold drive */
        o->q[2] = k4 * 6;               /* 0..3 output matrix with interpolation */
        break;
    case OSC_SERGE_MIRROR:
        o->u[0] = mo_mul(cinc, mo_harm(k2, 4096u, 10240u));   /* (harmonic, v0.4.8) */
        o->q[0] = 256 + k1 * 22;        /* waveshaper curvature */
        o->q[1] = k3 * 220;             /* phase-fold amount */
        o->q[2] = k4 * 258;             /* mirror blend */
        break;
    case OSC_SERGE_RUNG:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 14336u)); /* the rungler's clock, 1/2 .. 3, harmonic */
        o->q[0] = k2 * 258;             /* binary ladder depth, Q15 */
        o->q[1] = 256 + k3 * 20;        /* Serge sine-fold drive */
        o->q[2] = 8192 + k4 * 128;      /* pulse width: 25..75 percent */
        break;
    case OSC_SERGE_SLOPE:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 14336u)); /* the slope orbit, 1/2 .. 3, harmonic */
        o->q[0] = 8192 + k2 * 128;          /* comparator width, 25 .. 75 percent */
        o->q[1] = 256 + k3 * 20;             /* fold drive */
        o->q[2] = k4 * 258;                  /* slope-to-width and cross multiplication */
        break;
    case OSC_SERGE_WAVEMULT:
        o->u[0] = mo_mul(cinc, mo_harm(k1, 2048u, 14336u));   /* (harmonic, v0.4.8) */
        {   /* one to four multiplication stages; the last fades in (v0.4.8) */
            int32_t inv;
            mo_frac_count(k4, 3u, &o->u[1], &o->q[2], &inv);
        }
        o->q[0] = k2 * 258;                  /* wave multiplier depth */
        o->q[1] = 256 + k3 * 22;             /* each stage's fold drive */
        break;
    case OSC_SERGE_TRIPLE: {
        uint32_t inc1 = mo_mul(cinc, mo_harm(k1, 4096u, 8192u));
        uint32_t inc2 = mo_mul(cinc, 6827u);       /* the third path at 5/3 (v0.4.8: was the golden ratio) */
        uint32_t den0 = (cinc >> 8) ? (cinc >> 8) : 1u;
        uint32_t den1 = (inc1 >> 8) ? (inc1 >> 8) : 1u;
        uint32_t den2 = (inc2 >> 8) ? (inc2 >> 8) : 1u;
        uint32_t maxd = (TUBE_LEN - 4u) << 8;
        uint32_t d0 = 0xFFFFFFFFu / den0, d1 = 0xFFFFFFFFu / den1, d2 = 0xFFFFFFFFu / den2;
        o->q[5] = (int32_t)(d0 < maxd ? d0 : maxd);   /* (v0.4.8: in q, glided by Q_RAMP) */
        o->q[6] = (int32_t)(d1 < maxd ? d1 : maxd);
        o->q[7] = (int32_t)(d2 < maxd ? d2 : maxd);
        o->q[0] = k2 * 220;             /* cross-coupling, bounded below unity */
        o->q[1] = 256 + k3 * 20;        /* Serge fold drive */
        o->q[2] = 18000 + k4 * 100;     /* loop return: 0.55 .. 0.94 */
        o->q[3] = 8192 + k1 * 128;      /* BLEP pulse width, 25 .. 75 percent */
        break;
    }
    default:
        break;
    }
}

/* ---------------------------------------------------------- per sample --- */
/* Q15 one-pole interpolation. With signed-16 audio endpoints and a
 * nonnegative Q15 amount, the largest product is 65534 * 32767,
 * which fits in signed 32-bit without changing the original rounding. */
static inline int32_t mo_smooth_q15(int32_t current, int32_t target, int32_t amount)
{
    return current + ((target - current) * amount >> 15);
}

/* Signed division by a bounded positive model stage/mode count (1..9), per sample. v0.3.3: no longer the hardware
 * divider: a table of Hacker's Delight magic numbers (dsp_prim.h), C's quotient bit for bit; above 9 the divider */
static const int32_t MO_DIV_M[10] = {0, 0, (int32_t)0x80000001u, 0x55555556, (int32_t)0x80000001u, 0x66666667,
                                     0x2AAAAAAB, (int32_t)0x92492493u, (int32_t)0x80000001u, 0x38E38E39};
static const uint8_t MO_DIV_S[10] = {0, 0, 0, 0, 1, 1, 0, 2, 2, 1};
static inline int32_t mo_div_small(int32_t value, uint32_t divisor)
{
    int32_t m, q;
    if (divisor <= 1u || divisor > 9u)
        return divisor == 1u ? value : value / (int32_t)divisor;
    m = MO_DIV_M[divisor];
    q = pr_mulhs(m, value);
    if (m < 0)
        q += value;
    return pr_q_fix(q >> MO_DIV_S[divisor]);
}

static inline int32_t mo_svf(int32_t *lo, int32_t *bp, int32_t x, int32_t f, int32_t q)
{
    int32_t hp;
    *lo = clamp(*lo + (f * (*bp >> 2) >> 13), -(1 << 20), 1 << 20);
    hp = x - *lo - (int32_t)((int64_t)q * *bp >> 15);
    *bp = clamp(*bp + (int32_t)((int64_t)f * hp >> 15), -(1 << 20), 1 << 20);
    return *bp;
}
static inline int32_t tube_rd(const int16_t *m, uint32_t w, uint32_t dq8)
{
    uint32_t d = dq8 >> 8, f = dq8 & 255u;
    /* TUBE_LEN is a power of two: masking avoids two variable divides. */
    uint32_t i0 = (w - d) & (TUBE_LEN - 1u);
    uint32_t i1 = (w - d - 1u) & (TUBE_LEN - 1u);
    return m[i0] + ((m[i1] - m[i0]) * (int32_t)f >> 8);
}

static int32_t model_sample(voice_t *v, const osc_t *o, uint32_t cinc, uint32_t i, uint32_t vid)
{
    int32_t y = 0;
    switch (blk.ch->osc) {
    case OSC_COMPLEX: {
        int32_t a, b, d = o->q[0], m, w, fa, fb, y0, y1;
        a = sine_at(v->pa + (uint32_t)((int64_t)v->ms[1] * d * 3));   /* B -> A: phase */
        b = sine_at(v->pb);
        fa = pf_sine(a, o->q[1] + (o->q[1] * b >> 16));   /* B sets A's fold, A sets B's */
        fb = pf_sine(b, o->q[1] + (o->q[1] * a >> 16));
        v->pa += cinc;
        v->pb += pr_fm_step(o->u[0], a, d);      /* A -> B: signed FM, bounded to Nyquist */
        v->ms[0] = fa;
        v->ms[1] = fb;
        m = o->q[2] >> 8;
        w = o->q[2] & 255;
        /* Select only the two neighbouring matrix outputs that are audible.
           The former seven-element matrix evaluated every branch each sample,
           including a second sine lookup and a nested Serge multiply at all settings. */
        switch (m) {
        case 0:
            y0 = fa;
            y1 = (fa + fb) >> 1;
            break;
        case 1:
            y0 = (fa + fb) >> 1;
            y1 = (fa - fb) >> 1;
            break;
        case 2:
            y0 = (fa - fb) >> 1;
            y1 = fa * fb >> 15;
            break;
        case 3:
            y0 = fa * fb >> 15;
            y1 = pf_serge_cross(fa, fb, o->q[1]);
            break;
        case 4:
            y0 = pf_serge_cross(fa, fb, o->q[1]);
            y1 = sine_at(v->pa + (uint32_t)fb * 0x8000u);
            break;
        case 5:
            y0 = sine_at(v->pa + (uint32_t)fb * 0x8000u);
            y1 = ((fa * fb >> 15) + ((fa + fb) >> 1)) >> 1;
            break;
        default:
            y0 = ((fa * fb >> 15) + ((fa + fb) >> 1)) >> 1;
            y1 = y0;
            break;
        }
        y = y0 + ((y1 - y0) * w >> 8);
        break;
    }
    case OSC_PHYLLO: {
        int32_t x = sine_at(v->pa), prev = x, s = 0;
        uint32_t k, n = o->u[0];
        for (k = 0; k < n; k++) {                /* each leaf folds; its output multiplies the next leaf's wave */
            int32_t g = 256 + (int32_t)k * 160 + (prev * o->q[2] >> 23);
            int32_t folded = pf_sine(clamp(x + o->q[0] + (int32_t)k * o->q[1], -49151, 49151), g);
            int32_t linked = pf_serge_cross(folded, prev, g);
            prev = folded + ((linked - folded) * o->q[2] >> 15); /* K4 morphs fold-only -> Serge multiplication */
            s += k + 1u == n ? prev * o->q[3] >> 15 : prev;   /* (the last leaf by its weight) */
        }
        y = clamp(s * o->q[4] >> 15, -32767, 32767);
        v->pa += cinc;
        break;
    }
    case OSC_ROOTD: {
        int32_t root = sine_at(v->pc), c = o->q[0] + pr_div32767((o->q[0] * root >> 15) * o->q[3]);
        int32_t x = sine_at(v->pa + (uint32_t)(sine_at(v->pa) * c));   /* the phase bent by itself */
        v->pc += cinc >> 1;                      /* (the root: an octave down) */
        y = pf_asym(x, x >= 0 ? o->q[1] : o->q[2], 0);
        {
            int32_t linked = pf_serge_cross(y, root, 256 + pr_div2k(o->q[0], 3));
            y += (int32_t)((int64_t)(linked - y) * o->q[3] >> 15); /* ROOT MOD opens a second-signal Serge path */
        }
        y = pr_sat(y + (y * o->q[4] >> 15) + (o->q[4] >> 4));
        v->pa += cinc;
        break;
    }
    case OSC_BLOOM: {
        int32_t x = sine_at(v->pa), s = x, acc = 0;
        uint32_t k, n = o->u[0];
        uint32_t phase_spread = (uint32_t)o->q[1] << 16;
        for (k = 0; k < n; k++) {                /* each bloom tier multiplies the preceding carrier by its own folded orbit */
            int32_t g = o->q[0] + (int32_t)k * 64;
            int32_t leaf = sine_at(v->pb + k * phase_spread);
            s = pf_serge_cross(s, leaf, g);
            acc += k + 1u == n ? s * o->q[2] >> 15 : s;   /* SPREAD changes phase only; the last tier by its weight */
        }
        y = clamp((acc * o->q[3] >> 15) + (x >> 2), -32767, 32767);
        v->pa += cinc;
        v->pb += o->u[1];
        break;
    }
    case OSC_CHEBY: {
        int16_t w[8];
        uint32_t n;
        int32_t x = sine_at(v->pa);             /* BLOOM morphs the Serge path, not the oscillator's input level */
        for (n = 0; n < 8u; n++)
            w[n] = (int16_t)pr_div3(o->q[n]);
        {
            int32_t base = pf_sine(clamp(pr_cheb(x, w, 8), -32767, 32767), o->q[8]);
            int32_t phase_partner = sine_at(v->pb + (uint32_t)(x * 0x4000));
            int32_t linked = pf_serge_cross(base, phase_partner, o->q[8]);
            y = base + ((linked - base) * o->q[9] >> 15); /* K4 blooms from polynomial fold to wave multiplication */
        y = clamp(y + (y >> 3), -32767, 32767); /* modest level trim: Chebyshev's weighted sum was below the other folios */
        }
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_RCHAOS: {
        int32_t a = sine_at(v->pa + (uint32_t)((int64_t)v->ms[2] * o->q[1]) * 4u), b = sine_at(v->pb);
        v->pa += pr_fm_step(cinc, b, o->q[0]);   /* signed mutual FM, bounded at Nyquist */
        v->pb += pr_fm_step(o->u[0], a, o->q[0]);
        y = (a + b) >> 1;
        {
            int32_t linked = pf_serge_cross(a, b, 256 + (o->q[0] >> 5));
            int32_t mix = clamp(o->q[0], 0, 32767);
            y += (linked - y) * mix >> 15;       /* mutual FM plus a true Serge product */
        }
        v->ms[2] = mo_smooth_q15(v->ms[2], y, clamp(o->q[2], 2000, 32767));
        y = v->ms[2];
        break;
    }
    case OSC_DUAL: {
        uint32_t was = v->pa;
        int32_t d = (int32_t)(v->pa - v->pb);
        uint32_t pd = (uint32_t)((int64_t)sine_at((uint32_t)d) * o->q[0]);   /* (their difference bends both) */
        int32_t a = sine_at(v->pa + pd + (uint32_t)((int64_t)v->ms[1] * o->q[2] * 2));
        int32_t b = sine_at(v->pb - pd + (uint32_t)((int64_t)v->ms[0] * o->q[2] * 2));
        v->ms[0] = a;
        v->ms[1] = b;
        v->pa += cinc;
        v->pb += o->u[0];
        if (v->pa < was && o->q[1])              /* SYNC: when A comes round, pull B toward A's phase */
            v->pb = pr_phase_pull(v->pb, v->pa, (uint32_t)o->q[1]);
        {
            int32_t carrier = (a + b) >> 1;
            int32_t linked = pf_serge_cross(a, b, 384 + (o->q[1] >> 2));
            y = carrier + ((linked - carrier) * o->q[2] >> 15);
        }
        break;
    }
    case OSC_ORBFM: {
        int32_t m = sine_at(v->pb + (uint32_t)(v->ms[0] * o->q[1])), idx = o->q[0];
        uint32_t ci = idx > 16384 ? pr_fm_step(cinc, m, idx - 16384) : cinc;
        /* The upper INDEX half adds signed frequency modulation; clamp the increment
           instead of letting a negative excursion wrap the unsigned phase step. */
        y = sine_at(v->pa + (uint32_t)(m * (idx < 16384 ? idx : 16384) >> 13) * 32768u);
        v->ms[0] = y;
        {
            int32_t linked = pf_serge_cross(y, m, 384 + (o->q[1] >> 2));
            y += (linked - y) * clamp(o->q[1], 0, 32767) >> 15;
        }
        v->pa += ci;
        v->pb += o->u[0];
        break;
    }
    case OSC_ZODIAC: {
        int32_t cs = sine_at(v->pa), cc = sine_at(v->pa + 0x40000000u), ms = sine_at(v->pb), mc = sine_at(v->pb + 0x40000000u);
        int32_t up = (cc * mc - cs * ms) >> 15, lo = (cc * mc + cs * ms) >> 15, ring, sb, am;   /* cos(a+b), cos(a-b) */
        ring = (up + lo) >> 1;                   /* (= cos a cos b: the ring) */
        sb = o->q[1] < 16384 ? lo + ((ring - lo) * (o->q[1] >> 1) >> 13) : ring + ((up - ring) * ((o->q[1] - 16384) >> 1) >> 13);
        am = (cc + (cc * mc >> 15)) >> 1;
        {
            /* Zodiac's ring/sideband surface becomes the carrier; the second
               orbit supplies an independent Serge modulator. K2 moves from
               the original sideband/AM blend into a dry-to-Serge morph. */
            int32_t carrier = sb + ((am - sb) >> 1);
            int32_t modulator = (ms + mc) >> 1;
            int32_t linked = pf_serge_cross(carrier, modulator, 256 + (o->q[0] >> 7));
            y = carrier + ((linked - carrier) * o->q[0] >> 15);
        }
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_VECTOR: {
        int32_t x = sine_at(v->pa) * o->q[1] >> 15;
        int32_t yb = sine_at(v->pb) * o->q[1] >> 15;
        /* Two moving coordinates trace the carrier surface. */
        int32_t inner = sine_at((uint32_t)(yb * o->q[0]) << 7) + o->q[2];
        int32_t carrier = sine_at(((uint32_t)(x * o->q[0]) << 7) + (uint32_t)inner * 0x8000u);
        /* The second orbit cuts across that surface: fold it, then multiply.
           K2 opens the cross-product; K3 raises the independent fold depth. */
        int32_t orbit = sine_at(v->pb + ((uint32_t)(x * o->q[0]) << 7) +
                                ((uint32_t)inner * 0x4000u));
        int32_t folded = pf_sine(orbit, 256 + (o->q[1] >> 5));
        int32_t linked = pf_serge_cross(carrier, folded, 256 + (o->q[0] >> 2));
        int32_t mix = (o->q[0] - 256) * 10;
        y = carrier + ((linked - carrier) * mix >> 15);
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_HFOLD: {
        int32_t s1 = sine_at(v->pa), c1 = sine_at(v->pa + 0x40000000u), c2 = c1;
        int32_t sp = 0, sn = s1, cp = 32767, cn = c1, t, g[3] = {0, 0, 0};
        uint32_t n, nm = o->u[0];
        for (n = 0; n < nm; n++) {               /* the partials: sin(nx) and cos(nx) by recursion, phase-offset */
            g[n < 4u ? 0 : n < 10u ? 1 : 2] += (sn * o->rc[n] + cn * o->rs[n]) >> 15;
            t = ((c2 * sn + 8192) >> 14) - sp;
            sp = sn;
            sn = t;                              /* (no clamps: the recursion stays within its rounding) */
            t = ((c2 * cn + 8192) >> 14) - cp;
            cp = cn;
            cn = t;
        }
        {
            int32_t a = pf_sine(clamp(g[0], -32767, 32767), o->q[0]);
            int32_t b = pf_sine(clamp(g[1] * 2, -32767, 32767), o->q[0]);
            int32_t c = pf_sine(clamp(g[2] * 3, -32767, 32767), o->q[0]);
            int32_t additive = pr_div3(a + b + c);
            int32_t ab = pf_serge_cross(a, b, o->q[0]);
            int32_t bc = pf_serge_cross(b, c, o->q[0]);
            int32_t linked = (ab + bc) >> 1;
            int32_t matrix = (o->q[0] - 256) * 10;
            y = additive + ((linked - additive) * matrix >> 15);
        }
        y = pf_sine(y, o->q[1]);                 /* K4 refolds the additive-to-multiplicative group matrix */
        v->pa += cinc;
        break;
    }
    case OSC_XMOD: {
        int32_t peer = xmod_neighbour(vid, i, o->u[0]);
        /* The immutable previous-block peer field avoids cross-core races. A private
           orbit keeps one-note playing alive when no neighbour is sounding. */
        int32_t feedback = v->ms[0], carrier, folded, linked;
        int32_t pm, drive = 256 + (o->q[0] >> 6);
        if (!peer)
            peer = sine_at(v->pb + o->u[0] * 0x13579BDFu);
        folded = pf_sine(peer, drive);
        switch (o->q[3]) {
        case 0: /* SERGE: peer phase-modulates A, then multiplies its folded return. */
            pm = (peer * o->q[0] >> 15) + (feedback * o->q[1] >> 15);
            carrier = sine_at(v->pa + (uint32_t)pm * 0x4000u);
            linked = pf_serge_cross(carrier, folded, drive);
            y = carrier + ((linked - carrier) >> 2);
            break;
        case 1: /* RING: the peer is an audio-rate multiplier, local return moves the carrier. */
            carrier = sine_at(v->pa + (uint32_t)((feedback * o->q[1] >> 15) * 0x4000));
            y = (carrier * folded) >> 15;
            break;
        case 2: /* THROUGH-ZERO PM: signed peer and local return bend the phase in opposite directions. */
            pm = (peer * o->q[0] >> 15) - (feedback * o->q[1] >> 15);
            carrier = sine_at(v->pa + (uint32_t)pm * 0x6000u);
            y = pf_serge_cross(carrier, folded, drive);
            break;
        default: /* RECIPROCAL: the previous B orbit also nudges A's phase; bounded delayed feedback. */
            pm = (peer * o->q[0] >> 15) + (feedback * o->q[1] >> 15);
            carrier = sine_at(v->pa + (uint32_t)pm * 0x4000u);
            y = carrier + ((pf_serge_cross(carrier, folded, drive) - carrier) >> 1);
            v->pb += cinc + (uint32_t)(((int64_t)pm * (int32_t)cinc) >> 17); /* unsigned phase wrap is intentional */
            break;
        }
        v->ms[0] = mo_smooth_q15(feedback, y, 4096 + (o->q[1] >> 2));
        v->ms[1] = mo_smooth_q15(v->ms[1], y, o->q[2]);
        y = v->ms[1];
        v->pa += cinc;
        if (o->q[3] != 3)
            v->pb += cinc + (cinc >> 1);
        break;
    }
    case OSC_MODAL: {
        uint32_t n;
        int32_t exc = 0, s = 0, prev = 0, products = 0;
        if (v->ms[17] > 0) {                     /* the pluck: a short burst, harder (brighter) with EXCITATION */
            exc = (int32_t)(lcg(&v->rnd) >> 17) - 16384;
            exc = (exc * (16 + o->q[1]) >> 7) + (v->ms[17] == 64 ? 20000 : 0);
            v->ms[17]--;
        }
        for (n = 0; n < 8u; n++) {               /* the modes: forward cascade plus one delayed sparse return */
            int32_t *y1 = &v->ms[2 * n], *y2 = &v->ms[2 * n + 1], yn;
            if (!o->rc[n] && !o->rs[n])
                continue;
            {
                /* ga is Q15 sine (|ga| <= 32767): its square fits signed 32-bit.
                 * q0 <= 9600 and q2 <= 4096, so both Q30 link coefficients
                 * fit too. Keep the wide multiply only for state x coefficient. */
                int64_t fw = (int64_t)prev * o->rc[8u + n], bk = n == 0u ? (int64_t)v->modal_return * o->rs[8u + n] : 0;
                int64_t forward = fw >= 0 ? fw >> 30 : -((-fw) >> 30);   /* (gains from the block's setup; towards 0) */
                int64_t back = bk >= 0 ? bk >> 30 : -((-bk) >> 30);
                /* (v0.4.7, the user: "the tone hangs like a frozen computer": >> 24 rounds down, so a mode never
                 * died out but settled into a buzz of its own (a fixed-point limit cycle), held for ever; rounded
                 * towards zero instead, every mode decays to silence) */
                int64_t acc = (int64_t)o->rc[n] * *y1 - (int64_t)o->rs[n] * *y2;
                yn = (int32_t)(acc >= 0 ? acc >> 24 : -((-acc) >> 24)) +
                     (exc * o->ga[n] >> 15) + (int32_t)forward + (int32_t)back;
            }
            yn = clamp(yn, -(1 << 20), 1 << 20);
            *y2 = *y1;
            *y1 = yn;
            if (n)
                products += pf_serge_cross(prev >> 5, yn >> 5, 384);
            prev = yn;
            s += mo_div_small(yn, n + 2u);
        }
        v->modal_return = (o->rc[7] || o->rs[7]) ? prev : 0; /* mode 7 only; clear the return above its frequency ceiling */
        y = clamp(s + (products >> 3), -32767, 32767);
        v->pa += cinc;
        break;
    }
    case OSC_FRACTAL: {
        uint32_t ph = v->pa, k, sc = 256;
        int32_t previous = sine_at(v->pa), sum = 0;
        for (k = 0; k < o->u[0]; k++) {
            /* Exact Q8 phase scaling without a 64-bit multiply; phase wraps naturally. */
            uint32_t scaled = ph * (sc >> 8) +
                             (ph >> 8) * (sc & 255u) +
                             (((ph & 255u) * (sc & 255u)) >> 8);
            int32_t orbit = sine_at(scaled);
            int32_t folded = pf_sine(orbit + (previous >> 2), 256 + (o->q[0] >> 3));
            int32_t partner = sine_at(ph + (uint32_t)(previous * 0x4000));
            int32_t linked = pf_serge_cross(folded, partner, 256 + (o->q[0] >> 2));
            int32_t mix = clamp(o->q[0] * 2, 0, 32767);
            int32_t level = folded + ((linked - folded) * mix >> 15);
            sum += level;
            /* Each level feeds both the next phase bend and its wave multiplication. */
            ph += (uint32_t)(level * o->q[0]) * 2u;
            previous = level;
            sc = sc * (uint32_t)o->q[1] >> 8;
        }
        y = mo_div_small(sum, o->u[0]);
        v->pa += cinc;
        break;
    }
    case OSC_HYDRO: {
        int32_t noise = (int32_t)(lcg(&v->rnd) >> 17) - 16384, src, r1, r2;
        v->ms[4] += (noise - v->ms[4]) >> 3;     /* (breath: a soft noise) */
        src = ((v->ms[4] * 2 + (sine_at(v->pa) >> 2)) * o->q[2]) >> 14;
        r1 = mo_svf(&v->ms[0], &v->ms[1], (src + (v->ms[3] * o->q[4] >> 15)) * o->q[3] >> 14, o->q[0], o->q[3]);
        r2 = mo_svf(&v->ms[2], &v->ms[3], (src + (v->ms[1] * o->q[4] >> 15)) * o->q[3] >> 14, o->q[1], o->q[3]);
        {
            int32_t body = pr_div2k((r1 + r2) * 3, 1);
            int32_t linked = pf_serge_cross(r1, r2, 384 + (o->q[4] >> 2));
            y = clamp(body + ((linked - body) * clamp(o->q[4], 0, 32767) >> 15), -32767, 32767);
        }
        v->pa += cinc;
        break;
    }
    case OSC_TUBE: {
        int16_t (*m)[TUBE_LEN] = tube_mem[vid];
        int32_t t[3], k, exc = (sine_at(v->pa) * o->q[2]) >> 15;
        if (v->ms[17] > 0) {                     /* (a burst at the start) */
            exc += (int32_t)(lcg(&v->rnd) >> 18) - 8192;
            v->ms[17]--;
        }
        for (k = 0; k < 3; k++) {
            t[k] = tube_rd(m[k], v->tw[k], (uint32_t)o->q[5 + k]);
            v->ms[k] += (t[k] - v->ms[k]) >> 2;  /* (the loss at each reflection: a low-pass) */
        }
        for (k = 0; k < 3; k++) {                /* each tube fed by the excitation, its own return, the others' */
            int32_t in = exc + (int32_t)(((int64_t)v->ms[k] * -o->q[1] + (int64_t)((v->ms[(k + 1) % 3] + v->ms[(k + 2) % 3]) >> 1) * o->q[0]) >> 15);
            m[k][v->tw[k]] = (int16_t)clamp(in, -32767, 32767);
            v->tw[k] = (uint16_t)((v->tw[k] + 1u) & (TUBE_LEN - 1u));
        }
        {
            int32_t body = clamp((t[0] + t[1] + t[2]) * 2, -32767, 32767);
            int32_t linked = (pf_serge_cross(t[0], t[1], 384) +
                              pf_serge_cross(t[1], t[2], 384)) >> 1;
            y = clamp(body + ((linked - body) * clamp(o->q[0], 0, 32767) >> 15), -32767, 32767);
        }
        v->pa += cinc;
        break;
    }
    case OSC_ANIMISTIC: {
        int32_t a = sine_at(v->pa + (uint32_t)((int64_t)v->ms[10] * o->q[0]));
        int32_t b = sine_at(v->pb);
        int32_t product = pf_serge_cross(a, b, 256 + pr_div2k(o->q[0], 3));
        int32_t bent = pf_asym(a + ((int64_t)b * o->q[1] >> 15), 1024 + o->q[0], 1024 + pr_div2k(o->q[0], 1));
        int32_t ret = pf_serge_cross(product, v->ms[11], 512 + pr_div2k(o->q[2], 3));
        v->ms[10] = mo_smooth_q15(v->ms[10], b, 9000);
        v->ms[11] = mo_smooth_q15(v->ms[11], bent, 6000 + pr_div2k(o->q[2], 2));
        v->pa += cinc;
        v->pb += o->u[0] + (uint32_t)((int64_t)a * o->q[1] * 8);
        y = clamp(pr_div3(bent + product + ret), -32767, 32767);
        break;
    }
    case OSC_TRIPTYCH: {
        int32_t a = sine_at(v->pa), b = sine_at(v->pb), c = sine_at(v->pc);
        int32_t ab = pf_serge_cross(a, b, 512 + pr_div6(o->q[0]));
        int32_t bc = pf_serge_cross(b, c, 512 + pr_div6(o->q[1]));
        int32_t ca = pf_serge_cross(c, a, 512 + pr_div6(o->q[2]));
        int32_t weave = pr_div3(ab + bc + ca);
        y = clamp(pr_div2k(((weave * (32767 - o->q[2]) + pr_div3(a + b + c) * o->q[2]) >> 15) * 5, 2), -32767, 32767);
        v->pa += cinc; v->pb += o->u[0]; v->pc += o->u[1];
        break;
    }
    case OSC_CASCADE: {
        int32_t x = sine_at(v->pa), prev = x, sum = 0;
        uint32_t n = o->u[0], k;
        for (k = 0; k < n; k++) {
            int32_t depth = o->q[0] + (int32_t)((int64_t)v->ms[12 + k] * o->q[1] >> 15);
            int32_t folded = pf_sine(clamp(prev + ((int64_t)v->ms[12 + k] * o->q[2] >> 15), -65534, 65534), depth);
            v->ms[12 + k] = mo_smooth_q15(v->ms[12 + k], folded, 3000 + pr_div3(o->q[1]));
            prev = clamp(folded + ((v->ms[12 + k] - folded) * o->q[2] >> 15), -32767, 32767);
            sum += k + 1u == n ? prev * o->q[3] >> 15 : prev;
        }
        v->pa += cinc;
        y = clamp(sum * o->q[4] >> 15, -32767, 32767);
        break;
    }
    case OSC_MEDICINE: {
        int32_t a = sine_at(v->pa), b = sine_at(v->pb), c = sine_at(v->pc);
        int32_t remedy = pf_sine(a, o->q[0]);
        int32_t tincture = pf_sine(b, 256 + (o->q[0] >> 1));
        int32_t vessel = pf_sine(c, 256 + (o->q[0] >> 2));
        int32_t first = pf_serge_cross(remedy, tincture, 384 + (o->q[0] >> 2));
        int32_t chain = pf_serge_cross(first, vessel, 384 + (o->q[0] >> 3));
        y = remedy + (int32_t)((int64_t)(chain - remedy) * o->q[1] >> 15);
        v->pa += cinc; v->pb += o->u[0]; v->pc += o->u[1];
        break;
    }
    case OSC_RELIGION: {
        int32_t a = sine_at(v->pa + (uint32_t)((int64_t)v->ms[0] * o->q[0] >> 15));
        int32_t b = sine_at(v->pb), c = sine_at(v->pc);
        int32_t choir = pf_sine(b + (int32_t)((int64_t)c * o->q[1] >> 15), o->q[1]);
        int32_t canon = (a + choir) >> 1;
        int32_t halo = pf_serge_cross(a, choir, 384 + (o->q[1] >> 2));
        int32_t ring = pf_serge_cross(halo, c, 512 + (o->q[1] >> 2));
        int32_t target = canon + (int32_t)((int64_t)(ring - canon) * o->q[2] >> 15);
        v->ms[0] = mo_smooth_q15(v->ms[0], target, 1800 + pr_div3(o->q[3]));
        y = clamp(target + (int32_t)((int64_t)v->ms[0] * o->q[3] >> 15), -32767, 32767);
        v->pa += cinc; v->pb += o->u[0]; v->pc += o->u[1];
        break;
    }
    case OSC_MPULSE: {
        uint32_t was = v->pc;
        int32_t x1, x2, ex = 0;
        if (v->ms[17] > 0) {                     /* (a note starts with a pulse) */
            v->ms[17] = 0;
            v->ms[6] = 600;
        }
        v->pc += o->u[0];                        /* the orbit: x = sin t (the crossing at its middle) */
        x1 = sine_at(v->pc);
        x2 = sine_at(v->pc * 2u + o->u[1]);      /* (the eight's other loop, its phase by PHASE) */
        if ((was >> 31) != (v->pc >> 31))        /* crossing the middle: a pulse */
            v->ms[6] = 600;
        if (v->ms[6] > 0) {
            ex = ((int32_t)(lcg(&v->rnd) >> 17) - 16384) * o->q[2] >> 15;
            v->ms[6]--;
        }
        {
            int32_t a = mo_svf(&v->ms[0], &v->ms[1], (ex + (sine_at(v->pa) * (x1 > 0 ? x1 : 0) >> 16)) * o->q[3] >> 14, o->q[0], o->q[3]);
            int32_t b = mo_svf(&v->ms[2], &v->ms[3], ((x2 > 0 ? ex : 0) + (sine_at(v->pb) * (x2 > 0 ? x2 : 0) >> 16)) * o->q[3] >> 14, o->q[1], o->q[3]);
            int32_t body = (a + b) >> 1;
            int32_t linked = pf_serge_cross(a, b, 384);
            y = clamp(body + (linked >> 2), -32767, 32767);
        }
        v->pa += cinc;
        v->pb += mo_mul(cinc, 6144u);
        break;
    }
    case OSC_SERGE_TRIPLEX: {
        int32_t a = sine_at(v->pa), b = sine_at(v->pb), c = sine_at(v->pc);
        int32_t ab = pf_buchla(a + (b * o->q[0] >> 15), o->q[1]);
        int32_t bc = pf_serge_cross(b, c, o->q[1]);
        int32_t ca = pf_serge_cross(c, a, o->q[1]);
        int32_t m = o->q[2] >> 8, f = o->q[2] & 255, y0, y1;
        /* As in the complex matrix, evaluate only the selected relationship and
           its interpolation neighbour. The nested third product is only needed
           at the upper end of the morph. */
        switch (m) {
        case 0:
            y0 = pr_div3(ab + bc + ca);
            y1 = pf_serge_cross(ab, bc, o->q[1]);
            break;
        case 1:
            y0 = pf_serge_cross(ab, bc, o->q[1]);
            y1 = pr_div2k(ab - bc + ca, 1);
            break;
        case 2:
            y0 = pr_div2k(ab - bc + ca, 1);
            y1 = pf_serge_cross(pf_serge_cross(ab, bc, o->q[1]), ca, o->q[1]);
            break;
        default:
            y0 = pf_serge_cross(pf_serge_cross(ab, bc, o->q[1]), ca, o->q[1]);
            y1 = y0;
            break;
        }
        y = y0 + ((y1 - y0) * f >> 8);
        v->pa += cinc;
        v->pb += pr_fm_step(o->u[0], a, o->q[0]);
        v->pc += pr_fm_step(o->u[1], b, o->q[0] >> 1);
        break;
    }
    case OSC_SERGE_MIRROR: {
        int32_t a = sine_at(v->pa), b = pr_saw(v->pb, o->u[0]);
        int32_t phase = (uint32_t)(v->pa + (uint32_t)((int64_t)b * o->q[1] * 65536 >> 15));
        int32_t folded = pf_sine(a + (b >> 1), o->q[0]);
        int32_t mirrored = pf_sine(pr_tri((uint32_t)phase), o->q[0] + pr_div2k(o->q[1], 1));
        y = folded + ((mirrored - folded) * o->q[2] >> 15);
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_SERGE_SLOPE: {
        int32_t slope = pr_saw(v->pb, o->u[0]);
        uint16_t width = (uint16_t)clamp(o->q[0] + (int32_t)((int64_t)slope * o->q[2] >> 16), 1024, 31744);
        int32_t pulse = pr_pulse(v->pa, cinc, width);
        int32_t folded = pf_buchla(slope + (pulse >> 1), o->q[1]);
        int32_t crossed = pf_serge_cross(pulse, folded, o->q[1]);
        y = pulse + (int32_t)((int64_t)(crossed - pulse) * o->q[2] >> 15);
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_SERGE_WAVEMULT: {
        int32_t a = sine_at(v->pa), b = sine_at(v->pb), x, mult;
        uint32_t k;
        mult = pf_serge_cross(a, b, o->q[1]);
        x = a + (int32_t)((int64_t)mult * o->q[0] >> 15);
        for (k = 0; k < o->u[1]; k++) {
            int32_t shaped = pf_sine(x + (b >> (k + 2u)), o->q[1] + (int32_t)k * 192);
            int32_t next = pf_serge_cross(shaped, b, o->q[1]);
            int32_t nx = shaped + (int32_t)((int64_t)(next - shaped) * o->q[0] >> 16);
            x = k + 1u == o->u[1] ? x + ((nx - x) * o->q[2] >> 15) : nx;   /* (the last stage by its weight) */
            b = (b + (shaped >> 1)) >> 1;
        }
        y = clamp(x, -32767, 32767);
        v->pa += cinc;
        v->pb += o->u[0];
        break;
    }
    case OSC_SERGE_TRIPLE: {
        int16_t (*m)[TUBE_LEN] = tube_mem[vid];   /* (vid: no pointer division, a hardware divide, every sample) */
        int32_t t[3], shaped[3], exc, sum = 0;
        uint32_t k;
        int32_t pulse = pr_pulse(v->pa, cinc, (uint16_t)o->q[3]);
        /* The two PolyBLEP edges become a short bipolar excitation. The three
           resonators share TUBE's 3 x 1024 pool, not a second memory allocation. */
        exc = (pulse - v->ms[3]) >> 3;
        v->ms[3] = pulse;
        for (k = 0; k < 3u; k++) {
            t[k] = tube_rd(m[k], v->tw[k], (uint32_t)o->q[5 + k]);
            shaped[k] = pf_sine(t[k], o->q[1]);
            sum += t[k];
        }
        for (k = 0; k < 3u; k++) {
            uint32_t next = k == 2u ? 0u : k + 1u, far = k == 0u ? 2u : k - 1u;
            int32_t cross = (shaped[next] * t[far]) >> 15;
            int32_t in = exc + (t[k] * o->q[2] >> 15) + (cross * o->q[0] >> 15);
            m[k][v->tw[k]] = (int16_t)clamp(in, -32767, 32767);
            v->tw[k] = (uint16_t)((v->tw[k] + 1u) & (TUBE_LEN - 1u));
        }
        /* Reciprocal multiply replaces /3; the three delay lengths form a
           harmonic / ratio / golden-ratio chord that folds back on itself. */
        y = clamp(((sum * 10923) >> 15) + (pulse >> 2), -32767, 32767);
        v->pa += cinc;
        break;
    }
    case OSC_SERGE_RUNG: {
        uint32_t ph = v->pa, next = ph + cinc;
        uint32_t lfsr = (uint32_t)v->ms[0] & 0xFFFFu;
        int32_t rung, pulse, carrier, partner, folded;
        /* Clock a 16-bit maximal-length rungler only on the rising master edge.
           The second oscillator supplies the inserted bit; no random-number call,
           division, table walk or additional per-voice memory is needed. */
        if (!(ph & 0x80000000u) && (next & 0x80000000u)) {
            uint32_t insert = v->pb >> 31;
            uint32_t fb = ((lfsr >> 15) ^ (lfsr >> 13) ^ (lfsr >> 12) ^ (lfsr >> 10) ^ insert) & 1u;
            lfsr = ((lfsr << 1) | fb) & 0xFFFFu;
            if (!lfsr) lfsr = 0xACE1u;
            v->ms[0] = (int32_t)lfsr;
        }
        rung = (int32_t)(lfsr & 0xFFFFu) - 32768;
        pulse = pr_pulse(ph, cinc, (uint16_t)o->q[2]);  /* both edges receive PolyBLEP */
        partner = sine_at(v->pb);
        carrier = clamp(pulse + (rung * o->q[0] >> 15), -65534, 65534);
        folded = pf_sine(carrier, o->q[1]);
        /* The ladder bitstream cross-multiplies the independent clock. A single
           Serge stage gives a wide range without stacking expensive folders. */
        y = folded + ((pf_serge_cross(folded, partner, o->q[1]) - folded) * o->q[0] >> 15);
        v->pa = next;
        v->pb += o->u[0];
        break;
    }
    default:
        break;
    }
    /* Bring the quieter physical/relational folios up without hard clipping. */
    switch (blk.ch->osc) {
    case OSC_ZODIAC:  y = pr_sat(pr_div2k(y * 302, 8)); break;
    case OSC_HYDRO:   y = pr_sat(pr_div2k(y * 340, 8)); break;
    case OSC_TUBE:    y = pr_sat(pr_div2k(y * 1500, 8)); break;
    case OSC_MPULSE:  y = pr_sat(pr_div2k(y * 390, 8)); break;
    case OSC_ANIMISTIC:y = pr_sat(pr_div2k(y * 410, 8)); break;
    case OSC_TRIPTYCH:y = pr_sat(pr_div2k(y * 450, 8)); break;
    case OSC_CASCADE: y = pr_sat(pr_div2k(y * 290, 8)); break;
    case OSC_MEDICINE: y = pr_sat(pr_div2k(y * 300, 8)); break;
    case OSC_RELIGION: y = pr_sat(pr_div2k(y * 400, 8)); break;
    default: break;
    }
    return y;
}
