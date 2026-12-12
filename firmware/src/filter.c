/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the filter, eight worlds after the bathing pages (the user's design, 8 Dec), and the ORGANISM layer
 * that makes oscillator and filter one body. Included by synth.c before voice_render.
 * Folio references follow docs/VOYNICH_FOLIO_SELECTION.md (and the schermvergelijking PDF).
 *
 *   1 LIVING (f75r)      a state-variable filter (Simper's, zero-delay feedback): K1 CUTOFF (the flow), K2 RESONANCE
 *                        (the pressure; at the top the basin sings), K3 MODE (low-pass -> band-pass -> high-pass),
 *                        K4 ENV (the ADSR opens it, up to four octaves)
 *   2 PIPE (f79r)        two pipes, comb resonators a fifth apart tracking the note: K1 TUNE (-2 .. +2 octaves),
 *                        K2 FEEDBACK (64: none; below: hollow, negative; above: ringing), K3 COUPLING (pipe into pipe),
 *                        K4 DAMP (how dark the reflections)  [was f82v; TUBE NETWORK oscillator keeps f82v]
 *   3 CASCADE (f76v)     four reservoirs in series (one-pole low-passes, a little feedback round them): K1 CUTOFF,
 *                        K2 SPREAD (the stages' cutoffs apart, an octave each at the top), K3 ENV, K4 ORDER (1 .. 4
 *                        stages, gliding)  [was f79r]
 *   4 FORMANT (f75v)     three band-passes at a vowel's formants: K1 VOWEL (A E I O U), K2 SIZE (the formants
 *                        shifted, 0.6 .. 1.6), K3 MOTION (the vowel wanders, each voice its own way), K4 Q  [was f76v]
 *   5 COLLECTIVE (f84r)  one shared field on the voices' sum (core 0): a resonator for each voice at a harmonic of its
 *                        note, coupled in a ring: K1 HARMONIC (1 2 3 4 5 6 8), K2 RESONANCE, K3 COUPLING, K4 MIX
 *   ORGANISM (per voice, any world): filter B, a band-pass at a harmonic of the note, beside the world's filter A.
 *                        K1 FEEDBACK  the filtered sound back to the source: into the oscillator's frequency (FM;
 *                                     HERBARIUM and ASTRA keep their own phases: there only into the filter) and
 *                                     into the filters' input
 *                        K2 VCM       the oscillator drives B's frequency at audio rate, and multiplies B's input
 *                        K3 CROSS     A <-> B: B into A's input, A moving B's frequency
 *                        K4 HARMONIC  B at harmonic 1 .. 8 of the note
 *                        Every loop bounded (clamps, a soft curve at the end); all zero: bypassed.
 * Per voice state in voice_t fl[], fph, pw; the pipes' lines in .pool; COLLECTIVE's state here (core 0 only). */

enum { FW_OFF, FW_LIVING, FW_PIPE, FW_CASCADE, FW_FORMANT, FW_COLLECTIVE,
       FW_OILS, FW_OINTMENTS, FW_SMOKE, NFW };
static const char *const FW_NAME[NFW] = {"FILTER OFF", "LIVING FILTER", "PIPE RESONATOR", "CASCADING FILTER",
                                         "ORGANIC FORMANT", "COLLECTIVE RESONANCE", "OILS", "OINTMENTS", "SMOKE"};
static const char *const FW_KNOB[NFW][4] = {   /* (the knobs' names, shown while one turns) */
    {"CUTOFF", "RESONANCE", "MODE", "ENV"}, {"CUTOFF", "RESONANCE", "MODE", "ENV"}, {"TUNE", "FEEDBACK", "COUPLING", "DAMP"},
    {"CUTOFF", "SPREAD", "ENV", "ORDER"}, {"VOWEL", "SIZE", "MOTION", "Q"}, {"HARMONIC", "RESONANCE", "COUPLING", "MIX"},
    {"VISCOSITY", "HEAT", "INFUSION", "FLOW"}, {"BODY", "TACK", "SMEAR", "MELT"}, {"ASH", "PLUME", "DRIFT", "DENSITY"}};
#define PIPE_LEN 1024u
static int16_t pipe_mem[NVOICE][2][PIPE_LEN] __attribute__((section(".pool"), aligned(4)));

/* Simper's SVF, a block's coefficients (Q15; k Q14) */
typedef struct { int32_t a1, a2, a3, k; } svfc_t;
/* tan(pi f / fs), Q14, for inc = k 2^21 (k 0 .. SVF_TAN_N - 1: up to 1.5e9, ~15 kHz), made once (synth.c
 * tables_init) by the formula below; between the points linear (v0.3.5: a lookup in place of a division) */
#define SVF_TAN_N 718u
static uint16_t svf_tan[SVF_TAN_N + 1u];
static int32_t svf_tan_calc(uint32_t inc)
{
    return sine_at(inc >> 1) * 16384 / sine_at((inc >> 1) + 0x40000000u);
}
static void svf_tan_init(void)
{
    uint32_t k;
    for (k = 0; k <= SVF_TAN_N; k++)
        svf_tan[k] = (uint16_t)clamp(svf_tan_calc(k << 21), 0, 65535);
}
static void svf_coef(svfc_t *c, uint32_t inc, int32_t kq14)   /* inc: 2^32 f / fs; k = 1/Q, Q14 (328 .. 32768) */
{
    int32_t g, den;
    uint32_t i;
    if (inc > 1500000000u)                       /* (~15 kHz at most) */
        inc = 1500000000u;
    if (inc < 20000u)
        inc = 20000u;
    i = inc >> 21;                               /* tan(pi f / fs), Q14: the table, between its points linear */
    g = svf_tan[i] ? svf_tan[i] + (int32_t)(((svf_tan[i + 1u] - svf_tan[i]) * (int32_t)((inc >> 5) & 0xFFFFu)) >> 16)
                   : svf_tan_calc(inc);          /* (not made yet: tests calling before synth_init) */
    den = 16384 + (g * (g + kq14) >> 14);
    c->a1 = (1 << 29) / den;
    c->a2 = g * c->a1 >> 14;
    c->a3 = g * c->a2 >> 14;
    c->k = kq14;
}
/* one sample; s[0], s[1] the state; out: lp, bp, hp */
static inline void svf_tick(const svfc_t *c, int32_t *s, int32_t x, int32_t *lp, int32_t *bp, int32_t *hp)
{
    int32_t v3 = x - s[1], v1, v2;
    v1 = (int32_t)(((int64_t)c->a1 * s[0] + (int64_t)c->a2 * v3) >> 15);
    v2 = s[1] + (int32_t)(((int64_t)c->a2 * s[0] + (int64_t)c->a3 * v3) >> 15);
    s[0] = clamp(2 * v1 - s[0], -(1 << 20), 1 << 20);
    s[1] = clamp(2 * v2 - s[1], -(1 << 20), 1 << 20);
    *lp = v2;
    *bp = v1;
    *hp = x - (int32_t)((int64_t)c->k * v1 >> 14) - v2;
}
/* a frequency between notes: note in 1/256 semitones, 0 .. 127 */
static uint32_t fl_inc(int32_t n8)
{
    int32_t n = clamp(n8, 0, 127 * 256 - 1), i = n >> 8, f = n & 255;
    return NOTE_INC[i] + (uint32_t)(((uint64_t)(NOTE_INC[i + 1] - NOTE_INC[i]) * (uint32_t)f) >> 8);
}
static const uint16_t VOWEL[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410},
                                     {300, 870, 2240}};   /* A E I O U, Hz */

typedef struct {
    uint32_t w;                                  /* the world (FW_*; COLLECTIVE: none per voice) */
    svfc_t c[4];
    int32_t mode, gain, G[4], ord, res;          /* LIVING's mode; CASCADE's one-pole gains, order (x 256), feedback */
    uint32_t pl[2];                              /* PIPE: the two lengths, samples x 256 */
    int32_t fb, coup, damp, in_g;
    int32_t og;                                  /* ORGANISM on */
    int32_t ofb, ovcm, ocross, ofb0, oq, omix;   /* its feedback, VCM, cross (Q15), B's frequency (Q15 2 sin), damping */
} filt_t;

/* once a block, the voice's filter (on the core that renders it) */
static void filter_setup(voice_t *v, filt_t *f)
{
    uint32_t f0 = (uint32_t)clamp((int32_t)(sys.filt[0] & 127u) + blk.mod[6], 0, 127),   /* (the matrix moves A and B) */
             f1 = (uint32_t)clamp((int32_t)(sys.filt[1] & 127u) + blk.mod[7], 0, 127);
    int32_t k1 = slope_knob(f0, SL_FILT_A), k2 = slope_knob(f1, SL_FILT_B), k3 = sys.filt[2] & 127u,
            k4 = sys.filt[3] & 127u, k1q = slope_knob_q8(f0, SL_FILT_A);   /* (the SLOPE moves A and B) */
    int32_t env = v->env >> 9;                   /* (0 .. 32767) */
    uint32_t j;
    f->w = blk.filt_world;
    switch (f->w) {
    case FW_LIVING: {
        int32_t n8 = (16 << 8) + pr_div127((int32_t)(k1q * 104)) + (pr_div127((int32_t)(env * k4 * 48)) >> 7);   /* (k1 fine: no steps as it moves) */
        svf_coef(&f->c[0], fl_inc(n8), 32768 - k2 * 255);   /* (k 2 .. ~0.02: at the top it sings) */
        f->mode = pr_div127((int32_t)(k3 * 2 * 256));            /* 0 LP .. 256 BP .. 512 HP */
        break;
    }
    case FW_PIPE: {
        int32_t n = clamp((int32_t)v->note + (k1 - 64) * 24 / 64, 0, 119), t;
        uint32_t mx = (PIPE_LEN - 4u) << 8, L;
        for (t = 0; t < 2; t++) {
            uint32_t inc = NOTE_INC[n + (t ? 7 : 0)] >> 8;
            L = 0xFFFFFFFFu / (inc ? inc : 1u);
            while (L > mx)                       /* (too low for the pipe: an octave up) */
                L >>= 1;
            f->pl[t] = L < 512u ? 512u : L;
        }
        f->fb = (k2 - 64) * 31700 / 64;          /* -0.97 .. +0.97 */
        t = f->fb < 0 ? -f->fb : f->fb;
        f->coup = pr_div127((int32_t)(k3 * (32100 - t)));        /* (feedback and coupling together under 1) */
        f->damp = 4000 + (127 - k4) * 220;
        f->in_g = 32767 - t - f->coup + 3000;    /* (the input as much as the loop gives back: the level even) */
        break;
    }
    case FW_CASCADE: {
        int32_t n8 = (16 << 8) + pr_div127((int32_t)(k1 * (104 << 8))) + (pr_div127((int32_t)(env * k3 * 48)) >> 7);
        for (j = 0; j < 4u; j++) {
            uint32_t inc = fl_inc(n8 + pr_div127((int32_t)((int32_t)j * k2 * (12 << 8))));
            int32_t g = sine_at((inc > 1500000000u ? 1500000000u : inc) >> 1) * 16384 /
                        sine_at(((inc > 1500000000u ? 1500000000u : inc) >> 1) + 0x40000000u);
            f->G[j] = g * 32768 / (16384 + g);   /* g / (1 + g), Q15 */
        }
        f->ord = pr_div127((int32_t)(k4 * 3 * 256));             /* 0 .. 768: 1 .. 4 stages */
        f->res = 6000 + k4 * 60;                 /* (a little feedback round them, more with more stages) */
        break;
    }
    case FW_FORMANT: {
        int32_t pos, i0, fr, sz = 154 + pr_div127((int32_t)(k2 * 256));   /* SIZE 0.6 .. 1.6 (x 256) */
        v->fph += 20000000u + (uint32_t)k3 * 600000u + (uint32_t)(v - voice) * 3000000u;
        pos = pr_div127((int32_t)(k1 * 4 * 256)) + (sine_at(v->fph) * k3 >> 13);   /* (MOTION: the vowel wanders) */
        pos = clamp(pos, 0, 4 * 256 - 1);
        i0 = pos >> 8;
        fr = pos & 255;
        for (j = 0; j < 3u; j++) {
            int32_t hz = VOWEL[i0][j] + ((VOWEL[i0 + 1 < 5 ? i0 + 1 : 4][j] - VOWEL[i0][j]) * fr >> 8);
            hz = hz * sz >> 8;
            svf_coef(&f->c[j], (uint32_t)hz * 97353u, 8000 - k4 * 55);   /* (k 0.5 .. ~0.07) */
        }
        break;
    }
    case FW_OILS: {
        /* f88r: a slow infusion through two glass vessels. Viscosity lowers the
         * base frequency; heat adds lift and pressure; infusion blends one or
         * two smooth stages; flow gives the liquid a very slow independent drift. */
        int32_t n8 = (92 << 8) - pr_div127((int32_t)(k1 * (66 << 8))) + pr_div127((int32_t)(k2 * (12 << 8)));
        int32_t wander;
        v->fph += 8000000u + (uint32_t)k4 * 160000u + (uint32_t)(v - voice) * 1300000u;
        wander = (int32_t)((int64_t)sine_at(v->fph) * (pr_div127((int32_t)(k4 * (4 << 8)))) >> 15);
        n8 = clamp(n8 + wander, 18 << 8, 112 << 8);
        svf_coef(&f->c[0], fl_inc(n8), 25000 - k2 * 125);
        svf_coef(&f->c[1], fl_inc(clamp(n8 + (1 << 8) + pr_div127((int32_t)(k2 * (5 << 8))), 18 << 8, 118 << 8)),
                 27000 - k2 * 135);
        f->mode = pr_div127((int32_t)(k3 * 256));
        break;
    }
    case FW_OINTMENTS: {
        /* f99r: a dense, slow-moving reservoir. BODY sets its depth, TACK its
         * resonance, SMEAR the memory of the previous layer, MELT opens it and
         * gently compresses its thick edge. */
        int32_t n8 = (20 << 8) + pr_div127((int32_t)(k1 * (76 << 8))) + pr_div127((int32_t)(k4 * (14 << 8)));
        svf_coef(&f->c[0], fl_inc(n8), 28000 - k2 * 160);
        f->mode = pr_div127((int32_t)(k3 * 256));
        f->res = 24000 - k3 * 150;              /* slow one-pole memory: 0.73 .. 0.15 */
        f->gain = k4 * 180;                     /* bounded soft-knee amount */
        break;
    }
    case FW_SMOKE: {
        /* f89r: three diffuse bands drift independently through a shared plume.
         * ASH sets the centre, PLUME the spread, DRIFT the wandering, DENSITY
         * both narrows the bands and raises the spectral return. */
        int32_t centre = (30 << 8) + pr_div127((int32_t)(k1 * (58 << 8)));
        int32_t spread = (1 << 8) + pr_div127((int32_t)(k2 * (14 << 8)));
        int32_t wander;
        v->fph += 11000000u + (uint32_t)k3 * 310000u + (uint32_t)(v - voice) * 2100000u;
        wander = (int32_t)((int64_t)sine_at(v->fph) * (pr_div127((int32_t)(k3 * (7 << 8)))) >> 15);
        for (j = 0; j < 3u; j++) {
            int32_t offset = ((int32_t)j - 1) * spread;
            uint32_t phase = v->fph + (uint32_t)j * 0x55555555u;
            int32_t local = (int32_t)((int64_t)sine_at(phase) * (pr_div127((int32_t)(k3 * (2 << 8)))) >> 15);
            int32_t n8 = clamp(centre + offset + wander + local, 16 << 8, 112 << 8);
            svf_coef(&f->c[j], fl_inc(n8), 18000 - k4 * 65);
        }
        f->mode = 5000 + k4 * 210;              /* Q15, a little dry to almost all plume */
        break;
    }
    default:
        break;
    }
    /* ORGANISM */
    {
        int32_t o1 = slope_knob(sys.org[0], SL_ORGAN), o2 = sys.org[1] & 127u, o3 = sys.org[2] & 127u, h = 1 + pr_div127((int32_t)((sys.org[3] & 127u) * 7));
        uint32_t inc = v->inc * (uint32_t)h;
        f->og = o1 || o2 || o3;
        f->ofb = o1 * 150;                       /* (up to ~0.58) */
        f->ovcm = o2 * 200;
        f->ocross = clamp(o3 * 200 + blk.mod[8] * 180, 0, 32767);
        if (inc > 0x30000000u)                   /* (B under ~fs/8: the Chamberlin form stays stable) */
            inc = 0x30000000u;
        f->ofb0 = sine_at(inc >> 1) * 2;         /* 2 sin(pi f / fs), Q15 */
        f->oq = 3000;                            /* (B's damping: a narrow band) */
        f->omix = (o2 + o3) * 129;               /* (B heard as much as it takes part) */
    }
}

static inline int32_t pipe_rd(const int16_t *m, uint32_t w, uint32_t dq8)
{
    uint32_t d = dq8 >> 8, fr = dq8 & 255u, i0 = (w - d) & (PIPE_LEN - 1u), i1 = (w - d - 1u) & (PIPE_LEN - 1u);
    return m[i0] + ((m[i1] - m[i0]) * (int32_t)fr >> 8);
}

/* filter A: the world's filter on one sample (fl[] its state) */
static inline int32_t filter_a(voice_t *v, const filt_t *f, int32_t x, uint32_t vid)
{
    int32_t lp, bp, hp, y = x;
    switch (f->w) {
    case FW_LIVING:
        svf_tick(&f->c[0], &v->fl[0], x, &lp, &bp, &hp);
        bp = (int32_t)((int64_t)bp * f->c[0].k >> 14) + (bp >> 3);   /* (band-pass: unity at its peak) */
        y = f->mode < 256 ? lp + ((bp - lp) * f->mode >> 8) : bp + ((hp - bp) * (f->mode - 256) >> 8);
        break;
    case FW_PIPE: {
        int16_t (*m)[PIPE_LEN] = pipe_mem[vid];
        int32_t r0 = pipe_rd(m[0], v->pw, f->pl[0]), r1 = pipe_rd(m[1], v->pw, f->pl[1]), w0, w1, xi;
        v->fl[0] += (int32_t)((int64_t)(r0 - v->fl[0]) * f->damp >> 15);   /* (the reflections darkened) */
        v->fl[1] += (int32_t)((int64_t)(r1 - v->fl[1]) * f->damp >> 15);
        xi = x * f->in_g >> 15;
        w0 = xi + (int32_t)(((int64_t)v->fl[0] * f->fb + (int64_t)v->fl[1] * f->coup) >> 15);
        w1 = xi + (int32_t)(((int64_t)v->fl[1] * f->fb + (int64_t)v->fl[0] * f->coup) >> 15);
        m[0][v->pw] = (int16_t)clamp(w0, -32767, 32767);
        m[1][v->pw] = (int16_t)clamp(w1, -32767, 32767);
        v->pw = (uint16_t)((v->pw + 1u) & (PIPE_LEN - 1u));
        y = pr_div5((w0 + w1) * 4);                  /* (level with the dry: FILTER OFF) */
        break;
    }
    case FW_CASCADE: {
        int32_t s[5], j, in = x - (int32_t)((int64_t)v->fl[8] * f->res >> 15), o, fr;
        s[0] = pr_sat(in);
        for (j = 0; j < 4; j++) {                /* one-pole low-passes (zero-delay): v = (x - z) G; y = v + z */
            int32_t vv = (int32_t)((int64_t)(s[j] - v->fl[j]) * f->G[j] >> 15);
            s[j + 1] = vv + v->fl[j];
            v->fl[j] = clamp(s[j + 1] + vv, -(1 << 20), 1 << 20);
        }
        o = f->ord >> 8;
        fr = f->ord & 255;
        y = s[o + 1] + (o < 3 ? (s[o + 2] - s[o + 1]) * fr >> 8 : 0);
        v->fl[8] = y;
        break;
    }
    case FW_FORMANT: {
        static const int32_t G[3] = {32767, 20000, 12000};
        int32_t j, acc = 0;
        for (j = 0; j < 3; j++) {
            svf_tick(&f->c[j], &v->fl[2 * j], x, &lp, &bp, &hp);
            acc += (int32_t)((int64_t)bp * f->c[j].k >> 14) * G[j] >> 15;   /* (each at unity at its peak) */
        }
        y = pr_div2k(acc * 5, 1);                         /* (level with the dry) */
        break;
    }
    case FW_OILS: {
        int32_t lp0, bp0, hp0, lp1, bp1, hp1;
        svf_tick(&f->c[0], &v->fl[0], x, &lp0, &bp0, &hp0);
        svf_tick(&f->c[1], &v->fl[2], lp0, &lp1, &bp1, &hp1);
        (void)bp0; (void)hp0; (void)bp1; (void)hp1;
        y = lp0 + (int32_t)((int64_t)(lp1 - lp0) * f->mode >> 8);
        break;
    }
    case FW_OINTMENTS: {
        int32_t sticky, ay, bend;
        svf_tick(&f->c[0], &v->fl[0], x, &lp, &bp, &hp);
        (void)hp;
        v->fl[4] += (int32_t)((int64_t)(lp - v->fl[4]) * f->res >> 15);
        sticky = lp + (int32_t)((int64_t)(v->fl[4] - lp) * f->mode >> 8);
        sticky += (int32_t)((int64_t)bp * (f->mode >> 2) >> 15);
        sticky = clamp(sticky, -49151, 49151);
        ay = sticky < 0 ? -sticky : sticky;
        bend = ay * f->gain >> 15;              /* Q15 polynomial soft knee: no per-sample division */
        y = sticky - (sticky * bend >> 15);
        break;
    }
    case FW_SMOKE: {
        int32_t j, bands = 0;
        static const int32_t weight[3] = {8192, 16384, 8192};
        for (j = 0; j < 3; j++) {
            svf_tick(&f->c[j], &v->fl[2 * j], x, &lp, &bp, &hp);
            (void)lp; (void)hp;
            bands += (int32_t)((int64_t)bp * f->c[j].k >> 14) * weight[j] >> 15;
        }
        y = x + (int32_t)((int64_t)(bands - x) * f->mode >> 15);
        break;
    }
    default:
        break;
    }
    return y;
}

/* the organism round filter A: B beside it, the oscillator in B's frequency, A and B in each other, the sound back.
 * Returns the voice's sample; *fm: the frequency change for the oscillator's next sample (Q15 of its increment) */
static inline int32_t filter_voice(voice_t *v, const filt_t *f, int32_t c, int32_t *fm, uint32_t vid)
{
    int32_t in = c, ya, y;
    if (!f->og) {
        *fm = 0;
        return f->w && f->w != FW_COLLECTIVE ? clamp(filter_a(v, f, c, vid), -32767, 32767) : c;
    }
    in += (int32_t)((int64_t)v->fl[12] * f->ofb >> 16);   /* the sound back into the filters */
    in += (int32_t)((int64_t)v->fl[11] * f->ocross >> 16);   /* B into A */
    ya = f->w && f->w != FW_COLLECTIVE ? filter_a(v, f, clamp(in, -49151, 49151), vid) : in;
    ya = clamp(ya, -49151, 49151);
    {   /* B: a Chamberlin band-pass, its frequency moved by the oscillator (VCM) and by A (CROSS) */
        int32_t mod = (int32_t)(((int64_t)c * f->ovcm + (int64_t)ya * f->ocross) >> 15);
        int32_t fq = f->ofb0 + (int32_t)((int64_t)f->ofb0 * clamp(mod, -26000, 60000) >> 15), hp, bin;
        fq = clamp(fq, 60, 26000);
        bin = c + pr_div32767((int32_t)((int64_t)c * v->fl[11] >> 15) * f->ovcm);   /* (VCM: wave multiplication) */
        v->fl[9] = clamp(v->fl[9] + (int32_t)((int64_t)fq * v->fl[10] >> 15), -(1 << 18), 1 << 18);
        hp = bin - v->fl[9] - (int32_t)((int64_t)f->oq * v->fl[10] >> 15);
        v->fl[10] = clamp(v->fl[10] + (int32_t)((int64_t)fq * hp >> 15), -(1 << 18), 1 << 18);
        v->fl[11] = clamp((int32_t)((int64_t)v->fl[10] * f->oq >> 15) * 3, -49151, 49151);   /* (its level, normed) */
    }
    y = pr_sat(ya + (int32_t)((int64_t)v->fl[11] * f->omix >> 15));
    v->fl[12] = y;
    *fm = (int32_t)((int64_t)y * f->ofb >> 16);   /* (up to ~+-0.29 of the frequency) */
    return y;
}

/* COLLECTIVE RESONANCE: the shared field on the voices' sum (core 0, after both cores' voices) */
static int32_t coll_s[NVOICE][2], coll_y[NVOICE];
static svfc_t coll_c[NVOICE];
static void filter_collective(int32_t *l, int32_t *r, uint32_t n)
{
    static const uint8_t HARM[7] = {1, 2, 3, 4, 5, 6, 8};
    int32_t k1 = slope_knob(sys.filt[0], SL_FILT_A), k2 = slope_knob(sys.filt[1], SL_FILT_B), k3 = sys.filt[2] & 127u,
            mix = (sys.filt[3] & 127u) * 258;
    int32_t coup = k3 * 120;
    uint32_t k, i, h = HARM[k1 * 7 / 128];
    if (blk.filt_world != FW_COLLECTIVE)
        return;
    for (k = 0; k < NVOICE; k++)                 /* each sounding voice tunes its resonator (silent: it keeps its note) */
        if (voice[k].stage != ST_OFF || !coll_c[k].a1) {
            uint64_t inc = (uint64_t)NOTE_INC[voice[k].stage != ST_OFF ? voice[k].note : 48u + k * 5u] * h;
            svf_coef(&coll_c[k], inc > 1500000000u ? 1500000000u : (uint32_t)inc, 4000 - k2 * 30);
        }
    for (i = 0; i < n; i++) {
        int32_t m = (l[i] + r[i]) >> 2, sl = 0, sr = 0, lp, bp, hp;
        {
            uint32_t prev = NVOICE - 1u;
            for (k = 0; k < NVOICE; k++) {       /* the ring: each fed by the sum and the one before it */
            int32_t x = m + (int32_t)((int64_t)coll_y[prev] * coup >> 15);
            svf_tick(&coll_c[k], coll_s[k], clamp(x, -(1 << 18), 1 << 18), &lp, &bp, &hp);
            coll_y[k] = clamp((int32_t)((int64_t)bp * coll_c[k].k >> 14), -(1 << 18), 1 << 18);
            if (k & 1u)
                sr += coll_y[k];
            else
                sl += coll_y[k];
            prev = k;
            }
        }
        sl *= 3;                                 /* (the field level with the dry) */
        sr *= 3;
        l[i] += (int32_t)((int64_t)(sl - l[i]) * mix >> 15);
        r[i] += (int32_t)((int64_t)(sr - r[i]) * mix >> 15);
    }
}

static void filter_reset(void)                   /* (synth_kill) */
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++) {
        coll_s[k][0] = coll_s[k][1] = coll_y[k] = 0;
        coll_c[k].a1 = 0;
    }
}
static void filter_clear(voice_t *v)             /* a voice from silence (note on, synth_kill) */
{
    uint32_t j, t;
    for (j = 0; j < 16u; j++)
        v->fl[j] = 0;
    v->fph = 0;
    v->pw = 0;
    for (t = 0; t < 2u; t++)
        for (j = 0; j < PIPE_LEN; j++)
            pipe_mem[v - voice][t][j] = 0;
}
