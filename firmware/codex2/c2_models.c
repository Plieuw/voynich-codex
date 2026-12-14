/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: BRON, the twelve models. Each renders a block of a voice into o[] (Q15, around +-8000 before its trim).
 * A model works out its gains once a block (targets) and glides v->g[] to them a sample at a time (G_BEGIN / G_STEP /
 * G_END); everything else it needs per block (steps, coefficients, the modal bank) it sets once a block from the
 * smoothed knobs. Families: SNAAR ROSETTA HARP; ADEM TUBE HYDROPHONE; SLAG MODAL MEMBRANE; GOLF BALNEA ORBIT FOLD
 * ZODIAC; SPECTRUM HERBARIUM ASTRA */

const char *const C2_MODEL_NAME[C2_NMODEL] = {"ROSETTA", "HARP", "TUBE", "HYDROPHONE", "MODAL", "MEMBRANE", "BALNEA",
                                              "ORBIT", "FOLD", "ZODIAC", "HERBARIUM", "ASTRA"};
const char *const C2_KNOB_NAME[C2_NMODEL][4] = {
    {"POSITION", "DECAY", "BRIGHT", "STIFF"},    /* ROSETTA: a struck string, sixteen modes */
    {"DECAY", "BRIGHT", "POSITION", "HARDNESS"}, /* HARP: a plucked string (Karplus-Strong) */
    {"BREATH", "REED", "NOISE", "BELL"},         /* TUBE: a reed on a bore */
    {"RATE", "SIZE", "SPREAD", "RISE"},          /* HYDROPHONE: bubbles round the note */
    {"MATERIAL", "DECAY", "HARDNESS", "POSITION"},   /* MODAL: bar, bell, plate, glass */
    {"TENSION", "DECAY", "HARDNESS", "SNARE"},   /* MEMBRANE: a drum's skin */
    {"MORPH", "SYNC", "CROSS", "BEND"},          /* BALNEA: a morphing wave and its soft-synced partner */
    {"RATIO", "INDEX", "FEEDBACK", "DRIFT"},     /* ORBIT: two operators, harmonic */
    {"FOLD", "SYMMETRY", "HARMONIC", "COLOUR"},  /* FOLD: a sine folder */
    {"SCALE", "RING", "STEP RATE", "GLIDE"},     /* ZODIAC: a ring modulator walking a scale on the tempo */
    {"REACH", "WIND", "SEQ DEPTH", "STEP RATE"}, /* HERBARIUM: six rays, stretched by the last notes */
    {"SERIES", "ENTROPY", "DRIFT", "SUB"}};      /* ASTRA: a jittered clock's staircase */

static inline int32_t c2_clamp(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline uint32_t c2_lcg(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s; }
static inline int32_t c2_noise(uint32_t *s) { return (int32_t)(c2_lcg(s) >> 16) - 32768; }
static inline int32_t c2_sin(uint32_t ph)        /* Q15 */
{
    uint32_t i = ph >> 22, f = (ph >> 7) & 0x7FFFu;
    int32_t a = C2_SINE[i], b = C2_SINE[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 15);
}
static inline int32_t c2_cos(uint32_t ph) { return c2_sin(ph + 0x40000000u); }
static inline int32_t kq(uint32_t k) { return (c2.ks[k & 3u] >> 8) * 258 >> 8; }   /* a knob, Q15 */
static inline int32_t kn(uint32_t k) { return c2.ks[k & 3u] >> 16; }               /* a knob, 0..127 */
static inline uint32_t c2_mul_inc(uint32_t inc, uint32_t q12)   /* a step x a ratio (Q12); past half the rate: 0 */
{
    uint64_t p = (uint64_t)inc * q12 >> 12;
    return p >= 0x70000000u ? 0u : (uint32_t)p;
}
/* towards zero: a resonator's state never hangs on a last bit */
static inline int32_t c2_tz(int64_t acc, uint32_t sh) { return (int32_t)((acc + (acc < 0 ? ((int64_t)1 << sh) - 1 : 0)) >> sh); }

/* the glide: G_BEGIN(t) with the block's targets t[], G_STEP once a sample, G_END at the block's end */
#define G_BEGIN(t, cnt) int32_t gs_[C2_NG]; { uint32_t q_; for (q_ = 0; q_ < (cnt); q_++) gs_[q_] = ((t)[q_] - v->g[q_]) >> 5; }
#define G_STEP(cnt) { uint32_t q_; for (q_ = 0; q_ < (cnt); q_++) v->g[q_] += gs_[q_]; }
#define G_END(t, cnt) { uint32_t q_; for (q_ = 0; q_ < (cnt); q_++) v->g[q_] = (t)[q_]; }

/* the polyBLEP of a jump h that came d (Q16 of a sample) before this sample: the sample before and this one mended
 * (the model's output runs a sample late for it) */
static inline void c2_blep(int32_t *prev, int32_t *cur, int32_t h, uint32_t d)
{
    int32_t a = (int32_t)(d >> 1), b = 32768 - a;       /* d and 1 - d, Q15 */
    *prev += (int32_t)((int64_t)h * ((a * a) >> 15) >> 16);   /* + h d^2 / 2 */
    *cur -= (int32_t)((int64_t)h * ((b * b) >> 15) >> 16);    /* - h (1 - d)^2 / 2 */
}

/* ------------------------------------------------------------------ the modal bank (ROSETTA MODAL MEMBRANE) --- */
/* a mode k: ratio rq[k] (Q12) of the note, amplitude a[k] (Q15), its decay index dk (0..127 Q8, the higher modes
 * shorter by slope per mode); 2 r cos w and r^2 in Q29, the input weighted by sin w so every mode rings alike */
static void bank_setup(c2_voice_t *v, const uint32_t *rq, const int32_t *a, uint32_t nm, int32_t dk, int32_t slope)
{
    uint32_t k;
    for (k = 0; k < C2_NMODE; k++) {
        uint32_t inc = k < nm ? c2_mul_inc(v->inc, rq[k]) : 0u;
        int32_t d = c2_clamp((dk - slope * (int32_t)k) >> 8, 0, 127);
        uint32_t r = C2_DECAY_R[d];
        if (!inc || !a[k]) {
            v->mx[k] = 0;
            v->mb[k] = (int32_t)(((int64_t)r * c2_cos(inc)) >> 15);   /* (silent modes still decay what they hold) */
            v->mr[k] = (int32_t)((int64_t)r * r >> 31);
            continue;
        }
        v->mb[k] = (int32_t)(((int64_t)r * c2_cos(inc)) >> 15);
        v->mr[k] = (int32_t)((int64_t)r * r >> 31);
        v->mx[k] = (a[k] * c2_sin(inc)) >> 15;
    }
}
static inline int32_t bank_run(c2_voice_t *v, int32_t x, uint32_t nm)
{
    uint32_t k;
    int32_t sum = 0;
    for (k = 0; k < nm; k++) {
        int32_t y = c2_tz((int64_t)v->mb[k] * v->y1[k] - (int64_t)v->mr[k] * v->y2[k], 29) + ((v->mx[k] * x) >> 15);
        v->y2[k] = v->y1[k];
        v->y1[k] = y;
        sum += y;
    }
    return sum;
}
/* the mallet: a half sine of a width from HARDNESS (s[0] its phase, s[1] its step; set at the note's start), a
 * little noise when hard */
static inline int32_t mallet(c2_voice_t *v, int32_t hard)
{
    uint32_t ph = (uint32_t)v->s[0];
    int32_t x;
    if (ph >= 0x80000000u)
        return 0;
    x = c2_sin(ph) + ((c2_noise(&v->rnd) * hard) >> 16);
    v->s[0] = (int32_t)(ph + (uint32_t)v->s[1]);
    if ((uint32_t)v->s[0] < ph)
        v->s[0] = (int32_t)0x80000000u;
    return x >> 3;
}

/* the mallet is a share of the period, so it gives a low note more: levelled by the note, 2^((note - 60) / 12)
 * (Q12, between 1/16 and 16) */
static int32_t pitch_comp(uint32_t note)
{
    static const uint16_t F[12] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732};
    int32_t d = (int32_t)note - 60, oct = d >= 0 ? d / 12 : -((11 - d) / 12);   /* (at a note's start only) */
    int32_t g = F[d - oct * 12];
    g = oct >= 0 ? g << oct : g >> -oct;
    return c2_clamp(g, 256, 65535);
}

static void m_rosetta(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t pc = v->s[15];                       /* (pitch_comp, set at the note's start) */
    uint32_t rq[C2_NMODE];          /* (on the stack: two cores render at once) */
    int32_t a[C2_NMODE];
    uint32_t k, i, pos = 0x0800u + (uint32_t)kq(0) * 3u;   /* POSITION: 1/16 .. ~1/2 along (a phase, Q16) */
    int32_t stiff = kq(3) >> 6;                  /* STIFF: inharmonicity B (Q20) */
    for (k = 0; k < C2_NMODE; k++) {
        uint32_t m = k + 1u;
        rq[k] = m * 4096u + ((m * m * m * (uint32_t)stiff) >> 9);
        a[k] = c2_sin(m * pos << 15) * 2;        /* sin(pi m pos): the modes the strike point leaves */
        a[k] = a[k] < 0 ? -a[k] : a[k];
        a[k] = (a[k] * (int32_t)(4096u / m)) >> 12;   /* (block rate) */
    }
    bank_setup(v, rq, a, C2_NMODE, kn(1) << 8, (127 - kn(2)) << 2);
    for (i = 0; i < n; i++)
        o[i] = (int32_t)(((int64_t)(bank_run(v, mallet(v, 0), C2_NMODE) >> 3) * pc) >> 12);
}

static void m_modal(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t pc = v->s[15];                       /* (pitch_comp, set at the note's start) */
    static const uint32_t SET[4][8] = {          /* ratios Q12: free bar, bell, plate, glass */
        {4096, 11288, 22135, 36590, 54641, 76350, 101622, 130540},
        {2048, 4096, 4846, 6169, 8192, 10297, 10903, 12333},
        {4096, 6472, 9175, 10854, 12943, 14664, 16957, 18309},
        {4096, 9503, 16384, 25395, 36454, 49152, 63898, 80282}};
    uint32_t rq[C2_NMODE];          /* (on the stack: two cores render at once) */
    int32_t a[C2_NMODE];
    int32_t mat = kq(0) * 3, w;                  /* MATERIAL: between the four */
    uint32_t s = (uint32_t)mat >> 15, k, i, pos = 0x1000u + (uint32_t)kq(3) * 2u;
    w = mat & 32767;
    if (s >= 3u) { s = 2u; w = 32767; }
    for (k = 0; k < C2_NMODE; k++) {
        if (k < 8u) {
            rq[k] = (uint32_t)((int32_t)SET[s][k] + (int32_t)((((int64_t)SET[s + 1u][k] - (int64_t)SET[s][k]) * w) >> 15));
            a[k] = c2_sin((uint32_t)(k + 1u) * pos << 15);
            a[k] = (a[k] < 0 ? -a[k] : a[k]) + 4000;
            a[k] = a[k] * 2 / (int32_t)(k + 2u);
        } else {
            rq[k] = 0;
            a[k] = 0;
        }
    }
    bank_setup(v, rq, a, 8u, kn(1) << 8, 180);
    for (i = 0; i < n; i++)
        o[i] = (int32_t)(((int64_t)(bank_run(v, mallet(v, kq(2)), 8u) >> 2) * pc) >> 12);
}

static void m_membrane(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t pc = v->s[15];                       /* (pitch_comp, set at the note's start) */
    static const uint16_t BES[12] = {4096, 6529, 8749, 9404, 10867, 11952, 12927, 14340, 14746, 14958, 16630, 17015};
    uint32_t rq[C2_NMODE];          /* (on the stack: two cores render at once) */
    int32_t a[C2_NMODE];
    uint32_t k, i;
    int32_t drop = v->s[4], sn;                  /* TENSION: the skin starts high and settles (s[4], Q12) */
    for (k = 0; k < C2_NMODE; k++) {
        rq[k] = k < 12u ? (uint32_t)((int32_t)BES[k] + ((int32_t)BES[k] * drop >> 12)) : 0u;
        a[k] = k < 12u ? 26000 / (int32_t)(k + 1u) : 0;
    }
    v->s[4] = drop - (drop >> 3);                /* (~30 ms) */
    bank_setup(v, rq, a, 12u, kn(1) << 8, 300);
    sn = kq(3);
    for (i = 0; i < n; i++) {
        int32_t x = mallet(v, kq(2)), y = (int32_t)(((int64_t)(bank_run(v, x, 12u) >> 2) * pc) >> 12), nz;
        nz = c2_noise(&v->rnd);                  /* SNARE: a noise that fades with its own envelope (s[5]) */
        v->s[6] += (nz - v->s[6]) >> 2;
        nz -= v->s[6];                           /* (its highs) */
        v->s[5] -= v->s[5] >> 11;
        o[i] = y + (int32_t)((int64_t)nz * ((v->s[5] >> 8) * sn >> 15) >> 16);
    }
}

/* ------------------------------------------------------------------------- the delay line (HARP, TUBE) --- */
static inline int32_t dl_read(c2_voice_t *v, uint32_t lq8)   /* lq8 samples back (Q8), linear */
{
    uint32_t p = (v->dw << 8) - lq8, i = p >> 8, f = p & 255u;
    int32_t a = v->dl[i & (C2_DL - 1u)], b = v->dl[(i + 1u) & (C2_DL - 1u)];
    return a + (((b - a) * (int32_t)f) >> 8);
}
static inline void dl_write(c2_voice_t *v, int32_t x)
{
    v->dl[v->dw & (C2_DL - 1u)] = (int16_t)c2_clamp(x, -32767, 32767);
    v->dw++;
}
static uint32_t period_q8(uint32_t inc)          /* 2^32 / inc samples, Q8 (block rate: a 32-bit division) */
{
    uint32_t d = inc >> 8;
    uint32_t p = d ? 0xFFFFFFFFu / d : 0xFFFFFFFFu;
    return p > ((C2_DL - 4u) << 8) ? (C2_DL - 4u) << 8 : p;
}

static void m_harp(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t bright = 6000 + (kq(1) >> 1) + (kq(1) >> 2);   /* BRIGHT: the loop's low-pass (Q15) */
    int32_t fb = 32000 + (int32_t)((kn(0) * 760) >> 7);    /* DECAY: the loop's gain, ~0.977 .. ~0.9995 */
    uint32_t i, lq = period_q8(v->inc);
    lq -= (uint32_t)((32767 - bright) >> 8);     /* (the low-pass's half sample of delay, taken off) */
    fb = fb > 32750 ? 32750 : fb;
    for (i = 0; i < n; i++) {
        int32_t x = dl_read(v, lq), y;
        y = v->s[0] + (((x - v->s[0]) * bright) >> 15);
        v->s[0] = y;
        dl_write(v, (y * fb) >> 15);
        o[i] = x >> 1;
    }
}
static void harp_start(c2_voice_t *v)           /* the pluck: a period of shaped noise, its position combed in */
{
    uint32_t L = period_q8(v->inc) >> 8, i, P, hard = (uint32_t)kq(3);
    int32_t lp = 0;
    for (i = 0; i < C2_DL; i++)
        v->dl[i] = 0;
    v->dw = C2_DL;
    for (i = 0; i < L; i++) {                    /* (written where the loop reads first) */
        lp += ((c2_noise(&v->rnd) - lp) * (int32_t)(3000u + (hard >> 1))) >> 15;
        v->dl[(v->dw - L + i) & (C2_DL - 1u)] = (int16_t)c2_clamp(lp * 3, -32767, 32767);
    }
    P = (L * (uint32_t)(8 + kn(2) * 3 / 8)) >> 7;   /* POSITION: 1/16 .. ~3/8 of the string */
    for (i = L; i-- > P && P;)
        v->dl[(v->dw - L + i) & (C2_DL - 1u)] = (int16_t)c2_clamp(
            ((int32_t)v->dl[(v->dw - L + i) & (C2_DL - 1u)] - v->dl[(v->dw - L + i - P) & (C2_DL - 1u)]) >> 1, -32767, 32767);
    v->s[0] = 0;
}

static void m_tube(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t tg[3], slope = -9000 - kq(1) / 3, off = 22000;
    uint32_t i, lq = period_q8(v->inc) >> 1;     /* (a closed bore: half the period) */
    int32_t bell = 9000 + (kq(3) >> 1);
    tg[0] = 9000 + kq(0) / 3;                    /* BREATH */
    tg[1] = kq(2) >> 3;                          /* NOISE */
    tg[2] = 0;
    G_BEGIN(tg, 2)
    for (i = 0; i < n; i++) {
        int32_t press, back, diff, refl, x;
        G_STEP(2)
        if (v->s[1] < 32767) v->s[1] += 64;      /* (the breath's own onset, ~12 ms) */
        press = ((v->g[0] + ((c2_noise(&v->rnd) * v->g[1]) >> 15)) * v->s[1]) >> 15;
        back = dl_read(v, lq);
        v->s[0] += ((back - v->s[0]) * bell) >> 15;   /* BELL: the reflection's low-pass */
        diff = -((v->s[0] * 31130) >> 15) - press;
        refl = c2_clamp(off + ((slope * diff) >> 15), -32767, 32767);
        x = press + ((diff * refl) >> 15);
        dl_write(v, x);
        o[i] = back >> 1;
    }
    G_END(tg, 2)
}

static void m_hydro(c2_voice_t *v, int32_t *o, uint32_t n)
{
    uint32_t i, b, rate = (uint32_t)kq(0) * 2u + 40u, spread = (uint32_t)kq(2);
    int32_t decay = 9 + (kn(1) >> 4);            /* SIZE: longer bubbles (a shift) and lower */
    uint32_t rise = (uint32_t)kq(3) >> 5;        /* RISE: the bubble's pitch climbs (Minnaert) */
    for (i = 0; i < n; i++) {
        int32_t sum = 0;
        if ((c2_lcg(&v->rnd) >> 16) < rate) {   /* a new bubble, in the quietest place */
            uint32_t q = 0, r = c2_lcg(&v->rnd) >> 17;
            for (b = 1; b < C2_NB; b++)
                if (v->ba[b] < v->ba[q]) q = b;
            v->bi[q] = c2_mul_inc(v->inc, 4096u - (uint32_t)(kn(1) << 4) + ((r * spread) >> 15 >> 2));
            v->ba[q] = 20000 + (int32_t)(r >> 3);
            v->ph[q] = 0;
        }
        for (b = 0; b < C2_NB; b++) {
            if (v->ba[b] <= 0)
                continue;
            v->ph[b] += v->bi[b];
            v->bi[b] += (v->bi[b] >> 16) * rise;
            if (v->bi[b] >= 0x70000000u) v->ba[b] = 0;
            sum += (c2_sin(v->ph[b]) * v->ba[b]) >> 15;
            v->ba[b] -= (v->ba[b] >> decay) + 1;
        }
        o[i] = sum >> 1;
    }
}

/* ------------------------------------------------------------------------------------------- GOLF --- */
static void m_balnea(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t tg[4], m = kq(0) * 2, prev = v->s[0], bend = kq(3);
    uint32_t i, ratio = 4096u + (uint32_t)kq(1) * 3u / 8u, inc2, rcp;   /* SYNC: the partner 1 .. 4 x */
    inc2 = c2_mul_inc(v->inc, ratio);
    rcp = v->inc >> 16 ? 0xFFFFu / (v->inc >> 16) : 0u;   /* (block rate: the saw's fall, where in the sample) */
    tg[0] = m < 32767 ? 32767 - m : 0;           /* MORPH: sine .. triangle .. saw, the weights */
    tg[1] = m < 32767 ? m : 65534 - m;
    tg[2] = m < 32767 ? 0 : m - 32767;
    tg[3] = kq(2);                               /* CROSS: the first .. its partner */
    G_BEGIN(tg, 4)
    for (i = 0; i < n; i++) {
        uint32_t was = v->ph[0], ph;
        int32_t sine, tri, saw, b, w, cur;
        G_STEP(4)
        v->ph[0] += v->inc;
        ph = v->ph[0] + ((uint32_t)(c2_sin(v->ph[0]) * bend) << 1u);   /* BEND: the phase bent by itself */
        sine = c2_sin(ph);
        tri = ph < 0x40000000u ? (int32_t)(ph >> 15) : ph < 0xC0000000u ? 65536 - (int32_t)(ph >> 15)
                                                                          : (int32_t)(ph >> 15) - 131072;
        tri = c2_clamp(tri, -32767, 32767);
        saw = (int32_t)(v->ph[0] >> 16) - 32768;
        cur = (int32_t)(((int64_t)sine * v->g[0] + (int64_t)tri * v->g[1] + (int64_t)saw * v->g[2]) >> 15);
        if (v->ph[0] < was) {
            uint32_t d = (v->ph[0] >> 16) * rcp;
            if (v->g[2])                         /* (the saw's fall: mended) */
                c2_blep(&prev, &cur, -(int32_t)(((int64_t)65535 * v->g[2]) >> 15), d > 65535u ? 65535u : d);
            v->ph[1] = 0;                        /* the partner restarts with the first ... */
        }
        v->ph[1] += inc2;
        w = 32767 - c2_cos(v->ph[0]);            /* ... softly: windowed by where the first is (no jump) */
        b = (c2_sin(v->ph[1]) * (w >> 1)) >> 15;
        o[i] = (prev + (int32_t)(((int64_t)(b - prev) * v->g[3]) >> 15)) >> 1;
        prev = cur;
    }
    v->s[0] = prev;
    G_END(tg, 4)
}

static void m_orbit(c2_voice_t *v, int32_t *o, uint32_t n)
{
    static const uint16_t RATIO[8] = {2048, 4096, 8192, 12288, 16384, 20480, 24576, 28672};   /* 1/2 1 2 3 4 5 6 7 */
    int32_t tg[2];
    uint32_t i, rm = c2_mul_inc(v->inc, RATIO[kn(0) >> 4]), drift;
    tg[0] = kq(1) >> 1;                          /* INDEX: up to ~2.5 radians */
    tg[1] = kq(2) >> 2;                          /* FEEDBACK */
    drift = (uint32_t)kq(3) >> 4;                /* DRIFT: the modulator off by a few cents, beating */
    rm += (rm >> 16) * drift >> 4;
    G_BEGIN(tg, 2)
    for (i = 0; i < n; i++) {
        int32_t m;
        G_STEP(2)
        v->ph[1] += rm;
        m = c2_sin(v->ph[1] + (uint32_t)(v->s[0] * v->g[1] >> 2));
        v->s[0] = m;
        v->ph[0] += v->inc;
        o[i] = c2_sin(v->ph[0] + (uint32_t)((m * v->g[0]) >> 1)) >> 1;
    }
    G_END(tg, 2)
}

static void m_fold(c2_voice_t *v, int32_t *o, uint32_t n)
{
    int32_t tg[4];
    uint32_t i;
    tg[0] = 256 + (kq(0) >> 4);                  /* FOLD: x 1 .. ~9 (Q8) */
    tg[1] = (kq(1) - 16384) * 2;                /* SYMMETRY: a bias (a phase, Q15 of a quarter turn) */
    tg[2] = kq(2) >> 1;                          /* HARMONIC: the octave in the source */
    tg[3] = 4000 + (kq(3) >> 1) + (kq(3) >> 2);  /* COLOUR: the folded sound's low-pass */
    G_BEGIN(tg, 4)
    for (i = 0; i < n; i++) {
        int32_t x, y;
        uint32_t ph;
        G_STEP(4)
        v->ph[0] += v->inc;
        x = c2_sin(v->ph[0]) + ((c2_sin(v->ph[0] << 1) * v->g[2]) >> 15);
        ph = (uint32_t)((int32_t)(((int64_t)x * v->g[0]) >> 8) + v->g[1]) << 15;
        y = c2_sin(ph);
        v->s[0] += ((y - v->s[0]) * v->g[3]) >> 15;
        o[i] = v->s[0] >> 1;
    }
    G_END(tg, 4)
}

static void m_zodiac(c2_voice_t *v, int32_t *o, uint32_t n)
{
    static const uint16_t SCALES[4][8] = {       /* ratios Q12 of the scale's steps (pentatonic, major, minor, harmonics) */
        {4096, 4608, 5120, 6144, 6827, 8192, 9216, 10240},
        {4096, 4608, 5120, 5461, 6144, 6827, 7680, 8192},
        {4096, 4608, 4915, 5461, 6144, 6554, 7373, 8192},
        {4096, 8192, 12288, 16384, 20480, 24576, 28672, 32768}};
    static const uint8_t PER[4] = {1, 2, 4, 8};
    int32_t tg[1];
    uint32_t i, sc = (uint32_t)kn(0) >> 5, per = PER[kn(2) >> 5], step, target, glide;
    step = (c2.beats * per + (uint32_t)(((uint64_t)c2.beat * per) >> 32)) & 7u;
    step = (step * 5u + (uint32_t)v->note) & 7u;   /* (the walk: by fifths through the steps, from the note) */
    target = c2_mul_inc(v->inc, SCALES[sc][step]);
    glide = 14u - ((uint32_t)kn(3) >> 4);        /* GLIDE: the modulator slides to the next step */
    if (!v->s[1]) v->s[1] = (int32_t)target;
    tg[0] = kq(1);                               /* RING: AM .. ring */
    G_BEGIN(tg, 1)
    for (i = 0; i < n; i++) {
        int32_t c, m;
        G_STEP(1)
        v->s[1] += ((int32_t)target - v->s[1]) >> glide;
        v->ph[1] += (uint32_t)v->s[1];
        v->ph[0] += v->inc;
        c = c2_sin(v->ph[0]);
        m = c2_sin(v->ph[1]);                    /* AM: (1 + m) / 2; ring: m; between them by RING */
        m = 16384 + (m >> 1) + (int32_t)(((int64_t)((m >> 1) - 16384) * v->g[0]) >> 15);
        o[i] = (c * m) >> 16;
    }
    G_END(tg, 1)
}

/* ---------------------------------------------------------------------------------------- SPECTRUM --- */
static void m_herbarium(c2_voice_t *v, int32_t *o, uint32_t n)
{
    static const uint16_t STRETCH[25] = {0, 244, 503, 777, 1066, 1373, 1697, 2041, 2405, 2789, 3196, 3627, 4096,
                                         4579, 5102, 5649, 6229, 6843, 7493, 8182, 8912, 9686, 10506, 11374, 12288};
    static const uint8_t PER[3] = {1, 2, 4};
    int32_t sway[6], tg[7], a = 32767, reach = 12000 + (kq(0) >> 1) + (kq(0) >> 3), s_seq = 4096, low = 127, k;
    uint32_t i, per = PER[kn(3) * 3 >> 7], st, wind = (uint32_t)kq(1) >> 7;
    for (k = 0; k < (int32_t)c2.nmem; k++)
        if (c2.mem[k] < low) low = c2.mem[k];
    if (c2.nmem) {                               /* the step's note against the lowest of the last four */
        st = (c2.beats * per + (uint32_t)(((uint64_t)c2.beat * per) >> 32)) % c2.nmem;
        s_seq = STRETCH[c2_clamp(c2.mem[st] - low, 0, 24)];
        s_seq = s_seq ? s_seq : 4096;
    }
    for (k = 0; k < 6; k++) {                    /* REACH: how far the rays carry (a tilt) */
        tg[k] = a;
        a = (a * reach) >> 15;
    }
    tg[6] = 4096 + (((s_seq - 4096) * kq(2)) >> 15);   /* SEQ DEPTH: harmonic (1) .. the sequence's stretch */
    v->ph[3] += 6000u * n;                       /* WIND: each ray sways at its own slow rate (once a block) */
    for (k = 0; k < 6; k++)
        sway[k] = (c2_sin(v->ph[3] * (uint32_t)(k + 1)) * (int32_t)wind) >> 15;
    G_BEGIN(tg, 7)
    for (i = 0; i < n; i++) {
        int32_t sum = 0;
        uint32_t d = (uint32_t)(((uint64_t)v->inc * (uint32_t)v->g[6]) >> 12);
        G_STEP(7)
        for (k = 0; k < 6; k++) {
            uint32_t ik = v->inc + d * (uint32_t)k;
            ik += (uint32_t)(sway[k] * (int32_t)(ik >> 20));
            if (ik >= 0x70000000u) break;
            v->s[k] = (int32_t)((uint32_t)v->s[k] + ik);   /* (a phase: wraps, unsigned) */
            sum += (c2_sin((uint32_t)v->s[k]) * v->g[k]) >> 15;
        }
        o[i] = sum >> 2;
    }
    G_END(tg, 7)
}

static void m_astra(c2_voice_t *v, int32_t *o, uint32_t n)
{
    uint32_t D = 2u + ((uint32_t)kn(0) >> 1), base, i, rcp;
    int32_t h, prev = v->s[2], ent = kq(1) >> 2, drift = kq(2) >> 6, sub = kq(3);
    while (D > 2u && (uint64_t)v->inc * D >= 0x70000000u)
        D--;
    base = v->inc * D;
    h = (int32_t)(65534u / (D - 1u));            /* (block rate) */
    rcp = base >> 16 ? 0xFFFFu / (base >> 16) : 0u;
    v->s[3] += (c2_noise(&v->rnd) * drift) >> 15;    /* DRIFT: the clock's rate wanders a little */
    v->s[3] -= v->s[3] >> 6;
    for (i = 0; i < n; i++) {
        uint32_t was = (uint32_t)v->ph[0];
        int32_t cur, lv;
        v->ph[0] += (uint32_t)v->s[0] ? (uint32_t)v->s[0] : base;
        lv = -32767 + v->s[1] * h;
        cur = lv;
        if (v->ph[0] < was) {                    /* a tick: a step up, or back to the bottom */
            int32_t jump;
            uint32_t d;
            v->s[1] = v->s[1] + 1 >= (int32_t)D ? 0 : v->s[1] + 1;
            jump = (-32767 + v->s[1] * h) - lv;
            cur = lv + jump;
            d = (v->ph[0] >> 16) * rcp;
            c2_blep(&prev, &cur, jump, d > 65535u ? 65535u : d);
            v->s[0] = (int32_t)(base + (uint32_t)((int32_t)((base >> 16) * (uint32_t)(c2_noise(&v->rnd) * ent >> 15)) + ((int32_t)(base >> 16) * v->s[3] >> 4)));   /* ENTROPY */
        }
        v->ph[1] += v->inc >> 1;                 /* SUB: an octave under, round */
        o[i] = ((prev * (32767 - (sub >> 1))) >> 16) + ((c2_sin(v->ph[1]) * (sub >> 1)) >> 16);
        prev = cur;
    }
    v->s[2] = prev;
}

static void model_render(c2_voice_t *v, int32_t *o, uint32_t n)
{
    switch (v->model) {
    case C2_ROSETTA: m_rosetta(v, o, n); break;
    case C2_HARP: m_harp(v, o, n); break;
    case C2_TUBE: m_tube(v, o, n); break;
    case C2_HYDRO: m_hydro(v, o, n); break;
    case C2_MODAL: m_modal(v, o, n); break;
    case C2_MEMBRANE: m_membrane(v, o, n); break;
    case C2_BALNEA: m_balnea(v, o, n); break;
    case C2_ORBIT: m_orbit(v, o, n); break;
    case C2_FOLD: m_fold(v, o, n); break;
    case C2_ZODIAC: m_zodiac(v, o, n); break;
    case C2_HERBARIUM: m_herbarium(v, o, n); break;
    default: m_astra(v, o, n); break;
    }
}

static void model_start(c2_voice_t *v)           /* a note's start: the model's own beginning */
{
    /* the mallet (SLAG, ROSETTA): a half sine as wide as a part of the period, so every note takes the same share of
     * it: HARDNESS (BRIGHT on ROSETTA) 127 a 64th of the period .. 0 half of it */
    uint32_t P = period_q8(v->inc) >> 8, hard = (uint32_t)kn(v->model == C2_ROSETTA ? 2u : 2u);
    uint32_t w = (P * (4u + (127u - hard))) >> 8;
    w = w < 3u ? 3u : w;
    v->s[0] = 0;
    v->s[1] = (int32_t)(0x80000000u / w);
    v->s[15] = pitch_comp(v->note);
    switch (v->model) {
    case C2_HARP: harp_start(v); break;
    case C2_MEMBRANE: v->s[4] = (kq(0) >> 3) + 64; v->s[5] = 0x7FFFFF; break;
    case C2_TUBE: case C2_ASTRA: case C2_BALNEA: case C2_ORBIT: case C2_FOLD: case C2_ZODIAC: v->s[0] = v->s[1] = 0; break;
    default: break;
    }
}
