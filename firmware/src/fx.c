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

enum { FX_OFF, FX_CONST, FX_CELEST, FX_CHOIR, FX_GARDEN, FX_METAL, FX_BOTAN, FX_ALCH, FX_ORGANIC, FX_FRACTAL, FX_SERGE_CLOUD, FX_SERGE_ECHO, FX_VELLUM_PLATE, FX_GATED_HALL, FX_SIX_VOICE, NFX };
enum { W_NONE, W_TIME, W_PITCH, W_SPACE, W_MATTER, W_MUTATION, W_TEXTURE, W_RHYTHM };
static const char *const FX_NAME[NFX] = {"FX OFF", "MOVING CONSTELLATION", "CELESTIAL VOICE", "FRACTAL CHOIR",
                                         "INFINITE GARDEN", "LIQUID METAL", "BOTANICAL ECHO", "TIME ALCHEMIST",
                                         "ORGANIC SPACE", "FRACTAL ECHO", "SERGE RESONANT CLOUD", "SERGE FOLD ECHO", "VELLUM PLATE", "GATED CATHEDRAL", "SIX VOICE ENSEMBLE"};
static const uint8_t FX_WORLD[NFX] = {W_NONE, W_TIME, W_PITCH, W_SPACE, W_SPACE, W_MATTER, W_MUTATION, W_MUTATION,
                                      W_TEXTURE, W_RHYTHM, W_MATTER, W_MUTATION, W_SPACE, W_SPACE, W_TIME};
static const uint16_t FX_GAIN[NFX] = {256, 384, 205, 102, 256, 180, 614, 690, 102, 512, 205, 205, 256, 256, 256};   /* (the wet levelled with
                                                  * the dry, measured: tests/liminal_test.c fx_tests; Q8) */
static const char *const FX_KNOB[NFX][4] = {   /* (the knobs' names, shown while one turns) */
    {"TIME", "FEEDBACK", "MOTION", "MIX"}, {"TIME", "FEEDBACK", "MOTION", "MIX"}, {"INTERVAL", "ORBIT", "DELAY", "MIX"},
    {"SIZE", "PITCH", "DECAY", "MIX"}, {"SIZE", "SHIMMER", "FREEZE", "MIX"}, {"TUNE", "DECAY", "TONE", "MIX"},
    {"DENSITY", "GRAIN", "ECHO", "MIX"}, {"REVERSE", "PITCH", "FREEZE", "MIX"}, {"VOWEL", "SIZE", "DRIVE", "MIX"},
    {"TIME", "FEEDBACK", "STARS", "MIX"}, {"INTERVAL", "DAMP", "RETURN", "MIX"}, {"TIME", "FEEDBACK", "FOLD", "MIX"}, {"PREDELAY", "DECAY", "DAMP", "MIX"}, {"SIZE", "GATE", "DECAY", "MIX"}, {"RATE", "DEPTH", "SPREAD", "MIX"}};
static const char *const FX_WORLD_NAME[8] = {"", "TIME", "PITCH", "SPACE", "MATTER", "MUTATION", "TEXTURE", "RHYTHM"};

typedef struct { uint32_t base, len, w; } fxline_t;
static inline int32_t fu_sin_fx(uint32_t ph, int32_t r) { return sine_at(ph) * r >> 15; }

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
typedef struct { fxline_t ln[4]; int32_t z[4]; } fxfdn_t;
static const uint16_t FDN_LEN[4] = {1499, 1877, 2129, 2539};
static void fdn_run(fxfdn_t *f, int32_t in_l, int32_t in_r, int32_t size_q8, int32_t g_q15, int32_t damp_q15,
                    uint32_t mod, int32_t *out_l, int32_t *out_r, int32_t extra)
{
    int32_t y[4], h[4], k;
    for (k = 0; k < 4; k++) {
        uint32_t d = (uint32_t)(FDN_LEN[k] * size_q8 >> 8);
        uint32_t dq = (d << 8) + (uint32_t)(fu_sin_fx(mod + (uint32_t)k * 0x40000000u, 3 << 8) + (3 << 8));   /* (orbit) */
        if ((dq >> 8) + 2u >= f->ln[k].len)
            dq = (f->ln[k].len - 3u) << 8;
        y[k] = ln_getq(&f->ln[k], dq);
    }
    h[0] = (y[0] + y[1] + y[2] + y[3]) >> 1;     /* (Hadamard / 2: energy kept) */
    h[1] = (y[0] - y[1] + y[2] - y[3]) >> 1;
    h[2] = (y[0] + y[1] - y[2] - y[3]) >> 1;
    h[3] = (y[0] - y[1] - y[2] + y[3]) >> 1;
    for (k = 0; k < 4; k++) {
        f->z[k] += (int32_t)((int64_t)(h[k] - f->z[k]) * damp_q15 >> 15);   /* (damping: a one-pole low-pass) */
        ln_put(&f->ln[k], clamp(((k & 1) ? in_r : in_l) + extra + (int32_t)((int64_t)f->z[k] * g_q15 >> 15),
                                -65534, 65534));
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
    return (v - t * 4 / 27) * 2;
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
    int32_t y = (sum >> 1) - cubic / 27;
    *x0p = v;
    return y * 2;
}

/* the grains: windows read from the main lines, forward or reversed, pitched */
#define NGRAIN 6u
typedef struct { uint32_t pos, len, age; int32_t speed; uint8_t on, side; } fxgrain_t;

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
    int32_t ap[4], gate_env;              /* tiny diffuser and envelope state; no extra audio pool */
    int32_t vis[8];                              /* for the drawing: energies (taps, lines, grains ...), Q15-ish */
    uint8_t freeze;
} fx;

static void fx_layout(uint32_t algo)             /* where each block's lines lie in the shared memory */
{
    uint32_t k;
    fx.a.base = 0; fx.a.len = 40000u;
    fx.b.base = 40000u; fx.b.len = 40000u;
    if (algo == FX_CHOIR || algo == FX_GARDEN || algo == FX_METAL || algo == FX_ORGANIC || algo == FX_SERGE_CLOUD || algo == FX_VELLUM_PLATE || algo == FX_GATED_HALL) {   /* (FDN in the main's place) */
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
    if (algo == FX_CELEST) {                     /* (the harmonizer's source, then its delay) */
        fx.sl.base = 0; fx.sl.len = 8192u;
        fx.a.base = 8192u; fx.a.len = 36000u;
        fx.b.base = 44192u; fx.b.len = 36000u;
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
    fx.freeze = 0;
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
static inline int fx_star(uint32_t k, int32_t stars) { return (int32_t)((k * 2654435761u >> 9 & 127u) * 258u) < stars || k == 0u; }

/* --------------------------------------------------------------- run --- */
static void fx_block(int32_t *l, int32_t *r, uint32_t n)
{
    static const int8_t METAL_RS[3] = {0, 7, 12};
    uint32_t i, k, tempo_step = 0, metal_d[3] = {0, 0, 0}, grain_every = 0;
    int32_t P0, P1, P2, mix, e[8] = {0};
    int32_t metal_g = 0, metal_damp = 0, metal_cutoff = 0;
    uint32_t cloud_d[3] = {0, 0, 0}, echo_d[2] = {0, 0};
    int32_t cloud_g = 0, cloud_damp = 0, cloud_fold = 0, cloud_size = 0;
    int32_t echo_fb = 0, echo_fold = 0;
    uint32_t plate_pre = 0, chorus_base = 0, chorus_depth = 0;
    int32_t plate_g = 0, plate_damp = 0, gate_threshold = 0, gate_g = 0;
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
        fx.p[k] += ((int32_t)(sys.fx[k] & 127u) * 258 - fx.p[k]) / 8;
    if (fx.algo == FX_OFF || fx.clear < FXN) {
        for (k = 0; k < 8u; k++)
            fx.vis[k] -= fx.vis[k] >> 3;
        return;
    }
    P0 = clamp(fx.p[0] + blk.mod[9] * 258, 0, 32767);
    P1 = clamp(fx.p[1] + blk.mod[10] * 258, 0, 32767);
    P2 = fx.p[2];
    mix = (int32_t)((int64_t)clamp(fx.p[3] + blk.mod[11] * 258, 0, 32767) * fx.fade >> 15);
    /* Tempo and note-derived delays are constant for this whole audio block.
       Resolve them once here, not once per sample in the effect switch. */
    if (fx.algo == FX_CONST || fx.algo == FX_FRACTAL)
        tempo_step = (uint32_t)(60u * 44118u / (uint32_t)clamp(sys.bpm, 40, 240)) >>
                     (3u - (uint32_t)(P0 * 3 >> 15));
    if (fx.algo == FX_METAL) {
        int32_t tune = (int32_t)sys.last_note < 128 ? (int32_t)sys.last_note : 60;
        metal_g = 26000 + (P1 * 6600 >> 15);
        metal_damp = 6000 + (P2 * 24000 >> 15);
        metal_cutoff = 3000 + (P2 * 12000 >> 15);
        tune += ((P0 * 25) >> 15) - 12;
        for (k = 0; k < 3u; k++) {
            int32_t nn = clamp(tune + METAL_RS[k], 24, 108);
            uint32_t d = 0xFFFFFFFFu / (NOTE_INC[nn] >> 8);
            if ((d >> 8) + 2u >= fx.rs[k].len)
                d = (fx.rs[k].len - 3u) << 8;
            metal_d[k] = d;
        }
    }
    if (fx.algo == FX_BOTAN || fx.algo == FX_ALCH)
        grain_every = fx.algo == FX_BOTAN ? 600u + (uint32_t)(32767 - P0) / 8u : 1500u;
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
        plate_g = 18500 + (P1 * 13500 >> 15);
        plate_damp = 5000 + (P2 * 24500 >> 15);
    }
    if (fx.algo == FX_GATED_HALL) {
        gate_threshold = 300 + (P1 * 5000 >> 15);
        gate_g = 18500 + (P2 * 13500 >> 15);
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
        switch (fx.algo) {
        case FX_CONST: {                         /* TIME: four taps on the tempo, turning round the stereo field */
            uint32_t step = tempo_step;            /* (1/32 .. 1/4; resolved once per block) */
            int32_t fb = P1 * 30 >> 5, fbs = 0;
            for (k = 0; k < 4u; k++) {
                uint32_t d = step * (k + 1u);
                int32_t t, pan;
                if (d >= fx.a.len - 2u)
                    d = fx.a.len - 3u;
                t = ln_get(k & 1u ? &fx.b : &fx.a, d);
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
            static const int8_t PAIR[8][2] = {{-12, 7}, {3, 7}, {4, 7}, {5, 12}, {7, 12}, {-5, 7}, {12, 19}, {7, 24}};
            const int8_t *pr = PAIR[(P0 * 8) >> 15 & 7];
            int32_t v1, v2, p1, p2, dl, dr, fb = P2 * 26 >> 5;
            uint32_t dly = 2000u + (uint32_t)(P2 >> 1);
            ln_put(&fx.sl, x);
            v1 = ps_run(&fx.ps[0], &fx.sl, fx_ratio(pr[0]));
            v2 = ps_run(&fx.ps[1], &fx.sl, fx_ratio(pr[1]));
            p1 = fu_sin_fx(fx.mod, 16383) + 16384;   /* (each voice on its own orbit: its place in the field) */
            p2 = fu_sin_fx(fx.mod * 3u / 2u + 0x80000000u, 16383) + 16384;
            dl = ln_get(&fx.a, dly);
            dr = ln_get(&fx.b, dly + 331u);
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
            int32_t ol, or_, sh, g, in_l = xl, in_r = xr, size = 96 + (P0 >> 7);   /* (size 0.37 .. 1.37) */
            uint32_t ratio;
            if (fx.algo == FX_CHOIR) {
                ratio = fx_ratio(((P1 * 25) >> 15) - 12);
                g = 16000 + (P2 >> 1);           /* (decay: 0.49 .. 0.99) */
            } else {
                ratio = 8192u;
                fx.freeze = P2 > 28000;
                g = fx.freeze ? 32750 : 16000 + (P2 >> 1);
                if (fx.freeze)
                    in_l = in_r = 0;             /* (FREEZE: nothing new comes in; what is there holds) */
            }
            sh = ps_run(&fx.ps[0], &fx.sl, ratio);
            fdn_run(&fx.fdn, in_l, in_r, size, clamp(g, 0, 32750), 20000, fx.mod, &ol, &or_,
                    fx.algo == FX_CHOIR ? sh >> 1 : (int32_t)((int64_t)sh * P1 >> 16));
            ln_put(&fx.sl, (ol + or_) >> 1);
            wl = ol;
            wr = or_;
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
            dl = ln_get(&fx.a, plate_pre); dr = ln_get(&fx.b, plate_pre);
            x1 = dl; y1 = fx.ap[0] - (x1 * 21000 >> 15); fx.ap[0] = x1 + (y1 * 21000 >> 15);
            x2 = y1; y2 = fx.ap[1] - (x2 * 17000 >> 15); fx.ap[1] = x2 + (y2 * 17000 >> 15);
            x3 = dr; y3 = fx.ap[2] - (x3 * 21000 >> 15); fx.ap[2] = x3 + (y3 * 21000 >> 15);
            x4 = y3; y4 = fx.ap[3] - (x4 * 17000 >> 15); fx.ap[3] = x4 + (y4 * 17000 >> 15);
            fdn_run(&fx.fdn, x2, y4, 88 + (P0 >> 8), plate_g, plate_damp, fx.mod, &ol, &or_, 0);
            wl = ol + (x2 >> 2);
            wr = or_ + (y4 >> 2);
            e[0] += ol < 0 ? -ol : ol; e[1] += or_ < 0 ? -or_ : or_;
            e[2] += x2 < 0 ? -x2 : x2; e[3] += y4 < 0 ? -y4 : y4;
            break;
        }
        case FX_GATED_HALL: {                /* the FDN tail remains alive; its output passes a musical gate */
            int32_t ol, or_, level = (xl < 0 ? -xl : xl) + (xr < 0 ? -xr : xr), gate;
            fx.gate_env += (level - fx.gate_env) >> (level > fx.gate_env ? 2 : 7);
            gate = clamp((fx.gate_env - gate_threshold) * 32767 / (gate_threshold + 1), 0, 32767);
            fdn_run(&fx.fdn, xl, xr, 72 + (P0 >> 8), gate_g, 15000 + (P1 >> 1), fx.mod, &ol, &or_, 0);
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
                uint32_t d = (uint32_t)clamp((int32_t)chorus_base + (int32_t)((int64_t)wobble * chorus_depth >> 15),
                                             8, (int32_t)fx.a.len - 4);
                int32_t tl = ln_get(&fx.a, d), tr = ln_get(&fx.b, d + k * 37u);
                if (k & 1u) { sl += tr >> 2; sr += tl >> 2; }
                else { sl += tl >> 2; sr += tr >> 2; }
                e[k] += (tl < 0 ? -tl : tl) + (tr < 0 ? -tr : tr);
            }
            wl = sl; wr = sr;
            break;
        }
        case FX_SERGE_ECHO: {             /* MUTATION: crossed stereo delay, Serge multiplication in the feedback path */
            int32_t dl = ln_get(&fx.a, echo_d[0]), dr = ln_get(&fx.b, echo_d[1]);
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
                int32_t y = ln_getq(&fx.rs[k], cloud_d[k]);
                fx.rz[k] += (int32_t)((int64_t)(y - fx.rz[k]) * cloud_damp >> 15);
                ln_put(&fx.rs[k], clamp((x >> 2) + (int32_t)((int64_t)fx.rz[k] * cloud_g >> 15),
                                        -65534, 65534));
                resonant += y;
                e[k] += y < 0 ? -y : y;
            }
            delayed = ln_get(&fx.sl, 320u + (uint32_t)(P0 >> 6));
            cross = pf_serge_cross(resonant / 3, delayed, cloud_fold);
            fdn_run(&fx.fdn, cross >> 1, cross >> 1, cloud_size, clamp(19000 + (P2 >> 2), 0, 30000),
                    clamp(19000 + (P1 >> 1), 0, 32000), fx.mod, &ol, &or_, 0);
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
                y = ln_getq(&fx.rs[k], metal_d[k]);
                fx.rz[k] += (int32_t)((int64_t)(y - fx.rz[k]) * metal_damp >> 15);
                ln_put(&fx.rs[k], clamp((x >> 2) + (int32_t)((int64_t)fx.rz[k] * metal_g >> 15), -65534, 65534));
                s += y;
                e[k] += y < 0 ? -y : y;
            }
            bp = svf_bp(&fx.sv[0], s, metal_cutoff, 12000);
            fdn_run(&fx.fdn, bp >> 1, bp >> 1, 40, 20000, 24000, fx.mod, &ol, &or_, 0);
            wl = (s >> 1) + ol;
            wr = (s >> 1) + or_;
            e[3] += ol < 0 ? -ol : ol;
            break;
        }
        case FX_BOTAN: case FX_ALCH: {           /* MUTATION: grains from the main lines; BOTANICAL: echoed by taps;
                                                  * ALCHEMIST: reversed, pitched, freezable */
            uint32_t every = grain_every;
            int32_t semi = fx.algo == FX_ALCH ? ((P1 * 25) >> 15) - 12 : 0;
            fx.freeze = fx.algo == FX_ALCH && P2 > 28000;
            if (!fx.freeze) {
                ln_put(&fx.a, xl);
                ln_put(&fx.b, xr);
            }
            if (++fx.gtimer >= every) {          /* a new grain (a leaf) */
                fx.gtimer = 0;
                for (k = 0; k < NGRAIN && fx.gr[k].on; k++) {}
                if (k < NGRAIN) {
                    fxgrain_t *g = &fx.gr[k];
                    uint32_t r2 = lcg(&fx.rnd);
                    g->on = 1;
                    g->age = 0;
                    g->len = fx.algo == FX_BOTAN ? 512u + (uint32_t)P1 / 4u : 2048u + (r2 & 4095u);
                    g->side = (uint8_t)(r2 >> 31);
                    g->pos = (g->len + 256u + (r2 >> 8) % 15000u) << 8;
                    g->speed = (int32_t)fx_ratio(semi) / 16;   /* (Q8 samples a sample) */
                    if (fx.algo == FX_ALCH && (int32_t)((r2 >> 12) & 32767u) < P0)
                        g->speed = -g->speed;    /* REVERSE: this grain backwards */
                }
            }
            for (k = 0; k < NGRAIN; k++) {
                fxgrain_t *g = &fx.gr[k];
                int32_t s, w;
                if (!g->on)
                    continue;
                w = sine_at(g->age * (0x80000000u / g->len));   /* (sin over the grain: half a turn) */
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
                uint32_t d = 3000u + (uint32_t)P2 / 2u;
                wl += ln_get(&fx.a, d) * P2 >> 16;
                wr += ln_get(&fx.b, d + 997u) * P2 >> 16;
            }
            break;
        }
        case FX_ORGANIC: {                       /* TEXTURE: an FDN through two formant filters and a drive */
            static const int16_t VF[5][2] = {{1400, 4058}, {2333, 4663}, {3498, 5686}, {2240, 8840}, {1400, 10686}};
            int32_t ol, or_, pos = P0 * 4 >> 7, kv = pos >> 8, f = pos & 255, f1, f2, a1, a2, b1, b2;
            if (kv >= 4) { kv = 3; f = 256; }
            f1 = VF[kv][0] + ((VF[kv + 1][0] - VF[kv][0]) * f >> 8);
            f2 = VF[kv][1] + ((VF[kv + 1][1] - VF[kv][1]) * f >> 8);
            fdn_run(&fx.fdn, xl, xr, 64 + (P1 >> 8), 18000 + (P1 >> 2), 22000, fx.mod, &ol, &or_, 0);
            a1 = svf_bp(&fx.sv[0], ol, f1, 9000);
            a2 = svf_bp(&fx.sv[1], ol, f2, 9000);
            b1 = svf_bp(&fx.sv[2], or_, f1, 9000);
            b2 = svf_bp(&fx.sv[3], or_, f2, 9000);
            wl = (a1 + a2) >> 1;
            wr = (b1 + b2) >> 1;
            if (P2 > 600) {                      /* DRIVE */
                wl = fx_soft_adaa((int32_t)((int64_t)wl * (32768 + P2 * 3) >> 15), &fx.lp[0]);
                wr = fx_soft_adaa((int32_t)((int64_t)wr * (32768 + P2 * 3) >> 15), &fx.lp[1]);
            }
            e[0] += a1 < 0 ? -a1 : a1;
            e[1] += a2 < 0 ? -a2 : a2;
            e[2] += b1 < 0 ? -b1 : b1;
            e[3] += b2 < 0 ? -b2 : b2;
            break;
        }
        case FX_FRACTAL: {                       /* RHYTHM: eight star taps a bar's half; each repeats at half the
                                                  * distance, quieter (the fractal) */
            uint32_t step = tempo_step;
            int32_t fb = P1 * 28 >> 5, g = 32767, sum = 0;
            ln_put(&fx.a, xl);
            ln_put(&fx.b, xr);
            for (k = 1; k < 8u; k++) {
                uint32_t d = step * k;
                int32_t t;
                if (d >= fx.a.len - 2u)
                    break;
                g = (int32_t)((int64_t)g * fb >> 15);
                if (!fx_star(k, P2))
                    continue;
                t = (ln_get(&fx.a, d) + ln_get(&fx.b, d)) >> 1;
                t = (int32_t)((int64_t)t * g >> 15);
                sum += t;
                if (k & 1u)
                    wl += t;
                else
                    wr += t;
                e[k] += t < 0 ? -t : t;
                if (d / 2u > 8u) {               /* (and its half: the echo of the echo) */
                    int32_t h = ln_get(k & 1u ? &fx.b : &fx.a, d / 2u) * g >> 16;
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
        wl = wl * FX_GAIN[fx.algo] >> 8;
        wr = wr * FX_GAIN[fx.algo] >> 8;
        l[i] += ((int32_t)((int64_t)(clamp(wl, -98301, 98301) - xl) * mix >> 15)) * 2;   /* (dry -> wet by MIX) */
        r[i] += ((int32_t)((int64_t)(clamp(wr, -98301, 98301) - xr) * mix >> 15)) * 2;
    }
    for (k = 0; k < 8u; k++)                     /* (the drawing's energies: a block's mean, smoothed) */
        fx.vis[k] += (e[k] / (int32_t)n - fx.vis[k]) >> 2;
    {
        uint32_t rate = fx.algo == FX_CONST ? 20000u + (uint32_t)P2 * 40u : fx.algo == FX_CELEST ? 30000u + (uint32_t)P1 * 50u : fx.algo == FX_SIX_VOICE ? 5000u + (uint32_t)P0 * 240u : 25000u;
        fx.mod += rate * n / CTL * 16u;          /* (the slow motion inside: orbits, rotation, the FDN's wobble) */
    }
}
