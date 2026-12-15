/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the FX atlas (the user's design: seven worlds, hybrid effects as on the Ensoniq DP/4, mostly delay
 * based). One hybrid plays at a time, built from shared DSP blocks on ONE shared delay memory (fxbuf, in the pool):
 *
 *   blocks: delay lines on fxbuf (interpolated reads), a pitch shifter (two crossfaded taps on a line), a 4-line
 *           feedback delay network (Hadamard, damped, its lengths modulated), multi-tap reads, grains (forward or
 *           reversed, pitched, freezable), comb resonators (Karplus-Strong), state-variable filters, a soft drive
 *
 *   world     hybrid               blocks                               KNOB 1     KNOB 2     KNOB 3     KNOB 4
 *   TIME      MOVING CONSTELLATION multi-tap + stereo modulation        TIME       FEEDBACK   MOTION     MIX
 *   PITCH     CELESTIAL VOICE      harmonizer + orbit + delay           INTERVAL   ORBIT      DELAY      MIX
 *   SPACE     FRACTAL CHOIR        pitch shifting + FDN                 SIZE       PITCH      DECAY      MIX
 *   SPACE     INFINITE GARDEN      freeze + feedback + shimmer (FDN)    SIZE       SHIMMER    FREEZE     MIX
 *   MATTER    LIQUID METAL         resonators + filter + FDN            TUNE       DECAY      TONE       MIX
 *   MUTATION  BOTANICAL ECHO       granular + multi-tap                 DENSITY    GRAIN      ECHO       MIX
 *   MUTATION  TIME ALCHEMIST       reverse + granular + pitch           REVERSE    PITCH      FREEZE     MIX
 *   TEXTURE   ORGANIC SPACE        FDN + formant filters + drive        VOWEL      SIZE       DRIVE      MIX
 *   RHYTHM    FRACTAL ECHO         star-sequenced taps, fractal repeats TIME       FEEDBACK   STARS      MIX
 *
 * Every knob glides (no jumps); a new hybrid fades the wet out, clears the memory in steps, fades back in. Feedback
 * stays below 1 and every write is clamped (FREEZE holds at 0.9995, its input closed). Stereo in, stereo out.
 * Audio side, core 0, after the voices (synth_render): its state is core 0's only, so two cores stay bit for bit. */

#ifndef FX_POOL
#define FX_POOL __attribute__((section(".pool"), aligned(4)))
#endif
#define FXN 81920u                               /* the shared memory: 160 KiB of int16 (0.93 s a side at most) */
static int16_t fxbuf[FXN] FX_POOL;

enum { FX_OFF, FX_CONST, FX_CELEST, FX_CHOIR, FX_GARDEN, FX_METAL, FX_BOTAN, FX_ALCH, FX_ORGANIC, FX_FRACTAL, FX_TAPE, FX_ENSEMBLE, FX_REVERSE, FX_HARMONIC, FX_GLASS, FX_SHIMMER, FX_GATE, FX_FORMANT, FX_ROOT, FX_MERCURY, FX_GRAVITY, FX_ORGANISM, FX_SERGE_CLOUD, FX_SERGE_ECHO, FX_VELLUM_PLATE, FX_GATED_HALL, FX_SIX_VOICE, NFX };
enum { W_NONE, W_TIME, W_PITCH, W_SPACE, W_MATTER, W_MUTATION, W_TEXTURE, W_RHYTHM, W_TAPE, W_ENSEMBLE, W_REVERSE, W_HARMONIC, W_GLASS, W_SHIMMER, W_GATE, W_FORMANT, W_ROOT, W_MERCURY, W_GRAVITY, W_ORGANISM };
static const char *const FX_NAME[NFX] = {"FX OFF", "MOVING CONSTELLATION", "CELESTIAL VOICE", "FRACTAL CHOIR",
                                         "INFINITE GARDEN", "LIQUID METAL", "BOTANICAL ECHO", "TIME ALCHEMIST",
                                         "ORGANIC SPACE", "FRACTAL ECHO", "TAPE ORBIT", "RESONANT ENSEMBLE",
                                         "REVERSE BLOOM", "HARMONIC ORBIT", "GLASS CHORUS", "SHIMMER WELL",
                                         "MIRROR GATE", "FORMANT ECHO", "ROOT MEMORY", "MERCURY ENGINE", "GRAVITY WELL", "VOYNICH ORGANISM",
                                         "SERGE RESONANT CLOUD", "SERGE FOLD ECHO", "VELLUM PLATE", "GATED CATHEDRAL", "SIX VOICE ENSEMBLE"};
static const uint8_t FX_WORLD[NFX] = {W_NONE, W_TIME, W_PITCH, W_SPACE, W_SPACE, W_MATTER, W_MUTATION, W_MUTATION,
                                      W_TEXTURE, W_RHYTHM, W_TAPE, W_ENSEMBLE, W_REVERSE, W_HARMONIC,
                                      W_GLASS, W_SHIMMER, W_GATE, W_FORMANT, W_ROOT, W_MERCURY, W_GRAVITY, W_ORGANISM,
                                      W_MATTER, W_MUTATION, W_SPACE, W_SPACE, W_TIME};
static const uint16_t FX_GAIN[NFX] = {256, 384, 205, 102, 256, 180, 470, 600, 102, 512, 256, 220, 256, 230, 300, 180, 260, 240, 260, 240, 260, 220, 205, 205, 256, 256, 256};   /* (the wet levelled with
                                                  * the dry, measured: tests/liminal_test.c fx_tests; Q8) */
static const char *const FX_KNOB[NFX][4] = {   /* (the knobs' names, shown while one turns) */
    {"DRY/WET", "TIME", "FEEDBACK", "MOTION"}, {"MIX", "TIME", "FEEDBACK", "MOTION"}, {"MIX", "INTERVAL", "ORBIT", "DELAY"},
    {"MIX", "SIZE", "PITCH", "DECAY"}, {"MIX", "SIZE", "SHIMMER", "FREEZE"}, {"MIX", "TUNE", "DECAY", "TONE"},
    {"MIX", "DENSITY", "GRAIN", "ECHO"}, {"MIX", "REVERSE", "PITCH", "FREEZE"}, {"MIX", "VOWEL", "SIZE", "DRIVE"},
    {"MIX", "TIME", "FEEDBACK", "STARS"}, {"MIX", "TIME", "FEEDBACK", "MOTION"},
    {"MIX", "WIDTH", "RATE", "RESONANCE"}, {"MIX", "DENSITY", "PITCH", "REGEN"},
    {"MIX", "INTERVAL", "SPREAD", "ORBIT"}, {"MIX", "RATE", "DEPTH", "WIDTH"},
    {"MIX", "INTERVAL", "SIZE", "REGEN"}, {"MIX", "TIME", "REGEN", "GATE"},
    {"MIX", "VOWEL", "TIME", "REGEN"}, {"MIX", "ROOTS", "GROWTH", "MUTATION"}, {"MIX", "MASS", "TENSION", "HEAT"}, {"MIX", "GRAVITY", "MASS", "ORBIT"}, {"MIX", "SPECIES", "EVOLUTION", "CHAOS"},
    {"MIX", "INTERVAL", "DAMP", "RETURN"}, {"MIX", "TIME", "FEEDBACK", "FOLD"}, {"MIX", "PREDELAY", "DECAY", "DAMP"},
    {"MIX", "SIZE", "GATE", "DECAY"}, {"MIX", "RATE", "DEPTH", "SPREAD"}};
/* (v0.5.3, the user: no FX that sound alike) what ALGORITHM walks through, by world: TIME, PITCH, ENSEMBLE, MATTER,
 * MUTATION. Left out as near twins: TAPE ORBIT (~ MOVING CONSTELLATION), BOTANICAL ECHO (~ FRACTAL ECHO's grains),
 * FORMANT ECHO and MIRROR GATE (~ the echoes kept), TIME ALCHEMIST (~ REVERSE BLOOM), FRACTAL CHOIR and SHIMMER WELL
 * (~ INFINITE GARDEN), HARMONIC ORBIT (~ CELESTIAL VOICE), RESONANT ENSEMBLE and GLASS CHORUS (~ SIX VOICE ENSEMBLE),
 * ROOT MEMORY (~ VOYNICH ORGANISM), MERCURY ENGINE (~ GRAVITY WELL), VELLUM PLATE and GATED CATHEDRAL (the REVERB
 * layer has rooms) */
static const uint8_t FX_ORDER[] = {0, 1, 9, 23, 12, 2, 4, 26, 5, 22, 8, 20, 21};
#define NFX_SHOWN (sizeof FX_ORDER)
static uint32_t fx_pos(uint32_t a)
{
    uint32_t k;
    for (k = 0; k < NFX_SHOWN; k++)
        if (FX_ORDER[k] == a) return k;
    return 0;
}
static const char *const FX_WORLD_NAME[20] = {"", "TIME", "PITCH", "SPACE", "MATTER", "MUTATION", "TEXTURE", "RHYTHM",
                                               "TAPE", "ENSEMBLE", "REVERSE", "HARMONIC", "GLASS", "SHIMMER", "GATE", "FORMANT", "ROOT", "MERCURY", "GRAVITY", "ORGANISM"};

typedef struct { uint32_t base, len, w; } fxline_t;
static inline int32_t fu_sin_fx(uint32_t ph, int32_t r) { return sine_at(ph) * r >> 15; }

static inline int32_t fx_abs(int32_t x) { return x < 0 ? -x : x; }
static inline int16_t fx_c16(int32_t x) { return (int16_t)clamp(x, -32767, 32767); }
static inline void ln_put(fxline_t *L, int32_t x)   /* (bus units: stored at half, read back doubled) */
{
    fxbuf[L->base + L->w] = fx_c16(x >> 1);
    if (++L->w >= L->len)
        L->w = 0;
}
static inline int32_t ln_get(const fxline_t *L, uint32_t d)   /* d samples ago (1: the last written) */
{
    uint32_t i = L->w + L->len - (d < L->len ? d : L->len - 1u);
    if (i >= L->len)
        i -= L->len;
    return fxbuf[L->base + i] * 2;
}
static inline int32_t ln_getq(const fxline_t *L, uint32_t dq8)   /* interpolated: dq8 = samples x 256 */
{
    int32_t a = ln_get(L, dq8 >> 8), b = ln_get(L, (dq8 >> 8) + 1u), f = (int32_t)(dq8 & 255u);
    return a + ((b - a) * f >> 8);
}

/* the semitones -12 .. +24 as ratios, Q12 */
static const uint16_t FX_SEMI[37] = {2048, 2170, 2299, 2435, 2580, 2734, 2896, 3069, 3251, 3444, 3649, 3866, 4096,
                                     4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192, 8679,
                                     9195, 9742, 10321, 10935, 11585, 12274, 13004, 13777, 14596, 15464, 16384};
static inline uint32_t fx_ratio(int32_t semi) { return FX_SEMI[clamp(semi, -12, 24) + 12]; }

/* the pitch shifter: two taps on a line, sliding at (1 - ratio), crossfaded by sin^2 (window W samples) */
#define PS_W 2048u
typedef struct { uint32_t p; } fxps_t;           /* (the window's phase, Q24: a window is 2^24) */
static inline int32_t ps_run(fxps_t *s, const fxline_t *L, uint32_t ratio_q12)
{
    int32_t dp = (4096 - (int32_t)ratio_q12) * 2;   /* (Q24 a sample: (1 - r) / W, W 2048: the delay's slope 1 - r) */
    uint32_t p1 = (s->p >> 8) & 0xFFFFu, p2 = (p1 + 32768u) & 0xFFFFu;
    int32_t a = ln_getq(L, (64u << 8) + p1 * (PS_W >> 8)), b = ln_getq(L, (64u << 8) + p2 * (PS_W >> 8));
    int32_t w = sine_at(p1 << 15);
    w = w * w >> 15;                             /* sin^2: 0 at the window's ends, where the taps jump */
    s->p = (s->p + (uint32_t)dp) & 0xFFFFFFu;
    return (a * w + b * (32767 - w)) >> 15;
}

/* the feedback delay network: four lines, a Hadamard matrix, each line damped */
typedef struct { fxline_t ln[4]; int32_t z[4]; int32_t size_q16; } fxfdn_t;   /* (size_q16: the size, glided) */
static const uint16_t FDN_LEN[4] = {1499, 1877, 2129, 2539};
static void fdn_run(fxfdn_t *f, int32_t in_l, int32_t in_r, int32_t size_q8, int32_t g_q15, int32_t damp_q15,
                    uint32_t mod, int32_t *out_l, int32_t *out_r, int32_t extra, uint8_t hold)
{
    int32_t y[4], h[4], k;
    if (!f->size_q16)                            /* (v0.3.9: the size glides, a sample at a time, as the taps do;
                                                  * frozen, it stays where it was) */
        f->size_q16 = size_q8 << 8;
    if (!hold) {
        int32_t d = (size_q8 << 8) - f->size_q16, st;
        st = d >> 7;
        st = !st ? d : st > 16 ? 16 : st < -16 ? -16 : st;
        f->size_q16 += st;
    }
    for (k = 0; k < 4; k++) {
        /* A frozen FDN must not keep moving its read heads: even a tiny fractional
           delay change interpolates away high-frequency energy on every circuit. */
        uint32_t d = (uint32_t)(FDN_LEN[k] * (f->size_q16 >> 8) >> 8);
        uint32_t dq = hold ? (d << 8) :
            (uint32_t)(FDN_LEN[k] * f->size_q16 >> 8) + (uint32_t)(fu_sin_fx(mod + (uint32_t)k * 0x40000000u, 3 << 8) + (3 << 8));
        if ((dq >> 8) + 2u >= f->ln[k].len)
            dq = (f->ln[k].len - 3u) << 8;
        y[k] = ln_getq(&f->ln[k], dq);
    }
    h[0] = (y[0] + y[1] + y[2] + y[3]) >> 1;     /* (Hadamard / 2: energy kept) */
    h[1] = (y[0] - y[1] + y[2] - y[3]) >> 1;
    h[2] = (y[0] + y[1] - y[2] - y[3]) >> 1;
    h[3] = (y[0] - y[1] - y[2] + y[3]) >> 1;
    for (k = 0; k < 4; k++) {
        if (hold)
            f->z[k] = h[k];                  /* unity, lossless state in the frozen loop */
        else
            f->z[k] += (int32_t)((int64_t)(h[k] - f->z[k]) * damp_q15 >> 15);   /* (damping: a one-pole low-pass) */
        {
            int32_t feedback = hold ? f->z[k] :
                (int32_t)((int64_t)f->z[k] * g_q15 >> 15);
            ln_put(&f->ln[k], clamp(((k & 1) ? in_r : in_l) + extra + feedback,
                                    -65534, 65534));
        }
    }
    *out_l = (y[0] + y[2]) >> 1;
    *out_r = (y[1] + y[3]) >> 1;
}

/* a state-variable filter (Chamberlin): band-pass out; f = 2 sin(pi fc / fs) Q15, q damping Q15 */
typedef struct { int32_t lo, bp; } fxsvf_t;
static inline int32_t svf_bp(fxsvf_t *s, int32_t x, int32_t f, int32_t q)
{
    int32_t hp;
    s->lo = clamp(s->lo + (int32_t)((int64_t)f * s->bp >> 15), -(1 << 20), 1 << 20);
    hp = x - s->lo - (int32_t)((int64_t)q * s->bp >> 15);
    s->bp = clamp(s->bp + (int32_t)((int64_t)f * hp >> 15), -(1 << 20), 1 << 20);
    return s->bp;
}
static inline int32_t fx_soft(int32_t x)         /* (a soft clip: v - 4/27 v^3 up to 1.5 x 65534, bus units) */
{
    int32_t v = clamp(x, -98301, 98301) >> 1, sq = (v >> 1) * (v >> 1) >> 13, t = (sq >> 1) * (v >> 1) >> 13;
    return (v - pr_div27(t * 4)) * 2;
}
/* First-order ADAA for the same cubic soft clip. The divided difference of
 * F(v)=v^2/2-v^4/(27*32768^2) simplifies to
 * (v1+v0)/2 - (v1+v0)(v1^2+v0^2)/(27*32768^2).
 * Squares/products are Q15; only 32x32->64 multiplies, no runtime division
 * except the small constant 27. History is per stereo channel and reset on layout. */
static inline int32_t fx_soft_adaa(int32_t x, int32_t *x0p)
{
    int32_t v = clamp(x, -98301, 98301) >> 1;
    int32_t x0 = *x0p, sum = v + x0;
    int32_t sq = (int32_t)(((int64_t)v * v + (int64_t)x0 * x0) >> 15);
    int32_t cubic = (int32_t)(((int64_t)sum * sq) >> 15);
    int32_t y = (sum >> 1) - pr_div27(cubic);
    *x0p = v;
    return y * 2;
}

/* the grains: windows read from the main lines, forward or reversed, pitched */
#define NGRAIN 6u
typedef struct { uint32_t pos, len, age, phase_step; int32_t speed; uint8_t on, side; } fxgrain_t;

/* ------------------------------------------------------------- state --- */
static struct {
    uint8_t algo, next;                          /* playing; asked for (the fade goes between) */
    int32_t fade;                                /* the wet's gain, Q15: down to 0, switch, up again */
    uint32_t clear;                              /* (the memory cleared in steps after a switch: how far) */
    int32_t p[4];                                /* the knobs, glided, Q15 */
    fxline_t a, b;                               /* the main lines (left, right) */
    fxfdn_t fdn;
    fxline_t sl;                                 /* a line for the shifters / resonators */
    fxline_t rs[3];                              /* the resonators' lines */
    fxps_t ps[2];
    fxsvf_t sv[4];
    fxgrain_t gr[NGRAIN];
    uint32_t mod, gtimer, rnd, step_last;
    int32_t rz[3], lp[2];
    int32_t ap[4], gate_env, adaa[2];              /* tiny diffuser and envelope state; no extra audio pool */
    int32_t vis[8];                              /* for the drawing: energies (taps, lines, grains ...), Q15-ish */
    uint8_t freeze;
    uint16_t freeze_size;
    uint32_t gl[36];                             /* the taps' delays, glided a sample at a time (Q8; 0: not yet) */
} fx;

/* A tap's delay, glided a sample at a time (v0.3.9, the user: clicks in the FX). The delays are worked out once a block
 * from the knobs (and the SLOPE, the MATRIX, the HAND, the tempo, the note); read as they were, every block's step was
 * a jump of the read point, a click. Now each tap's read point moves to it: by 1/64 of the way a sample (~1.5 ms),
 * at most a quarter sample a sample (a tape's pitch bend on big jumps, never a jump). Slot s: one tap */
static inline uint32_t fx_gl(uint32_t s, uint32_t target_q8)
{
    uint32_t c = fx.gl[s];
    int32_t d, st;
    if (!c)                                      /* (the first time after a layout: where it is) */
        return fx.gl[s] = target_q8;
    d = (int32_t)(target_q8 - c);
    st = d >> 6;
    if (!st)
        st = d;                                  /* (within a quarter sample: there) */
    st = st > 64 ? 64 : st < -64 ? -64 : st;
    return fx.gl[s] = c + (uint32_t)st;
}

static void fx_layout(uint32_t algo)             /* where each block's lines lie in the shared memory */
{
    uint32_t k;
    fx.a.base = 0; fx.a.len = 40000u;
    fx.b.base = 40000u; fx.b.len = 40000u;
    if (algo == FX_CHOIR || algo == FX_GARDEN || algo == FX_METAL || algo == FX_ORGANIC || algo == FX_SHIMMER || algo == FX_MERCURY || algo == FX_ORGANISM ||
        algo == FX_SERGE_CLOUD || algo == FX_VELLUM_PLATE || algo == FX_GATED_HALL) {   /* (FDN in the main's place) */
        for (k = 0; k < 4u; k++) {
            fx.fdn.ln[k].base = k * 6000u;
            fx.fdn.ln[k].len = 6000u;
        }
        fx.sl.base = 24000u; fx.sl.len = 8192u;
        for (k = 0; k < 3u; k++) {
            fx.rs[k].base = 32192u + k * 2400u;
            fx.rs[k].len = 2400u;
        }
        fx.a.base = 39392u; fx.a.len = 20000u;   /* (a shorter main pair beside them) */
        fx.b.base = 59392u; fx.b.len = 20000u;
    }
    if (algo == FX_CELEST || algo == FX_HARMONIC) {
        fx.sl.base = 0; fx.sl.len = 8192u;
        fx.a.base = 8192u; fx.a.len = 36000u;
        fx.b.base = 44192u; fx.b.len = 36000u;
    }
    if (algo == FX_ROOT) { fx.rs[0].base=0u; fx.rs[0].len=8000u; fx.rs[1].base=8000u; fx.rs[1].len=8000u; fx.rs[2].base=16000u; fx.rs[2].len=8000u; fx.a.base=24000u; fx.a.len=28000u; fx.b.base=52000u; fx.b.len=28000u; }
    if (algo == FX_ENSEMBLE) {
        for (k = 0; k < 3u; k++) { fx.rs[k].base = k * 6000u; fx.rs[k].len = 6000u; }
        fx.a.base = 18000u; fx.a.len = 31000u;
        fx.b.base = 49000u; fx.b.len = 31000u;
    }
    fx.a.w = fx.b.w = fx.sl.w = 0;
    for (k = 0; k < 4u; k++) {
        fx.fdn.ln[k].w = 0;
        fx.fdn.z[k] = 0;
    }
    for (k = 0; k < 3u; k++) {
        fx.rs[k].w = 0;
        fx.rz[k] = 0;
    }
    for (k = 0; k < NGRAIN; k++)
        fx.gr[k].on = 0;
    for (k = 0; k < 4u; k++)
        fx.sv[k].lo = fx.sv[k].bp = 0;
    fx.ps[0].p = 0;
    fx.ps[1].p = 0x800000u;
    fx.lp[0] = fx.lp[1] = 0;
    for (k = 0; k < 4u; k++) fx.ap[k] = 0;
    fx.gate_env = 0;
    fx.adaa[0] = fx.adaa[1] = 0;
    fx.freeze = 0;
    fx.freeze_size = 0;
    for (k = 0; k < 36u; k++)
        fx.gl[k] = 0;
    fx.fdn.size_q16 = 0;
}

static void fx_reset(void)                       /* (power-on, tests: silence, the playing hybrid from scratch) */
{
    uint32_t i;
    for (i = 0; i < FXN; i++)
        fxbuf[i] = 0;
    fx.algo = fx.next = (uint8_t)(sys.fx_algo % NFX);
    fx.fade = 32767;
    fx.clear = FXN;
    for (i = 0; i < 4u; i++)
        fx.p[i] = (int32_t)(sys.fx[i] & 127u) * 258;
    fx.mod = 0;
    fx.gtimer = 0;
    fx.rnd = 0x13579BDu;
    fx.step_last = 0xFFFFFFFFu;
    for (i = 0; i < 8u; i++)
        fx.vis[i] = 0;
    fx_layout(fx.algo);
}

/* a star of the FRACTAL ECHO's score (8 a bar): on when its mark is under STARS */
static inline int fx_star(uint32_t k, int32_t stars) { return (int32_t)((k * 2654435761u >> 9 & 127u) * 258u) < stars || k <= 1u; }   /* (star 1 always: the knob never goes dead) */

/* --------------------------------------------------------------- run --- */
static void fx_block(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, k;
    int32_t P0, P1, P2, mix, e[8] = {0};
    uint32_t beat_step = 0, metal_d[3] = {0, 0, 0};
    uint8_t fractal_stars = 0;
    int32_t wet_gain = FX_GAIN[fx.algo];
    uint32_t celest_ratio[2] = {4096u, 4096u}, celest_dly = 0, space_ratio = 4096u;
    int32_t space_g = 16000, space_size = 96, metal_g = 26000, metal_damp = 6000, metal_sv_f = 3000;
    uint32_t grain_every = 1500u, botan_d = 0, tape_delay = 6000u, ensemble_base = 900u, harmonic_delay = 2400u;
    uint32_t harmonic_ratio[2] = {4096u, 4096u}, glass_delay = 1500u, mirror_delay = 3000u;
    uint32_t shimmer_ratio = 8192u;
    int32_t grain_semi = 0, organic_f1 = 0, organic_f2 = 0, organic_drive = 32768;
    int32_t glass_depth = 0, glass_rate = 1, mirror_fb = 0, mirror_gate = 0;
    int32_t shimmer_fb = 18000, formant_fb = 0, formant_f1 = 2200, formant_f2 = 5200;
    int32_t formant_damp = 18000;
    uint32_t root_d[3]={1800u,2900u,4300u}, mercury_d[3]={500u,900u,1400u}, gravity_d=5000u;
    int32_t root_fb=0, root_couple=0, mercury_g=0, gravity_fb=0, gravity_warp=0, organism_g=0, organism_drive=32768;
    int32_t tape_fb = 0, tape_depth = 0, ensemble_fb = 18000, ensemble_depth = 0, reverse_fb = 0, harmonic_fb = 13000;
    uint8_t space_freeze = 0, space_is_choir = 0, grain_freeze = 0, organic_has_drive = 0;
    uint32_t cloud_d[3] = {0, 0, 0}, echo_d[2] = {0, 0};
    int32_t cloud_g = 0, cloud_damp = 0, cloud_fold = 0, cloud_size = 0;
    int32_t echo_fb = 0, echo_fold = 0;
    uint32_t plate_pre = 0, chorus_base = 0, chorus_depth = 0;
    int32_t plate_g = 0, plate_damp = 0, gate_threshold = 0, gate_g = 0, gate_inv = 0;
    if ((uint8_t)(sys.fx_algo % NFX) != fx.next)
        fx.next = (uint8_t)(sys.fx_algo % NFX);
    if (fx.next != fx.algo) {                    /* a new hybrid: the wet away first (~23 ms) */
        fx.fade -= 1024;
        if (fx.fade <= 0) {
            fx.fade = 0;
            fx.algo = fx.next;
            fx_layout(fx.algo);
            fx.clear = 0;
        }
    } else if (fx.clear < FXN) {                 /* then its memory cleared, a part a block (~15 ms in all) */
        uint32_t end = fx.clear + 4096u > FXN ? FXN : fx.clear + 4096u;
        for (i = fx.clear; i < end; i++)
            fxbuf[i] = 0;
        fx.clear = end;
    } else if (fx.fade < 32767)
        fx.fade = fx.fade + 1024 > 32767 ? 32767 : fx.fade + 1024;
    for (k = 0; k < 4u; k++)                     /* the knobs glide (~6 ms) */
        fx.p[k] += pr_div2k(pr_div2k(slope_knob_q8(sys.fx[k], k == 0u ? SL_FX_MIX : SL_FX_A + k - 1u) * 258, 8) - fx.p[k], 3);   /* (the SLOPE) */
    if (fx.algo == FX_OFF || fx.clear < FXN) {
        for (k = 0; k < 8u; k++)
            fx.vis[k] -= fx.vis[k] >> 3;
        return;
    }
    /* (the Voynich Matrix: FX A, FX B and MIX are destinations) */
    mix = (int32_t)((int64_t)clamp(fx.p[0] + blk.mod[11] * 258, 0, 32767) * fx.fade >> 15);
    P0 = clamp(fx.p[1] + blk.mod[9] * 258, 0, 32767);
    P1 = clamp(fx.p[2] + blk.mod[10] * 258, 0, 32767);
    P2 = fx.p[3];
    /* Tempo and resonator periods are block controls, not sample controls.
       Keep the integer arithmetic identical, but do the divisions once per block. */
    if (fx.algo == FX_CONST || fx.algo == FX_FRACTAL || fx.algo == FX_GATE)
    {   /* TIME: six musical steps of the beat (v0.2.7; was four powers of two): 1/16, 1/8 triplet, 1/8,
         * 1/4 triplet, dotted 1/8, 1/4 */
        static const uint16_t DIV[6] = {64, 85, 128, 171, 192, 256};
        beat_step = (uint32_t)(60u * 44118u / (uint32_t)clamp(tempo(), 40, 240)) * DIV[(P0 * 6) >> 15 < 6 ? (P0 * 6) >> 15 : 5] >> 8;
    }
    if (fx.algo == FX_FRACTAL) {
        for (k = 1; k < 8u; k++)
            if (fx_star(k, 9000 + (P2 * 23000 >> 15))) fractal_stars |= (uint8_t)(1u << k);   /* (a few from 0 on) */
    }
    if (fx.algo == FX_CELEST) {
        static const int8_t PAIR[8][2] = {{-12, 7}, {3, 7}, {4, 7}, {5, 12}, {7, 12}, {-5, 7}, {12, 19}, {7, 24}};
        const int8_t *pr = PAIR[(P0 * 8) >> 15 & 7];
        celest_ratio[0] = fx_ratio(pr[0]);
        celest_ratio[1] = fx_ratio(pr[1]);
        celest_dly = 2000u + (uint32_t)(P2 >> 1);
    }
    if (fx.algo == FX_CHOIR || fx.algo == FX_GARDEN) {
        space_is_choir = (uint8_t)(fx.algo == FX_CHOIR);
        space_size = 128 + (P0 >> 7);            /* (0.5 .. 1.5: below, the small network only rang metallic) */
        space_ratio = space_is_choir ? fx_ratio(((P1 * 25) >> 15) - 12) : 8192u;
        space_freeze = (uint8_t)(!space_is_choir && P2 > 28000);
        if (!space_is_choir) {                   /* (FREEZE latched: the size it was frozen at is held) */
            if (space_freeze && !fx.freeze)
                fx.freeze_size = (uint16_t)space_size;
            fx.freeze = space_freeze;
        }
        space_g = space_freeze ? 32750 : space_is_choir ? 14000 + (P2 * 11000 >> 15) : 16000 + (P2 >> 1);
    }   /* (CHOIR: its shifter feeds back as well; loop gain kept under 1: it ran away above DECAY 80) */
    if (fx.algo == FX_BOTAN || fx.algo == FX_ALCH || fx.algo == FX_REVERSE) {
        grain_every = fx.algo == FX_BOTAN ? 600u + (uint32_t)(32767 - P0) / 8u :
                      fx.algo == FX_REVERSE ? 300u + (uint32_t)(32767 - P0) / 18u :
                      2600u - (uint32_t)P2 / 16u;   /* (ALCH: FREEZE thickens the grains on its way up, then
                                                     * holds at the top; below it was a dead three quarters) */
        grain_semi = ((P1 * 25) >> 15) - 12;
        grain_freeze = (uint8_t)(fx.algo == FX_ALCH && P2 > 29500);
        fx.freeze = grain_freeze; botan_d = 3000u + (uint32_t)P2 / 2u;
        if (fx.algo == FX_REVERSE) reverse_fb = P2 * 24500 >> 15;
    }
    if (fx.algo == FX_TAPE) {
        tape_delay = 1800u + (uint32_t)P0 * 10500u / 32767u;
        tape_fb = 5000 + (P1 * 20500 >> 15); tape_depth = P2 * 96 >> 15;
    }
    if (fx.algo == FX_ENSEMBLE) {
        /* (v0.2.8: WIDTH the detune swing, RATE its speed (rate table), RESONANCE the strings' ring) */
        ensemble_base = 900u;
        ensemble_fb = 13000 + (P2 * 13000 >> 15); ensemble_depth = 6 + (P0 * 140 >> 15);
    }
    if (fx.algo == FX_HARMONIC) {
        static const int8_t PAIR[8][2] = {{-12,7},{-7,5},{-5,12},{3,7},{4,7},{5,12},{7,12},{12,19}};
        const int8_t *pr = PAIR[(P0 * 8) >> 15 & 7];
        int32_t spread = (P1 * 7) >> 15;
        harmonic_ratio[0] = fx_ratio(pr[0]); harmonic_ratio[1] = fx_ratio(pr[1] + spread);
        harmonic_delay = 1400u + (uint32_t)P2 * 5200u / 32767u;
        harmonic_fb = 11000 + (P2 * 6500 >> 15);
    }
    if (fx.algo == FX_ROOT) { root_d[0]=900u+(uint32_t)P0*2700u/32767u; root_d[1]=1700u+(uint32_t)P0*5100u/32767u; root_d[2]=3100u+(uint32_t)P0*7900u/32767u; root_fb=6000+(P1*17000>>15); root_couple=P2*7000>>15; }   /* (feedback and coupling under 1 together) */
    if (fx.algo == FX_MERCURY) { static const int8_t MINT[3]={-12,0,7}; int32_t base=clamp((int32_t)sys.last_note,36,84); for(k=0;k<3u;k++){int32_t nn=clamp(base+MINT[k]+((P0*12)>>15)-6,24,108); mercury_d[k]=0xFFFFFFFFu/(NOTE_INC[nn]>>8); if((mercury_d[k]>>8)+2u>=fx.rs[k].len) mercury_d[k]=(fx.rs[k].len-3u)<<8;} mercury_g=10000+(P1*14000>>15); }   /* (with the peers' quarter: under 1; it rang on by itself) */
    if (fx.algo == FX_GRAVITY) { gravity_d=1200u+(uint32_t)P0*14000u/32767u; gravity_fb=5000+(P1*19500>>15); gravity_warp=P2; }
    if (fx.algo == FX_ORGANISM) { space_size=60+(P0>>8); organism_g=9000+(P1*21000>>15); organism_drive=32768+P2*2; }
    if (fx.algo == FX_GLASS) {
        /* (v0.2.8: the knobs as named: RATE the motion's speed (in the rate table below, so it glides
         * without a phase jump), DEPTH the swing, WIDTH how far apart the sides sit) */
        glass_delay = 1000u;
        glass_depth = 12 + (P1 * 340 >> 15);
        glass_rate = P2;
    }
    if (fx.algo == FX_SHIMMER) {
        static const int8_t SI[5] = {5, 7, 12, 19, 24};   /* (musical intervals only, v0.2.7) */
        shimmer_ratio = fx_ratio(SI[(P0 * 5) >> 15 < 5 ? (P0 * 5) >> 15 : 4]);
        space_size = 80 + (P1 >> 8);
        shimmer_fb = 9000 + (P2 * 13500 >> 15); /* (it ran away above REGEN 64) */
    }
    if (fx.algo == FX_GATE) {
        mirror_delay = beat_step ? beat_step : 3000u;
        mirror_fb = 5000 + (P1 * 18500 >> 15);
        mirror_gate = P2;
    }
    if (fx.algo == FX_FORMANT) {
        static const int16_t VF[5][2] = {{900, 2600}, {1200, 3400}, {1700, 4700}, {2400, 6200}, {3100, 8200}};
        int32_t pos = P0 * 4 >> 7, kv = pos >> 8, f = pos & 255;
        if (kv >= 4) { kv = 3; f = 256; }
        formant_f1 = VF[kv][0] + ((VF[kv + 1][0] - VF[kv][0]) * f >> 8);
        formant_f2 = VF[kv][1] + ((VF[kv + 1][1] - VF[kv][1]) * f >> 8);
        formant_fb = 4000 + (P2 * 16000 >> 15);
        formant_damp = 9000 + (P2 * 13000 >> 15);
        mirror_delay = 600u + (uint32_t)P1 * 8500u / 32767u;
    }
    if (fx.algo == FX_ORGANIC) {
        static const int16_t VF[5][2] = {{1400, 4058}, {2333, 4663}, {3498, 5686}, {2240, 8840}, {1400, 10686}};
        int32_t pos = P0 * 4 >> 7, kv = pos >> 8, f = pos & 255;
        if (kv >= 4) { kv = 3; f = 256; }
        organic_f1 = VF[kv][0] + ((VF[kv + 1][0] - VF[kv][0]) * f >> 8);
        organic_f2 = VF[kv][1] + ((VF[kv + 1][1] - VF[kv][1]) * f >> 8);
        organic_drive = 32768 + P2 * 3;
        organic_has_drive = (uint8_t)(P2 > 600);
    }
    if (fx.algo == FX_METAL) {
        metal_g = 26000 + (P1 * 6600 >> 15);
        metal_damp = 6000 + (P2 * 24000 >> 15);
        metal_sv_f = 3000 + (P2 * 12000 >> 15);
        static const int8_t RS[3] = {0, 7, 12};
        int32_t tune = (int32_t)sys.last_note < 128 ? (int32_t)sys.last_note : 60;
        tune += ((P0 * 25) >> 15) - 12;
        for (k = 0; k < 3u; k++) {
            int32_t nn = clamp(tune + RS[k], 24, 108);
            metal_d[k] = 0xFFFFFFFFu / (NOTE_INC[nn] >> 8);
            if ((metal_d[k] >> 8) + 2u >= fx.rs[k].len)
                metal_d[k] = (fx.rs[k].len - 3u) << 8;
        }
    }
    if (fx.algo == FX_SERGE_ECHO) {
        uint32_t tail = P0 > 16384 ? (uint32_t)(((int64_t)(P0 - 16384) * (P0 - 16384) * 147000u) >> 30) : 0u;
        uint32_t d = 96u + (uint32_t)(P0 * 2000 >> 15) + tail;
        echo_d[0] = d < fx.a.len - 2u ? d : fx.a.len - 3u;
        d = echo_d[0] + (echo_d[0] >> 2) + 1u;
        echo_d[1] = d < fx.b.len - 2u ? d : fx.b.len - 3u;
        echo_fb = 6000 + (P1 * 25500 >> 15);   /* always below unity */
        echo_fold = 256 + (P2 * 3800 >> 15);
    }
    if (fx.algo == FX_VELLUM_PLATE) {
        plate_pre = 24u + (uint32_t)(P0 * 900 >> 15);
        plate_g = 18500 + (P1 * 12000 >> 15);   /* (v0.3.9: to 0.93; louder models rang on at 0.98) */
        plate_damp = 5000 + (P2 * 24500 >> 15);
    }
    if (fx.algo == FX_GATED_HALL) {
        gate_threshold = 300 + (P1 * 5000 >> 15);
        gate_g = 18500 + (P2 * 13500 >> 15);
        gate_inv = (32767 << 4) / (gate_threshold + 1);   /* (the gate's slope, once a block: no divide per sample) */
    }
    if (fx.algo == FX_SIX_VOICE) {
        chorus_base = 480u + (uint32_t)(P2 * 2500 >> 15);
        chorus_depth = 12u + (uint32_t)(P1 * 1100 >> 15);
    }
    if (fx.algo == FX_SERGE_CLOUD) {
        cloud_g = 9000 + (P2 >> 1);
        cloud_damp = 5000 + (P1 * 19000 >> 15);
        cloud_fold = 256 + (P2 >> 6);
        cloud_size = 56 + (P0 >> 8);
        for (k = 0; k < 3u; k++) {
            uint32_t d = 180u + (uint32_t)(P0 >> 7) + k * (110u + (uint32_t)(P1 >> 7));
            if (d + 2u >= fx.rs[k].len) d = fx.rs[k].len - 3u;
            cloud_d[k] = d << 8;
        }
    }
    for (i = 0; i < n; i++) {
        int32_t xl = l[i] >> 1, xr = r[i] >> 1, x = (xl + xr) >> 1, wl = 0, wr = 0;
        e[7] += (xl < 0 ? -xl : xl) + (xr < 0 ? -xr : xr); /* stereo input energy; avoid L/R cancellation */
        switch (fx.algo) {
        case FX_TAPE: {                          /* TAPE ORBIT: modulated tape heads, cross-feedback and saturation */
            uint32_t wob = fx_gl(0, tape_delay << 8) + ((uint32_t)fu_sin_fx(fx.mod, tape_depth) << 8);
            int32_t dl = ln_getq(&fx.a, wob), dr = ln_getq(&fx.b, wob + 173u * 256u);
            int32_t fb_l = (int32_t)((int64_t)dl * tape_fb >> 15), fb_r = (int32_t)((int64_t)dr * tape_fb >> 15);
            wl = fx_soft(dl + (dr >> 3)); wr = fx_soft(dr + (dl >> 3));
            ln_put(&fx.a, fx_soft(xl + fb_l + (fb_r >> 3)));
            ln_put(&fx.b, fx_soft(xr + fb_r + (fb_l >> 3)));
            e[0] += dl < 0 ? -dl : dl; e[1] += dr < 0 ? -dr : dr; break;
        }
        case FX_ENSEMBLE: {                      /* RESONANT ENSEMBLE: three detuned, damped string delays */
            int32_t sum_l = 0, sum_r = 0;
            for (k = 0; k < 3u; k++) {
                uint32_t ph = fx.mod * (uint32_t)(k + 1) + (uint32_t)k * 0x55555555u;
                uint32_t d = (uint32_t)((int32_t)ensemble_base + fu_sin_fx(ph, ensemble_depth)) << 8;
                int32_t y = ln_getq(&fx.rs[k], d);
                fx.rz[k] += (int32_t)((int64_t)(y - fx.rz[k]) * 9000 >> 15);
                ln_put(&fx.rs[k], clamp((x >> 1) + (int32_t)((int64_t)fx.rz[k] * ensemble_fb >> 15), -65534, 65534));
                if (k == 0) { sum_l += y; sum_r += y >> 2; }
                else if (k == 1) { sum_l += y >> 2; sum_r += y; }
                else { sum_l += y >> 1; sum_r += y >> 1; }
                e[k] += y < 0 ? -y : y;
            }
            wl = pr_div2k(sum_l, 1); wr = pr_div2k(sum_r, 1); break;
        }
        case FX_CONST: {                         /* TIME: four taps on the tempo, turning round the stereo field */
            uint32_t step = beat_step;       /* (1/16 .. 1/4 in six steps; calculated once per block) */
            int32_t fb = P1 * 27 >> 5, fbs = 0;   /* (to 0.84: at 0.94 it hardly died) */
            for (k = 0; k < 4u; k++) {
                uint32_t d = step * (k + 1u) >> 1;   /* (v0.2.8: four taps over two TIME steps, so they fit
                                                     * the line: at a whole step each the last ones all clamped) */
                int32_t t, pan;
                if (d >= fx.a.len - 3u)
                    d = fx.a.len - 4u;
                t = ln_getq(k & 1u ? &fx.b : &fx.a, fx_gl(1u + k, d << 8));
                pan = fu_sin_fx(fx.mod + k * 0x40000000u, 16383) + 16384;   /* (where it is round the circle) */
                wl += t * (32767 - pan) >> 16;
                wr += t * pan >> 16;
                e[k] += t < 0 ? -t : t;
                if (k == 3u)
                    fbs = t;
            }
            ln_put(&fx.a, xl + (int32_t)((int64_t)fbs * fb >> 15));
            ln_put(&fx.b, xr + (int32_t)((int64_t)fbs * fb >> 15));
            break;
        }
        case FX_CELEST: {                        /* PITCH: two voices at an interval pair, orbiting, into a delay */
            int32_t v1, v2, p1, p2, dl, dr, fb = P2 * 26 >> 5;
            ln_put(&fx.sl, x);
            v1 = ps_run(&fx.ps[0], &fx.sl, celest_ratio[0]);
            v2 = ps_run(&fx.ps[1], &fx.sl, celest_ratio[1]);
            p1 = fu_sin_fx(fx.mod, 16383) + 16384;   /* (each voice on its own orbit: its place in the field) */
            p2 = fu_sin_fx(fx.mod + (fx.mod >> 1) + 0x80000000u, 16383) + 16384;
            dl = ln_getq(&fx.a, fx_gl(5, celest_dly << 8));
            dr = ln_getq(&fx.b, fx.gl[5] + (331u << 8));
            ln_put(&fx.a, (v1 * (32767 - p1) >> 15) + (v2 * (32767 - p2) >> 15) + (int32_t)((int64_t)dr * fb >> 15));
            ln_put(&fx.b, (v1 * p1 >> 15) + (v2 * p2 >> 15) + (int32_t)((int64_t)dl * fb >> 15));
            wl = (v1 * (32767 - p1) >> 15) + (v2 * (32767 - p2) >> 15) + dl;
            wr = (v1 * p1 >> 15) + (v2 * p2 >> 15) + dr;
            e[0] += v1 < 0 ? -v1 : v1;
            e[1] += v2 < 0 ? -v2 : v2;
            e[2] += dl < 0 ? -dl : dl;
            break;
        }
        case FX_CHOIR: case FX_GARDEN: {         /* SPACE: the FDN, a shifter in its feedback (choir: any interval;
                                                  * garden: an octave up, the shimmer) */
            int32_t ol, or_, sh, in_l = fx.freeze ? 0 : xl, in_r = fx.freeze ? 0 : xr;
            int32_t size = !space_is_choir && fx.freeze ? fx.freeze_size : space_size;   /* (FREEZE holds the geometry) */
            sh = ps_run(&fx.ps[0], &fx.sl, space_ratio);
            fdn_run(&fx.fdn, in_l, in_r, size, clamp(space_g, 0, 32750), !space_is_choir && fx.freeze ? 32767 : 20000,
                    fx.mod, &ol, &or_, space_is_choir ? (int32_t)((int64_t)sh * 9000 >> 15) : 0, (uint8_t)(!space_is_choir && fx.freeze));
            ln_put(&fx.sl, (ol + or_) >> 1);
            wl = ol;
            wr = or_;
            if (fx.algo == FX_GARDEN) {           /* the one-octave shimmer is a parallel return, not extra loop gain */
                int32_t shimmer = (int32_t)((int64_t)sh * P1 >> 16);
                wl += shimmer;
                wr += shimmer;
            }
            for (k = 0; k < 4u; k++) {
                int32_t y = ln_get(&fx.fdn.ln[k], 2u);
                e[k] += y < 0 ? -y : y;
            }
            e[4] += sh < 0 ? -sh : sh;
            break;
        }
        case FX_VELLUM_PLATE: {            /* diffused plate: shared pre-delay and FDN, four scalar all-pass states */
            int32_t dl, dr, ol, or_, x1, x2, x3, x4, y1, y2, y3, y4;
            ln_put(&fx.a, xl); ln_put(&fx.b, xr);
            dl = ln_getq(&fx.a, fx_gl(6, plate_pre << 8)); dr = ln_getq(&fx.b, fx.gl[6]);
            x1 = dl; y1 = fx.ap[0] - (x1 * 21000 >> 15); fx.ap[0] = x1 + (y1 * 21000 >> 15);
            x2 = y1; y2 = fx.ap[1] - (x2 * 17000 >> 15); fx.ap[1] = x2 + (y2 * 17000 >> 15);
            x3 = dr; y3 = fx.ap[2] - (x3 * 21000 >> 15); fx.ap[2] = x3 + (y3 * 21000 >> 15);
            x4 = y3; y4 = fx.ap[3] - (x4 * 17000 >> 15); fx.ap[3] = x4 + (y4 * 17000 >> 15);
            fdn_run(&fx.fdn, x2, y4, 88 + (P0 >> 8), plate_g, plate_damp, fx.mod, &ol, &or_, 0, 0);
            wl = ol + (x2 >> 2);
            wr = or_ + (y4 >> 2);
            e[0] += ol < 0 ? -ol : ol; e[1] += or_ < 0 ? -or_ : or_;
            e[2] += x2 < 0 ? -x2 : x2; e[3] += y4 < 0 ? -y4 : y4;
            break;
        }
        case FX_GATED_HALL: {                /* the FDN tail remains alive; its output passes a musical gate */
            int32_t ol, or_, level = (xl < 0 ? -xl : xl) + (xr < 0 ? -xr : xr), gate;
            fx.gate_env += (level - fx.gate_env) >> (level > fx.gate_env ? 2 : 7);
            gate = clamp((int32_t)(((int64_t)(fx.gate_env - gate_threshold) * gate_inv) >> 4), 0, 32767);
            fdn_run(&fx.fdn, xl, xr, 72 + (P0 >> 8), gate_g, 15000 + (P1 >> 1), fx.mod, &ol, &or_, 0, 0);
            wl = (int32_t)((int64_t)ol * gate >> 15);
            wr = (int32_t)((int64_t)or_ * gate >> 15);
            e[0] += ol < 0 ? -ol : ol; e[1] += or_ < 0 ? -or_ : or_;
            e[2] += gate; e[3] += fx.gate_env;
            break;
        }
        case FX_SIX_VOICE: {                 /* six modulated taps on the existing stereo delay pair */
            int32_t sl = 0, sr = 0;
            ln_put(&fx.a, xl); ln_put(&fx.b, xr);
            for (k = 0; k < 6u; k++) {
                uint32_t ph = fx.mod + (uint32_t)k * 0x2AAAAAAAu + (uint32_t)P2 * k * 0x01000000u;
                int32_t wobble = sine_at(ph);
                uint32_t d = (uint32_t)clamp((int32_t)(k ? fx.gl[7] : fx_gl(7, chorus_base << 8)) +
                                             (int32_t)((int64_t)wobble * chorus_depth >> 7), 8 << 8, ((int32_t)fx.a.len - 4) << 8);
                int32_t tl = ln_getq(&fx.a, d), tr = ln_getq(&fx.b, d + ((k * 37u) << 8));
                if (k & 1u) { sl += tr >> 2; sr += tl >> 2; }
                else { sl += tl >> 2; sr += tr >> 2; }
                e[k] += (tl < 0 ? -tl : tl) + (tr < 0 ? -tr : tr);
            }
            wl = sl; wr = sr;
            break;
        }
        case FX_SERGE_ECHO: {             /* MUTATION: crossed stereo delay, Serge multiplication in the feedback path */
            int32_t dl = ln_getq(&fx.a, fx_gl(8, echo_d[0] << 8)), dr = ln_getq(&fx.b, fx_gl(9, echo_d[1] << 8));
            int32_t cl = pf_serge_cross(dl, dr, echo_fold);
            int32_t cr = pf_serge_cross(dr, dl, echo_fold);
            /* Cross the channels only inside the feedback loop. A dry centre remains
               stable while the two delay orbits exchange and fold their energy. */
            ln_put(&fx.a, xl + (cr * echo_fb >> 15));
            ln_put(&fx.b, xr + (cl * echo_fb >> 15));
            wl = dl + (cl >> 1);
            wr = dr + (cr >> 1);
            e[0] += dl < 0 ? -dl : dl;
            e[1] += dr < 0 ? -dr : dr;
            e[2] += cl < 0 ? -cl : cl;
            e[3] += cr < 0 ? -cr : cr;
            break;
        }
        case FX_SERGE_CLOUD: {             /* MATTER: three tuned feedback combs, Serge cross-product and a small FDN */
            int32_t resonant = 0, delayed, cross, ol, or_;
            ln_put(&fx.sl, x);
            for (k = 0; k < 3u; k++) {
                int32_t y = ln_getq(&fx.rs[k], fx_gl(10u + k, cloud_d[k]));
                fx.rz[k] += (int32_t)((int64_t)(y - fx.rz[k]) * cloud_damp >> 15);
                ln_put(&fx.rs[k], clamp((x >> 2) + (int32_t)((int64_t)fx.rz[k] * cloud_g >> 15),
                                        -65534, 65534));
                resonant += y;
                e[k] += y < 0 ? -y : y;
            }
            delayed = ln_getq(&fx.sl, fx_gl(13, (320u + (uint32_t)(P0 >> 6)) << 8));
            cross = pf_serge_cross(pr_div3(resonant), delayed, cloud_fold);
            fdn_run(&fx.fdn, cross >> 1, cross >> 1, cloud_size, clamp(19000 + (P2 >> 2), 0, 30000),
                    clamp(19000 + (P1 >> 1), 0, 32000), fx.mod, &ol, &or_, 0, 0);
            wl = (resonant >> 1) + ol + (cross >> 2);
            wr = (resonant >> 1) + or_ - (cross >> 2);
            e[3] += cross < 0 ? -cross : cross;
            e[4] += ol < 0 ? -ol : ol;
            break;
        }
        case FX_METAL: {                         /* MATTER: three combs on the note and its fifth and octave, a
                                                  * filter, a small FDN */
            int32_t s = 0, ol, or_, bp;
            for (k = 0; k < 3u; k++) {
                int32_t y;
                uint32_t d = fx_gl(14u + k, metal_d[k]);   /* (period prepared once per block, glided) */
                y = ln_getq(&fx.rs[k], d);
                fx.rz[k] += (int32_t)((int64_t)(y - fx.rz[k]) * metal_damp >> 15);
                ln_put(&fx.rs[k], clamp((x >> 2) + (int32_t)((int64_t)fx.rz[k] * metal_g >> 15), -65534, 65534));
                s += y;
                e[k] += y < 0 ? -y : y;
            }
            bp = svf_bp(&fx.sv[0], s, metal_sv_f, 12000);
            fdn_run(&fx.fdn, bp >> 1, bp >> 1, 40, 20000, 24000, fx.mod, &ol, &or_, 0, 0);
            wl = (s >> 1) + ol;
            wr = (s >> 1) + or_;
            e[3] += ol < 0 ? -ol : ol;
            break;
        }
        case FX_BOTAN: case FX_ALCH: case FX_REVERSE: {
            if (!grain_freeze) {
                if (fx.algo == FX_REVERSE) {
                    ln_put(&fx.a, xl + (int32_t)((int64_t)ln_get(&fx.a, 1600u) * reverse_fb >> 15));
                    ln_put(&fx.b, xr + (int32_t)((int64_t)ln_get(&fx.b, 1600u) * reverse_fb >> 15));
                } else { ln_put(&fx.a, xl); ln_put(&fx.b, xr); }
            }
            if (++fx.gtimer >= grain_every) {          /* a new grain (a leaf) */
                fx.gtimer = 0;
                for (k = 0; k < NGRAIN && fx.gr[k].on; k++) {}
                if (k < NGRAIN) {
                    fxgrain_t *g = &fx.gr[k];
                    uint32_t r2 = lcg(&fx.rnd);
                    g->on = 1;
                    g->age = 0;
                    g->len = fx.algo == FX_BOTAN ? 512u + (uint32_t)P1 / 4u : 2048u + (r2 & 4095u);
                    g->phase_step = 0x80000000u / g->len;  /* (constant for this grain; avoid division per sample) */
                    g->side = (uint8_t)(r2 >> 31);
                    g->pos = (g->len + 256u + (r2 >> 8) % 15000u) << 8;
                    g->speed = (int32_t)fx_ratio(grain_semi) / 16;
                    if (fx.algo == FX_REVERSE || (fx.algo == FX_ALCH && (int32_t)((r2 >> 12) & 32767u) < P0))
                        g->speed = -g->speed;
                }
            }
            for (k = 0; k < NGRAIN; k++) {
                fxgrain_t *g = &fx.gr[k];
                int32_t s, w;
                if (!g->on)
                    continue;
                w = sine_at(g->age * g->phase_step);   /* (sin over the grain: half a turn) */
                w = w * w >> 15;
                s = ln_getq(g->side ? &fx.b : &fx.a, g->pos) * w >> 15;
                /* (the read point moves at speed; the line moves on by one a sample: the delay grows by 1 - speed) */
                g->pos = g->pos + 256u - (uint32_t)g->speed;
                if ((g->pos >> 8) + 4u >= (g->side ? fx.b.len : fx.a.len) || g->pos < (8u << 8))
                    g->on = 0;
                if (++g->age >= g->len)
                    g->on = 0;
                if (g->side)
                    wr += s;
                else
                    wl += s;
                e[k] += s < 0 ? -s : s;
            }
            if (fx.algo == FX_BOTAN) {           /* the echoes on the grains: taps out of the same lines */
                wl += ln_getq(&fx.a, fx_gl(17, botan_d << 8)) * P2 >> 16;
                wr += ln_getq(&fx.b, fx.gl[17] + (997u << 8)) * P2 >> 16;
            }
            if (fx.algo == FX_REVERSE) {
                wl += ln_get(&fx.a, 2800u) * P2 >> 17;
                wr += ln_get(&fx.b, 3371u) * P2 >> 17;
            }
            break;
        }
        case FX_ROOT: { int32_t y0=ln_getq(&fx.rs[0],fx_gl(18,root_d[0]<<8)),y1=ln_getq(&fx.rs[1],fx_gl(19,root_d[1]<<8)),y2=ln_getq(&fx.rs[2],fx_gl(20,root_d[2]<<8)); int32_t m01=(y0+y1)>>1,m12=(y1+y2)>>1,cross=(y0-y2)>>2; ln_put(&fx.rs[0],fx_soft(xl+(int32_t)((int64_t)(y1+(cross>>1))*root_fb>>15)+(int32_t)((int64_t)m12*root_couple>>15))); ln_put(&fx.rs[1],fx_soft(x+(int32_t)((int64_t)(y0+y2)*root_fb>>16)+(int32_t)((int64_t)m01*root_couple>>15))); ln_put(&fx.rs[2],fx_soft(xr+(int32_t)((int64_t)(y1-(cross>>1))*root_fb>>15)+(int32_t)((int64_t)m01*root_couple>>15))); wl=y0+(y1>>1); wr=y2+(y1>>1); e[0]+=fx_abs(y0); e[1]+=fx_abs(y1); e[2]+=fx_abs(y2); break; }
        case FX_MERCURY: { int32_t v[3],sum=0,coupling; for(k=0;k<3u;k++){v[k]=ln_getq(&fx.rs[k],fx_gl(21u+k,mercury_d[k]));sum+=v[k];} coupling=fx_soft((v[0]-v[2])>>2); for(k=0;k<3u;k++){int32_t peer=pr_div2k(sum-v[k],1); fx.rz[k]+=(int32_t)((int64_t)(v[k]-fx.rz[k])*(9000+(P2*18000>>15))>>15); ln_put(&fx.rs[k],fx_soft((x>>2)+(int32_t)((int64_t)fx.rz[k]*mercury_g>>15)+(peer>>2)+(k==1?coupling>>1:0))); e[k]+=fx_abs(v[k]);} wl=(v[0]+v[1])>>1; wr=(v[2]+v[1])>>1; break; }
        case FX_GRAVITY: { uint32_t gq=fx_gl(24,gravity_d<<8); uint32_t d0=gq+((uint32_t)fu_sin_fx(fx.mod,(int32_t)(P2*gravity_d>>20))<<8); uint32_t d1=gq+(gq>>1)+((uint32_t)fu_sin_fx(fx.mod+(fx.mod>>1),(int32_t)(P2*gravity_d>>21))<<8); int32_t a0=ln_getq(&fx.a,d0),a1=ln_getq(&fx.a,d1),b0=ln_getq(&fx.b,d0+(173u<<8)),b1=ln_getq(&fx.b,d1+(251u<<8)),fold=fx_soft((a0+a1+b0+b1)>>1); ln_put(&fx.a,fx_soft(xl+(int32_t)((int64_t)(b1+pr_div3(fold))*gravity_fb>>15))); ln_put(&fx.b,fx_soft(xr+(int32_t)((int64_t)(a1-pr_div3(fold))*gravity_fb>>15))); wl=a0+(a1>>1)+(fold*gravity_warp>>16); wr=b0+(b1>>1)-(fold*gravity_warp>>16); e[0]+=fx_abs(a0); e[1]+=fx_abs(a1); e[2]+=fx_abs(b0); e[3]+=fx_abs(b1); break; }
        case FX_ORGANISM: { int32_t ol,or_,a1,a2,b1,b2; fdn_run(&fx.fdn,fx_soft(xl),fx_soft(xr),space_size,organism_g,18000,fx.mod,&ol,&or_,0,0); a1=svf_bp(&fx.sv[0],ol,1200+(P0*5000>>15),9000); a2=svf_bp(&fx.sv[1],ol,4200+(P0*9000>>15),11000); b1=svf_bp(&fx.sv[2],or_,1200+(P0*5000>>15),9000); b2=svf_bp(&fx.sv[3],or_,4200+(P0*9000>>15),11000); wl=fx_soft((int32_t)((int64_t)(a1+a2)*organism_drive>>16)); wr=fx_soft((int32_t)((int64_t)(b1+b2)*organism_drive>>16)); e[0]+=fx_abs(a1);e[1]+=fx_abs(a2);e[2]+=fx_abs(b1);e[3]+=fx_abs(b2); break; }
        case FX_GLASS: {
            uint32_t ph_l = fx.mod;
            uint32_t ph_r = ph_l + 0x80000000u;
            uint32_t dlq = (uint32_t)((int32_t)glass_delay + fu_sin_fx(ph_l, glass_depth)) << 8;
            uint32_t drq = (uint32_t)((int32_t)glass_delay + fu_sin_fx(ph_r, glass_depth)) << 8;
            int32_t dl = ln_getq(&fx.a, dlq), dr = ln_getq(&fx.b, drq);
            ln_put(&fx.a, xl); ln_put(&fx.b, xr);
            {   int32_t cross = 16384 - (glass_rate >> 1);       /* (WIDTH 0: mono, 127: hard sides) */
                wl = dl + (int32_t)((int64_t)dr * cross >> 15); wr = dr + (int32_t)((int64_t)dl * cross >> 15); }
            e[0] += dl < 0 ? -dl : dl; e[1] += dr < 0 ? -dr : dr;
            break;
        }
        case FX_SHIMMER: {
            int32_t ol, or_, sh;
            sh = ps_run(&fx.ps[0], &fx.sl, shimmer_ratio);
            fdn_run(&fx.fdn, xl, xr, space_size, shimmer_fb, 21000, fx.mod, &ol, &or_,
                    (int32_t)((int64_t)sh * (5000 + (P2 * 7000 >> 15)) >> 15), 0);
            ln_put(&fx.sl, (ol + or_) >> 1);
            /* Keep the octave-up voice audible as a distinct layer, not only
               buried in the FDN feedback input. The shared mono shifter is
               centered; the FDN supplies the stereo space around it. */
            wl = ol + (sh >> 1);
            wr = or_ + (sh >> 1);
            for (k = 0; k < 4u; k++) { int32_t y = ln_get(&fx.fdn.ln[k], 2u); e[k] += y < 0 ? -y : y; }
            e[4] += sh < 0 ? -sh : sh;
            break;
        }
        case FX_GATE: {
            int32_t dl = ln_getq(&fx.a, fx_gl(25, mirror_delay << 8)), dr = ln_getq(&fx.b, fx.gl[25] + (173u << 8));
            int32_t lp_l, lp_r, gate, fb_l, fb_r;
            fx.lp[0] += (int32_t)((int64_t)(dl - fx.lp[0]) * (5000 + (P2 * 18000 >> 15)) >> 15);
            fx.lp[1] += (int32_t)((int64_t)(dr - fx.lp[1]) * (5000 + (P2 * 18000 >> 15)) >> 15);
            lp_l = fx.lp[0]; lp_r = fx.lp[1];
            gate = 16384 + (fu_sin_fx(fx.mod * (1u + (uint32_t)(P2 >> 12)), 16383));
            gate = 32767 - (int32_t)((int64_t)(32767 - gate) * mirror_gate >> 15);
            fb_l = (int32_t)((int64_t)lp_l * mirror_fb >> 15);
            fb_r = (int32_t)((int64_t)lp_r * mirror_fb >> 15);
            ln_put(&fx.a, xl + fb_r); ln_put(&fx.b, xr + fb_l);
            wl = (int32_t)((int64_t)lp_l * gate >> 15);
            wr = (int32_t)((int64_t)lp_r * gate >> 15);
            e[0] += lp_l < 0 ? -lp_l : lp_l; e[1] += lp_r < 0 ? -lp_r : lp_r;
            break;
        }
        case FX_FORMANT: {
            int32_t dl = ln_getq(&fx.a, fx_gl(25, mirror_delay << 8)), dr = ln_getq(&fx.b, fx.gl[25] + (251u << 8));
            int32_t l1 = svf_bp(&fx.sv[0], dl, formant_f1, 11000);
            int32_t l2 = svf_bp(&fx.sv[1], dl, formant_f2, 11000);
            int32_t r1 = svf_bp(&fx.sv[2], dr, formant_f1, 11000);
            int32_t r2 = svf_bp(&fx.sv[3], dr, formant_f2, 11000);
            int32_t fl = (l1 + l2) >> 1, fr = (r1 + r2) >> 1;
            ln_put(&fx.a, xl + (int32_t)((int64_t)fl * formant_fb >> 15));
            ln_put(&fx.b, xr + (int32_t)((int64_t)fr * formant_fb >> 15));
            wl = fl; wr = fr;
            e[0] += l1 < 0 ? -l1 : l1; e[1] += l2 < 0 ? -l2 : l2;
            e[2] += r1 < 0 ? -r1 : r1; e[3] += r2 < 0 ? -r2 : r2;
            (void)formant_damp;
            break;
        }
        case FX_HARMONIC: {
            int32_t v1, v2, pan, dl, dr;
            ln_put(&fx.sl, x);
            v1 = ps_run(&fx.ps[0], &fx.sl, harmonic_ratio[0]);
            v2 = ps_run(&fx.ps[1], &fx.sl, harmonic_ratio[1]);
            pan = fu_sin_fx(fx.mod, 16383) + 16384;
            dl = ln_getq(&fx.a, fx_gl(26, harmonic_delay << 8)); dr = ln_getq(&fx.b, fx.gl[26] + (257u << 8));
            wl = (v1 * (32767 - pan) >> 15) + (v2 * pan >> 15) + dl;
            wr = (v1 * pan >> 15) + (v2 * (32767 - pan) >> 15) + dr;
            ln_put(&fx.a, (v1 * (32767 - pan) >> 15) + (v2 * pan >> 15) + (int32_t)((int64_t)dr * harmonic_fb >> 15));
            ln_put(&fx.b, (v1 * pan >> 15) + (v2 * (32767 - pan) >> 15) + (int32_t)((int64_t)dl * harmonic_fb >> 15));
            e[0] += v1 < 0 ? -v1 : v1; e[1] += v2 < 0 ? -v2 : v2; e[2] += dl < 0 ? -dl : dl;
            break;
        }
        case FX_ORGANIC: {                       /* TEXTURE: an FDN through two formant filters and a drive */
            int32_t ol, or_, a1, a2, b1, b2;
            fdn_run(&fx.fdn, xl, xr, 64 + (P1 >> 8), 18000 + (P1 >> 2), 22000, fx.mod, &ol, &or_, 0, 0);
            a1 = svf_bp(&fx.sv[0], ol, organic_f1, 9000);
            a2 = svf_bp(&fx.sv[1], ol, organic_f2, 9000);
            b1 = svf_bp(&fx.sv[2], or_, organic_f1, 9000);
            b2 = svf_bp(&fx.sv[3], or_, organic_f2, 9000);
            wl = (a1 + a2) >> 1;
            wr = (b1 + b2) >> 1;
            if (organic_has_drive) {               /* DRIVE */
                wl = fx_soft_adaa((int32_t)((int64_t)wl * organic_drive >> 15), &fx.adaa[0]);
                wr = fx_soft_adaa((int32_t)((int64_t)wr * organic_drive >> 15), &fx.adaa[1]);
            }
            e[0] += a1 < 0 ? -a1 : a1;
            e[1] += a2 < 0 ? -a2 : a2;
            e[2] += b1 < 0 ? -b1 : b1;
            e[3] += b2 < 0 ? -b2 : b2;
            break;
        }
        case FX_FRACTAL: {                       /* RHYTHM: eight star taps a bar's half; each repeats at half the
                                                  * distance, quieter (the fractal) */
            uint32_t step = beat_step;       /* (tempo division prepared once per block) */
            int32_t fb = 13000 + (P1 * 17000 >> 15), g = 32767, sum = 0;   /* (0.4 .. 0.92: at 0 it was dry) */
            ln_put(&fx.a, xl);
            ln_put(&fx.b, xr);
            for (k = 1; k < 8u; k++) {
                uint32_t d = step * k >> 2;      /* (TIME sets the grid, a quarter of its step: seven taps in
                                                  * the line; at step x k only one or two fitted, STARS was dead) */
                int32_t t;
                uint32_t dq;
                if (d >= fx.a.len - 3u)
                    break;
                dq = fx_gl(26u + k, d << 8);     /* (slots 27 .. 33) */
                g = (int32_t)((int64_t)g * fb >> 15);
                if (!(fractal_stars & (uint8_t)(1u << k)))
                    continue;
                t = (ln_getq(&fx.a, dq) + ln_getq(&fx.b, dq)) >> 1;
                t = (int32_t)((int64_t)t * g >> 15);
                sum += t;
                if (k & 1u)
                    wl += t;
                else
                    wr += t;
                e[k] += t < 0 ? -t : t;
                if ((d >> 1) > 8u) {             /* (and its half: the echo of the echo) */
                    int32_t h = ln_getq(k & 1u ? &fx.b : &fx.a, dq >> 1) * g >> 16;
                    wl += h;
                    wr += h;
                }
            }
            (void)sum;
            break;
        }
        default:
            break;
        }
        wl = wl * wet_gain >> 8;
        wr = wr * wet_gain >> 8;
        /* (v0.3.9: the wet rounded off, not cut: grains piling up, a hot model into a long tail, used to hit the hard
         * clamp, a click each time) */
        wl = fx_soft(wl);                        /* (continuous: near straight to a third of the scale) */
        wr = fx_soft(wr);
        l[i] += ((int32_t)((int64_t)(wl - xl) * mix >> 15)) * 2;   /* (dry -> wet by MIX) */
        r[i] += ((int32_t)((int64_t)(wr - xr) * mix >> 15)) * 2;
    }
    for (k = 0; k < 8u; k++)                     /* (the drawing's energies: a block's mean, smoothed) */
        fx.vis[k] += (e[k] / (int32_t)n - fx.vis[k]) >> 2;
    {
        /* (v0.2.8: every motion kept under ~7 Hz and every pitch swing under a few semitones: TAPE,
         * HARMONIC, GLASS and GRAVITY reached 17..25 Hz, a warble rather than a motion) */
        uint32_t rate = fx.algo == FX_CONST ? 20000u + (uint32_t)P2 * 40u :
                        fx.algo == FX_CELEST ? 30000u + (uint32_t)P1 * 50u :
                        fx.algo == FX_TAPE ? 8000u + (uint32_t)P2 * 45u :
                        fx.algo == FX_ENSEMBLE ? 8000u + (uint32_t)P1 * 40u :
                        fx.algo == FX_GLASS ? 10000u + (uint32_t)P0 * 30u :
                        fx.algo == FX_HARMONIC ? 10000u + (uint32_t)P2 * 50u : fx.algo == FX_ROOT ? 9000u+(uint32_t)P1*180u : fx.algo == FX_MERCURY ? 7000u+(uint32_t)P2*120u : fx.algo == FX_GRAVITY ? 5000u+(uint32_t)P2*20u : fx.algo == FX_ORGANISM ? 11000u+(uint32_t)P1*120u :
                        fx.algo == FX_SIX_VOICE ? 5000u + (uint32_t)P0 * 240u : 25000u;
        /* (v0.5.2: locked to the beat: the cycle of 2^j beats nearest the free rate, 1/4 .. 64 beats) */
        uint32_t want = rate / 2u, inc;
        int32_t j = 6;
        while (j > -2 && (j >= 0 ? blk.beat_inc >> (uint32_t)j : blk.beat_inc << (uint32_t)-j) * 3u < want * 2u)
            j--;
        inc = j >= 0 ? blk.beat_inc >> (uint32_t)j : blk.beat_inc << (uint32_t)-j;
        fx.mod = sync_pll(fx.mod, inc * n, beat_shr(j));   /* (the slow motion inside: orbits, rotation, the FDN's wobble) */
    }
}


/* --------------------------------------------------------- reverb layer ---
 * A second, serial stage after the FX atlas. It reuses the DP/4-inspired FDN,
 * Hadamard diffusion, damping, modulated delay reads and the same pitch
 * shifter. Its own pool memory keeps it independent of the first FX layer. */
#define REVN 16384u
static int16_t revbuf[REVN] FX_POOL;
enum { REV_VESSEL, REV_CATHEDRAL, REV_SILVER, REV_ASCENSION, NREV };
static const char *const REV_NAME[NREV] = {"VESSEL", "CATHEDRAL", "SILVER PLATE", "ASCENSION"};
static const char *const REV_KNOB[NREV][4] = {
    {"DRY/WET", "SIZE", "DECAY", "DAMPING"},
    {"DRY/WET", "SIZE", "DECAY", "DAMPING"},
    {"DRY/WET", "SIZE", "DECAY", "DAMPING"},
    {"DRY/WET", "SIZE", "SHIMMER", "DAMPING"}
};
static struct {
    uint8_t algo;
    int32_t p[4], fade;
    uint32_t mod;
    fxfdn_t fdn;
    fxline_t pitch;
    fxps_t ps;
    int32_t vis[4];
} rev;

static void rev_reset(void)
{
    uint32_t i, k, base = 0;
    for (i = 0; i < REVN; i++)
        revbuf[i] = 0;
    for (k = 0; k < 4u; k++) {
        rev.fdn.ln[k].base = base;
        rev.fdn.ln[k].len = 3000u;
        rev.fdn.ln[k].w = 0;
        rev.fdn.z[k] = 0;
        base += 3000u;
    }
    rev.pitch.base = 12000u;
    rev.pitch.len = 4096u;
    rev.pitch.w = 0;
    rev.ps.p = 0;
    rev.fdn.size_q16 = 0;                        /* (the size starts where it is asked, then glides) */
    rev.algo = (uint8_t)(sys.rev_algo % NREV);
    rev.fade = 0;
    rev.mod = 0;
    for (k = 0; k < 4u; k++) {
        rev.p[k] = (int32_t)(sys.rev[k] & 127u) * 258;
        rev.vis[k] = 0;
    }
}

static void rev_block(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, k;
    int32_t size, decay, damp, mix;
    uint8_t algo = (uint8_t)(sys.rev_algo % NREV);
    if (algo != rev.algo) {
        rev.algo = algo;
        rev.fade = 0;
    }
    rev.fade = rev.fade + 768 > 32767 ? 32767 : rev.fade + 768;
    for (k = 0; k < 4u; k++)
        rev.p[k] += pr_div2k((int32_t)(sys.rev[k] & 127u) * 258 - rev.p[k], 3);
    if (!(sys.rev[0] & 127u) && rev.p[0] < 64) {   /* fully dry and settled: no work (v0.2.7); it fades in again */
        rev.fade = 0;
        for (k = 0; k < 4u; k++)
            rev.vis[k] -= rev.vis[k] >> 3;
        return;
    }
    if (!rev.fade) {
        for (k = 0; k < 4u; k++)
            rev.vis[k] -= rev.vis[k] >> 3;
        return;
    }
    mix = (int32_t)((int64_t)rev.p[0] * rev.fade >> 15); /* 0 = fully dry / equivalent to reverb off */
    size = 160 + (rev.p[1] * 352 >> 15);          /* 0.625 .. 2.0 */
    decay = rev.p[2];
    damp = rev.p[3];
    for (i = 0; i < n; i++) {
        int32_t xl = l[i] >> 1, xr = r[i] >> 1, in_l = xl, in_r = xr;
        int32_t ol, or_, wet_l, wet_r, g, tone, extra = 0;
        if (algo == REV_ASCENSION) {
            ln_put(&rev.pitch, (xl + xr) >> 1);
            extra = (int32_t)((int64_t)ps_run(&rev.ps, &rev.pitch, 8192u) * rev.p[2] >> 15);
            in_l += extra >> 1;
            in_r += extra >> 1;
        }
        /* Each world has its own feedback law and damping character. */
        if (algo == REV_VESSEL) {
            g = 19000 + (decay * 6500 >> 15);
            tone = 8000 + (damp * 23000 >> 15);
        } else if (algo == REV_CATHEDRAL) {
            g = 24500 + (decay * 7200 >> 15);
            tone = 5000 + (damp * 24500 >> 15);
        } else if (algo == REV_SILVER) {
            g = 22500 + (decay * 6800 >> 15);
            tone = 14000 + (damp * 18000 >> 15);
        } else if (algo == REV_ASCENSION) {
            g = 29600;                            /* the pitch-shift send, not decay, is its second control */
            tone = 7000 + (damp * 21000 >> 15);
        } else {
            g = 23500 + (decay * 6900 >> 15);
            tone = 7000 + (damp * 21000 >> 15);
        }
        fdn_run(&rev.fdn, in_l, in_r, size, g, tone, rev.mod, &ol, &or_, 0, 0);
        wet_l = ol;
        wet_r = or_;
        if (algo == REV_SILVER) {                 /* a brighter, denser plate-like return */
            wet_l += (ol + or_) >> 3;
            wet_r += (or_ + ol) >> 3;
        }
        l[i] += (int32_t)((int64_t)(wet_l - xl) * mix >> 15) * 2;
        r[i] += (int32_t)((int64_t)(wet_r - xr) * mix >> 15) * 2;
        rev.vis[0] += ((ol < 0 ? -ol : ol) - rev.vis[0]) >> 5;
        rev.vis[1] += ((or_ < 0 ? -or_ : or_) - rev.vis[1]) >> 5;
        rev.vis[2] += ((extra < 0 ? -extra : extra) - rev.vis[2]) >> 5;
        rev.vis[3] += ((wet_l < 0 ? -wet_l : wet_l) - rev.vis[3]) >> 5;
    }
    rev.mod += (18000u + (uint32_t)rev.p[1] * 2u) * n / CTL * 16u;
}
