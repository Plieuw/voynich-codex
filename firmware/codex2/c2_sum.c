/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the sum, on core 0 after the voices. MATERIE (TONE, DRIVE) -> RUIMTE (one of eight FX, then one of four
 * rooms) -> OOR (BINAURAL) -> UIT (volume, expression, the soft knee, to 16 bits).
 *
 * The FX share one memory (c2_pool) and a few blocks: a line with a fractional read; delays glided a sample at a
 * time; a pitch shifter (two reads riding a line, crossfaded). Every time and every rate is a part of the beat. A new
 * FX fades the old one out, clears the memory a piece a block and fades in. The rooms are one FDN of four lines
 * (Hadamard) behind two diffusers, its lengths by the room and SIZE, read with a slow sway on the beat.
 * Mixing: out = dry + (wet - dry / 2) x MIX: at MIX full the dry at half beside the wet. */

const char *const C2_FX_NAME[C2_NFX] = {"FX OFF", "ECHO", "TAPE", "CHORUS", "HARMONIZER", "SHIMMER", "GRAINS",
                                        "RESONATOR", "REVERSE"};
const char *const C2_FX_KNOB[C2_NFX][4] = {
    {"MIX", "", "", ""},
    {"MIX", "TIME", "FEEDBACK", "TONE"},         /* ECHO: on the beat, ping-pong */
    {"MIX", "TIME", "WOW", "AGE"},               /* TAPE: an echo that sways and wears */
    {"MIX", "RATE", "DEPTH", "WIDTH"},           /* CHORUS: three voices a side */
    {"MIX", "INTERVAL", "DETUNE", "FEEDBACK"},   /* HARMONIZER: two voices, a chord's intervals */
    {"MIX", "SIZE", "FEEDBACK", "INTERVAL"},     /* SHIMMER: an echo rising in pitch each time round */
    {"MIX", "DENSITY", "LENGTH", "SPREAD"},      /* GRAINS: a cloud from the last moments */
    {"MIX", "DECAY", "BRIGHT", "WIDTH"},         /* RESONATOR: combs on the last four notes */
    {"MIX", "LENGTH", "FEEDBACK", "TONE"}};      /* REVERSE: the last beat (or part) backwards */
const char *const C2_ROOM_NAME[C2_NROOM] = {"VESSEL", "HALL", "PLATE", "CATHEDRAL"};
const char *const C2_ROOM_KNOB[4] = {"MIX", "SIZE", "DECAY", "DAMP"};
const char *const C2_EAR_KNOB[2] = {"BEAT", "FOCUS"};

#define POOL 65536u                              /* the FX memory, 16-bit (128 KiB) */
#define HALF (POOL / 2u)
#define RPOOL 18432u                             /* the rooms' (36 KiB) */
#ifndef C2_POOL_ATTR
#define C2_POOL_ATTR
#endif
static int16_t c2_pool[POOL] C2_POOL_ATTR;
static int16_t c2_rpool[RPOOL] C2_POOL_ATTR;

typedef struct { int16_t *b; uint32_t mask, w; } line_t;
static inline void ln_put(line_t *l, int32_t x)  /* (halved towards zero: a loop never settles on a last bit) */
{
    l->b[l->w & l->mask] = (int16_t)c2_clamp((x + (x < 0)) >> 1, -32767, 32767);
    l->w++;
}
static inline int32_t ln_get(const line_t *l, uint32_t dq8)   /* dq8 samples before the last written (Q8) */
{
    uint32_t p = ((l->w - 1u) << 8) - dq8, i = p >> 8, f = p & 255u;
    int32_t a = l->b[i & l->mask], b = l->b[(i + 1u) & l->mask];
    return (a + (((b - a) * (int32_t)f) >> 8)) * 2;
}

typedef struct {
    line_t a, b, cmb[4];                         /* the FX's lines; RESONATOR's combs */
    int32_t gl[8], gs[8];                        /* glided delays (Q8) and their steps a sample */
    int32_t s[16];                               /* small states (the loops' tone filters, feedback) */
    uint32_t ph[8];                              /* phases */
    uint32_t gd[4], gw[4], gi[4];                /* GRAINS: where each reads (Q8), its window's phase and step */
    int32_t gv[4], gp[4];                        /* its speed (Q8 a sample: 256 none) and place (Q15) */
    uint32_t rnd, next;
    int32_t fade;                                /* Q15: the FX in */
    uint32_t clear;                              /* where the clearing is (POOL: done) */
    uint8_t playing;
    int32_t k[4], rk[4], ek[2];                  /* the knobs smoothed, Q16 */
    line_t rl[4], rd[4];                         /* the room: FDN lines and diffusers */
    int32_t rlp[4], rgl[4], rgs[4];
    uint32_t rph;                                /* its sway's phase (a cycle each 8 beats) */
    /* the ear: per channel (2) per chain (2) per stage (4) */
    int32_t ex1[2][2][4], ex2[2][2][4], ey1[2][2][4], ey2[2][2][4], ebd[2], eli[2], elq[2];
    uint32_t eph;
    int32_t efade;
    int32_t tlp[2];                              /* MATERIE: TONE's low part */
} c2_sum_t;
static c2_sum_t sm;

static inline int32_t fk(uint32_t j) { return (sm.k[j & 3u] >> 8) * 258 >> 8; }   /* an FX knob, Q15 */
static inline int32_t fn(uint32_t j) { return sm.k[j & 3u] >> 16; }               /* 0..127 */
static inline int32_t rkq(uint32_t j) { return (sm.rk[j & 3u] >> 8) * 258 >> 8; }
static inline uint32_t beat_inc(void) { return c2.bpm * 1623u; }                 /* the beat's step a sample */
static uint32_t beat_len(void) { return 0xFFFFFFFFu / beat_inc(); }               /* samples a beat (block rate) */
static uint32_t beat_part(uint32_t num, uint32_t den, uint32_t lim)   /* num / den of a beat, Q8, at most lim */
{
    uint32_t q = (beat_len() << 8) / den * num;
    while (q > lim) q >>= 1;                     /* (too long at a slow tempo: half as long, still on the beat) */
    return q;
}
static uint32_t beat_ph(int32_t j)               /* a phase on the beat: a cycle of 2^j beats (j < 0: 2^-j a beat) */
{
    if (j <= 0) return c2.beat << (uint32_t)-j;
    return (uint32_t)((((uint64_t)c2.beats << 32) | c2.beat) >> (uint32_t)j);
}
static inline uint32_t beat_ph_inc(int32_t j) { return j <= 0 ? beat_inc() << (uint32_t)-j : beat_inc() >> (uint32_t)j; }
/* a phase that runs on the beat without jumping when its cycle changes: slot s runs at the cycle's rate, a little
 * faster or slower till it meets the beat's phase (never more than a quarter off: no jump); returns where it starts this block, *inc its step a sample */
static uint32_t beat_follow(uint32_t s, int32_t j, uint32_t n, uint32_t *inc)
{
    uint32_t start = sm.ph[s], base = beat_ph_inc(j);
    int32_t corr = (int32_t)(beat_ph(j) + base * n - (start + base * n)) >> 11;   /* (~1/64 of the error a block,
                                                                                     * spread over its samples) */
    int32_t lim = (int32_t)(base >> 2);
    *inc = base + (uint32_t)c2_clamp(corr, -lim, lim);
    sm.ph[s] = start + *inc * n;
    return start;
}
/* a delay glides to its new length at most a quarter of a sample a sample (a tape slowing or hurrying, ~a third of
 * an octave, never a jump), from wherever it is (no landing at the block's end) */
static inline void gl_aim(uint32_t j, uint32_t t) { sm.gs[j] = c2_clamp(((int32_t)t - sm.gl[j]) >> 5, -64, 64); }
static inline uint32_t gl_step(uint32_t j) { sm.gl[j] += sm.gs[j]; return (uint32_t)sm.gl[j]; }
static inline int32_t mixin(int32_t dry, int32_t wet, int32_t mix) { return dry + (int32_t)(((int64_t)(wet - (dry >> 1)) * mix) >> 15); }
static inline int32_t soft(int32_t x)            /* straight to 32768, then rounding to ~49000 */
{
    int32_t a = x < 0 ? -x : x, t;
    if (a <= 32768) return x;
    t = a - 32768;
    t = t > 32768 ? 32768 : t;
    t = 32768 + t - ((t * (t >> 1)) >> 15);
    return x < 0 ? -t : t;
}

static void room_layout(void)
{
    uint32_t i, at = 0;
    for (i = 0; i < 4u; i++) { sm.rl[i].b = c2_rpool + at; sm.rl[i].mask = 4095u; sm.rl[i].w = 0; at += 4096u; }
    for (i = 0; i < 4u; i++) { sm.rd[i].b = c2_rpool + at; sm.rd[i].mask = 511u; sm.rd[i].w = 0; at += 512u; }
}
static void fx_lines(void)
{
    uint32_t i;
    sm.a.b = c2_pool; sm.a.mask = HALF - 1u;
    sm.b.b = c2_pool + HALF; sm.b.mask = HALF - 1u;
    for (i = 0; i < 4u; i++) { sm.cmb[i].b = c2_pool + i * 4096u; sm.cmb[i].mask = 4095u; }   /* (RESONATOR) */
}
static void fx_state(void)                       /* the FX's own state from the start (its memory: cleared apart) */
{
    uint32_t i;
    sm.a.w = sm.b.w = 0;
    for (i = 0; i < 4u; i++) sm.cmb[i].w = 0;
    for (i = 0; i < 8u; i++) { sm.gl[i] = sm.gs[i] = 0; sm.ph[i] = 0; }
    for (i = 0; i < 16u; i++) sm.s[i] = 0;
    for (i = 0; i < 4u; i++) { sm.gd[i] = sm.gw[i] = sm.gi[i] = 0; sm.gv[i] = sm.gp[i] = 0; }
    sm.rnd = 0x2545F491u;
    sm.next = 0;
}
void c2_sum_reset(void)
{
    uint8_t *b = (uint8_t *)&sm;
    uint32_t i;
    for (i = 0; i < sizeof sm; i++) b[i] = 0;
    for (i = 0; i < POOL; i++) c2_pool[i] = 0;
    for (i = 0; i < RPOOL; i++) c2_rpool[i] = 0;
    fx_lines();
    room_layout();
    fx_state();
    sm.clear = POOL;
    sm.playing = (uint8_t)(c2.mix.fx % C2_NFX);
    sm.fade = 32767;
    for (i = 0; i < 4u; i++) {
        sm.k[i] = (int32_t)(c2.mix.fxk[i] & 127u) << 16;
        sm.rk[i] = (int32_t)(c2.mix.rk[i] & 127u) << 16;
    }
    for (i = 0; i < 2u; i++) sm.ek[i] = (int32_t)(c2.mix.ear[i] & 127u) << 16;
}

/* ------------------------------------------------------------------------------------------ MATERIE --- */
static void matter(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t drive = c2_eff(c2.mix.drive, C2_DST_DRIVE) >> 8, tone = ((int32_t)(c2.mix.tone & 127u) - 64) * 512, pre, inv;
    uint32_t i, c;
    if (!drive && !tone)
        return;
    pre = 256 + drive * 12;                      /* DRIVE: into the curve up to ~7 x, and back out by as much */
    inv = (int32_t)(8388608u / (uint32_t)pre);   /* (block rate: 2^23 / pre) */
    for (i = 0; i < n; i++)
        for (c = 0; c < 2u; c++) {
            int32_t *x = c ? &r[i] : &l[i], v = *x;
            if (tone) {                          /* TONE: a tilt about ~700 Hz, darker .. brighter */
                sm.tlp[c] += ((v - sm.tlp[c]) * 3200) >> 15;
                v += (int32_t)(((int64_t)((v - sm.tlp[c]) - sm.tlp[c]) * tone) >> 16);
            }
            if (drive) {                         /* y - 4/27 y^3 for y up to 1.5 (49151): 1.5 lands on 1 */
                int32_t y = c2_clamp((int32_t)(((int64_t)v * pre) >> 9), -49151, 49151), sq, t3;
                sq = ((y >> 1) * (y >> 1)) >> 13;
                t3 = ((sq >> 1) * (y >> 1)) >> 13;
                y -= (t3 * 4855) >> 13;          /* (4 / 27 x 4 x 8192 / 4: the cube's share) */
                v = (int32_t)(((int64_t)y * inv) >> 14);
            }
            *x = v;
        }
}

/* ------------------------------------------------------------------------------------------- RUIMTE --- */
/* the pitch shifter: two reads riding the line; ph's step from the ratio (Q12) and the window (2^wb samples), so the
 * delay grows or shrinks as fast as the pitch needs; each read silent where it jumps */
static inline int32_t shift_read(const line_t *ln, uint32_t *ph, uint32_t step, uint32_t wb)
{
    uint32_t sh = 24u - wb, a, b;
    int32_t w;
    *ph += step;
    a = (*ph >> sh) + 256u;
    b = ((*ph + 0x80000000u) >> sh) + 256u;
    w = c2_sin(*ph >> 1);
    w = w < 0 ? -w : w;
    return (int32_t)(((int64_t)ln_get(ln, a) * w + (int64_t)ln_get(ln, b) * (32767 - w)) >> 15);
}
static inline uint32_t shift_step(uint32_t r12, uint32_t wb)   /* (4096 - r) / 4096 of the window a sample */
{
    return (uint32_t)((4096 - (int32_t)r12) << (20u - wb));
}
static const uint16_t SEMI[25] = {2048, 2170, 2299, 2435, 2580, 2734, 2896, 3069, 3251, 3444, 3649, 3866, 4096,
                                  4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192};
static inline uint32_t semi(int32_t s) { return SEMI[c2_clamp(s + 12, 0, 24)]; }

static void fx_echo(int32_t *l, int32_t *r, uint32_t n, int32_t mix, int tape)
{
    static const uint8_t NUM[8] = {1, 1, 3, 1, 2, 3, 1, 3}, DEN[8] = {4, 3, 8, 2, 3, 4, 1, 2};   /* 1/4 .. 3/2 beat */
    uint32_t i, t = (uint32_t)fn(1) >> 4, d = beat_part(NUM[t], DEN[t], (HALF - 64u) << 8);
    int32_t fb = tape ? 18000 + (fk(3) >> 3) : (fk(2) * 7) >> 3;
    int32_t tone = tape ? 14000 - (fk(3) >> 2) - (fk(3) >> 3) : 5000 + ((fk(3) * 3) >> 2);
    int32_t wow = tape ? fk(2) >> 3 : 0;
    uint32_t winc, wph = beat_follow(2, 1, n, &winc);   /* (TAPE: a sway each two beats, a flutter thirteen times as fast) */
    if (!sm.gl[0]) sm.gl[0] = (int32_t)d;
    gl_aim(0, d);
    for (i = 0; i < n; i++) {
        uint32_t dd = gl_step(0);
        int32_t wl, wr, m = 0;
        if (wow) {
            m = (c2_sin(wph) * wow + c2_sin(wph * 13u) * (wow >> 2)) >> 15;   /* (up to ~20 samples) */
            wph += winc;
        }
        wl = ln_get(&sm.a, (uint32_t)((int32_t)dd + m));
        wr = ln_get(&sm.b, (uint32_t)((int32_t)dd + m));
        sm.s[0] += ((wl - sm.s[0]) * tone) >> 15;
        sm.s[1] += ((wr - sm.s[1]) * tone) >> 15;
        if (!tape) {                             /* ECHO: ping-pong, the left's echo comes back on the right */
            ln_put(&sm.a, l[i] + (int32_t)(((int64_t)sm.s[1] * fb) >> 15));
            ln_put(&sm.b, r[i] + (int32_t)(((int64_t)sm.s[0] * fb) >> 15));
        } else {                                 /* TAPE: AGE wears the loop down and rounds it */
            ln_put(&sm.a, soft(l[i] + (int32_t)(((int64_t)sm.s[0] * fb) >> 15)));
            ln_put(&sm.b, soft(r[i] + (int32_t)(((int64_t)sm.s[1] * fb) >> 15)));
        }
        l[i] = mixin(l[i], sm.s[0], mix);
        r[i] = mixin(r[i], sm.s[1], mix);
    }
}

static void fx_chorus(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    static const int8_t RJ[5] = {2, 1, 0, -1, -2};   /* RATE: a sway every 4 .. 1/4 beats */
    int32_t j = RJ[(fn(1) * 5) >> 7], depth = 512 + (fk(2) >> 3) * 5, width = fk(3);   /* DEPTH: 2 .. 12 samples (Q8) */
    uint32_t i, k, inc, ph = beat_follow(2, j, n, &inc);
    for (i = 0; i < n; i++, ph += inc) {
        int32_t wl = 0, wr = 0, c;
        ln_put(&sm.a, l[i]);
        ln_put(&sm.b, r[i]);
        for (k = 0; k < 3u; k++) {               /* three voices a side, a third of a turn apart */
            uint32_t p = ph + k * 0x55555555u;
            wl += ln_get(&sm.a, (uint32_t)((int32_t)(300u + k * 90u) * 256 + ((c2_sin(p) * depth) >> 15)));
            wr += ln_get(&sm.b, (uint32_t)((int32_t)(330u + k * 90u) * 256 + ((c2_cos(p) * depth) >> 15)));
        }
        wl = (wl * 10923) >> 15;                 /* (a third) */
        wr = (wr * 10923) >> 15;
        c = (wl + wr) >> 1;                      /* WIDTH: one place .. wide */
        wl = c + (int32_t)(((int64_t)(wl - c) * width) >> 15);
        wr = c + (int32_t)(((int64_t)(wr - c) * width) >> 15);
        l[i] = mixin(l[i], wl, mix);
        r[i] = mixin(r[i], wr, mix);
    }
}

static void fx_harm(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    static const int8_t SET[8][2] = {{-12, 12}, {-12, 7}, {-7, 5}, {-5, 7}, {3, 7}, {4, 7}, {5, 12}, {7, 12}};
    const int8_t *s = SET[fn(1) >> 4];
    int32_t det = fk(2) >> 9, fb = (fk(3) * 3) >> 2;   /* DETUNE: up to ~1.5 % apart; FEEDBACK: the voices again */
    uint32_t i, st0 = shift_step(semi(s[0]) + (uint32_t)det, 11u), st1 = shift_step(semi(s[1]) - (uint32_t)det, 11u);
    for (i = 0; i < n; i++) {
        int32_t a, b;
        a = shift_read(&sm.a, &sm.ph[0], st0, 11u);
        b = shift_read(&sm.a, &sm.ph[1], st1, 11u);
        ln_put(&sm.a, ((l[i] + r[i]) >> 1) + (int32_t)(((int64_t)((a + b) >> 1) * fb) >> 15));
        l[i] = mixin(l[i], a, mix);
        r[i] = mixin(r[i], b, mix);
    }
}

static void fx_shimmer(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    uint32_t i, d = beat_part(1u + ((uint32_t)fn(1) >> 5), 4u, (HALF - 64u) << 8);   /* SIZE: 1/4 .. 1 beat */
    int32_t fb = (fk(2) * 7) >> 3;
    uint32_t st = shift_step(semi(fn(3) < 64 ? 7 : 12), 11u);   /* INTERVAL: a fifth or an octave */
    if (!sm.gl[0]) sm.gl[0] = (int32_t)d;
    gl_aim(0, d);
    for (i = 0; i < n; i++) {
        int32_t w = ln_get(&sm.a, gl_step(0)), up;
        ln_put(&sm.b, w);
        up = shift_read(&sm.b, &sm.ph[0], st, 11u);
        sm.s[0] += ((up - sm.s[0]) * 12000) >> 15;   /* (each round a little darker: it fades upward, not shrill) */
        ln_put(&sm.a, ((l[i] + r[i]) >> 1) + (int32_t)(((int64_t)sm.s[0] * fb) >> 15));
        l[i] = mixin(l[i], w, mix);
        r[i] = mixin(r[i], sm.s[0], mix);
    }
}

static void fx_grains(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    static const int16_t SPEED[5] = {128, 192, 256, 384, 512};   /* an octave down .. an octave up (Q8) */
    uint32_t i, g, len = 1024u + ((uint32_t)fk(2) >> 2) * 3u;     /* LENGTH: ~23 .. ~190 ms */
    uint32_t every = beat_len() >> (1u + ((uint32_t)fn(1) >> 5));   /* DENSITY: a grain each 1/2 .. 1/16 beat */
    uint32_t winc = 0xFFFFFFFFu / len, spread = (uint32_t)fk(3);
    for (i = 0; i < n; i++) {
        int32_t wl = 0, wr = 0;
        ln_put(&sm.a, (l[i] + r[i]) >> 1);
        if (++sm.next >= every) {                /* a new grain: in a free place, else the one furthest along */
            uint32_t q = 4u, rn = c2_lcg(&sm.rnd);
            int32_t sp = 2 + (((((int32_t)((rn >> 8) & 255u) - 128) * (int32_t)(spread >> 7)) + 4096) >> 13);
            sm.next = 0;
            for (g = 0; g < 4u && q == 4u; g++) if (!sm.gi[g]) q = g;
            if (q == 4u) for (q = 0, g = 1; g < 4u; g++) if (sm.gw[g] > sm.gw[q]) q = g;
            sm.gd[q] = (2048u + ((rn >> 16) & 16383u)) << 8;   /* (from 46 ms .. 0.4 s back) */
            sm.gv[q] = 256 - SPEED[c2_clamp(sp, 0, 4)];   /* SPREAD: the pitches (and places) wander */
            sm.gp[q] = 16384 + (int32_t)((((int32_t)((rn >> 1) & 32767u) - 16384) * (int32_t)(spread >> 1)) >> 14);
            sm.gw[q] = 0;
            sm.gi[q] = winc;
        }
        for (g = 0; g < 4u; g++) {
            int32_t x, w;
            if (!sm.gi[g]) continue;
            sm.gw[g] += sm.gi[g];
            if (sm.gw[g] < sm.gi[g]) { sm.gi[g] = 0; continue; }   /* (its window done) */
            sm.gd[g] = (uint32_t)((int32_t)sm.gd[g] + sm.gv[g]);
            w = (32767 - c2_cos(sm.gw[g])) >> 1;   /* (a raised cosine) */
            x = (int32_t)(((int64_t)ln_get(&sm.a, sm.gd[g]) * w) >> 15);
            wl += (int32_t)(((int64_t)x * (32767 - sm.gp[g])) >> 15);
            wr += (int32_t)(((int64_t)x * sm.gp[g]) >> 15);
        }
        l[i] = mixin(l[i], wl, mix);
        r[i] = mixin(r[i], wr, mix);
    }
}

static void fx_reson(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    uint32_t i, k, d[4];
    int32_t fb = 26000 + (fk(1) >> 3) + (fk(1) >> 4), bright = 8000 + ((fk(2) * 3) >> 2), width = fk(3);
    for (k = 0; k < 4u; k++) {                   /* each comb a period of one of the last four notes */
        uint32_t note = c2.nmem ? c2.mem[k % c2.nmem] : 60u, inc = C2_NOTE_INC[note & 127u] >> 8;
        uint32_t p = inc ? 0xFFFFFFFFu / inc : 0xFFFFFFFFu;
        d[k] = p > (4000u << 8) ? 4000u << 8 : p;
        if (!sm.gl[k]) sm.gl[k] = (int32_t)d[k];
        gl_aim(k, d[k]);
    }
    for (i = 0; i < n; i++) {
        int32_t x = (l[i] + r[i]) >> 4, y[4], wl, wr;
        for (k = 0; k < 4u; k++) {
            int32_t back = ln_get(&sm.cmb[k], gl_step(k) - 256u);
            sm.s[k] += ((back - sm.s[k]) * bright) >> 15;
            y[k] = back;
            ln_put(&sm.cmb[k], soft(x + (int32_t)(((int64_t)sm.s[k] * fb) >> 15)));
        }
        wl = y[0] + y[2] + (int32_t)(((int64_t)(y[1] + y[3] - y[0] - y[2]) * (32767 - width)) >> 16);
        wr = y[1] + y[3] + (int32_t)(((int64_t)(y[0] + y[2] - y[1] - y[3]) * (32767 - width)) >> 16);
        l[i] = mixin(l[i], wl >> 1, mix);
        r[i] = mixin(r[i], wr >> 1, mix);
    }
}

static void fx_reverse(int32_t *l, int32_t *r, uint32_t n, int32_t mix)
{
    int32_t j = (int32_t)((uint32_t)fn(1) >> 5) - 2;   /* LENGTH: 1/4, 1/2, 1, 2 beats a piece */
    uint32_t i, inc, ph = beat_follow(2, j, n, &inc), seg = beat_part(1u, 1u, (HALF / 2u - 64u) << 8) >> 8;
    int32_t fb = (fk(2) * 3) >> 2, tone = 6000 + ((fk(3) * 3) >> 2);
    if (j < 0) seg >>= (uint32_t)-j; else seg <<= (uint32_t)j;
    while (seg > HALF / 2u - 64u) seg >>= 1;
    if (!sm.s[4]) sm.s[4] = sm.s[5] = (int32_t)seg;
    for (i = 0; i < n; i++, ph += inc) {
        /* two reads, half a piece apart: each reads its piece backwards (its delay from 0 to twice the piece), silent
         * where it starts again; a new LENGTH taken by each read only there (no jump) */
        uint32_t pb = ph + 0x80000000u, da, db;
        int32_t wa = c2_sin(ph >> 1), w;
        if (ph < inc) sm.s[4] = (int32_t)seg;
        if (pb < inc) sm.s[5] = (int32_t)seg;
        da = (uint32_t)(((uint64_t)ph * ((uint32_t)sm.s[4] * 2u)) >> 24);
        db = (uint32_t)(((uint64_t)pb * ((uint32_t)sm.s[5] * 2u)) >> 24);
        wa = wa < 0 ? -wa : wa;
        w = (int32_t)(((int64_t)ln_get(&sm.a, da) * wa + (int64_t)ln_get(&sm.a, db) * (32767 - wa)) >> 15);
        sm.s[0] += ((w - sm.s[0]) * tone) >> 15;
        ln_put(&sm.a, ((l[i] + r[i]) >> 1) + (int32_t)(((int64_t)sm.s[0] * fb) >> 15));
        l[i] = mixin(l[i], sm.s[0], mix);
        r[i] = mixin(r[i], sm.s[0], mix);
    }
}

static void fx_block(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t want = c2.mix.fx % C2_NFX, i;
    int32_t mix;
    if (want != sm.playing || sm.clear < POOL) { /* a new FX: down, cleared a piece a block, up */
        if (sm.fade > 0)
            sm.fade = sm.fade > 2048 ? sm.fade - 2048 : 0;
        else {
            if (sm.clear >= POOL) sm.clear = 0;
            for (i = 0; i < 4096u; i++) c2_pool[sm.clear + i] = 0;
            sm.clear += 4096u;
            if (sm.clear >= POOL) {
                fx_state();
                sm.playing = (uint8_t)want;
            }
        }
    } else if (sm.fade < 32767)
        sm.fade = sm.fade + 2048 > 32767 ? 32767 : sm.fade + 2048;
    mix = (int32_t)(((int64_t)fk(0) * sm.fade) >> 15);
    if (sm.playing == C2_FX_OFF || (sm.clear < POOL && !sm.fade))
        return;
    switch (sm.playing) {
    case C2_FX_ECHO: fx_echo(l, r, n, mix, 0); break;
    case C2_FX_TAPE: fx_echo(l, r, n, mix, 1); break;
    case C2_FX_CHORUS: fx_chorus(l, r, n, mix); break;
    case C2_FX_HARM: fx_harm(l, r, n, mix); break;
    case C2_FX_SHIMMER: fx_shimmer(l, r, n, mix); break;
    case C2_FX_GRAINS: fx_grains(l, r, n, mix); break;
    case C2_FX_RESON: fx_reson(l, r, n, mix); break;
    default: fx_reverse(l, r, n, mix); break;
    }
}

/* the rooms: four lines (Hadamard), two diffusers before them; lengths by the room and SIZE (40 .. 100 %), glided;
 * each line's gain from DECAY (T60 ~0.15 .. 12 s, r^length), DAMP its low-pass; a sway of +-2 samples on the beat */
static void room_block(int32_t *l, int32_t *r, uint32_t n)
{
    static const uint16_t LEN[C2_NROOM][4] = {{601, 701, 811, 919}, {1601, 1877, 2213, 2557},
                                              {1031, 1327, 1523, 1777}, {2903, 3371, 3767, 4091}};
    int32_t mix = rkq(0), g[4], damp = 6000 + (int32_t)((32767 - rkq(3)) * 3 >> 2);
    uint32_t i, k, room = c2.mix.room % C2_NROOM, size = 13107u + ((uint32_t)rkq(1) * 3u / 5u);
    uint32_t dk = 40u + (uint32_t)(sm.rk[2] >> 16) * 87u / 127u, swinc = beat_ph_inc(3), sway = sm.rph;
    sm.rph += swinc * n;
    if (!mix) {
        for (k = 0; k < 4u; k++) sm.rgl[k] = 0;
        return;
    }
    for (k = 0; k < 4u; k++) {
        uint32_t t = ((uint32_t)LEN[room][k] * size) >> 15 << 8, rr = C2_DECAY_R[dk], acc = 1u << 30, e = t >> 8;
        while (e) {                              /* r^length by squaring (Q30) */
            if (e & 1u) acc = (uint32_t)(((uint64_t)acc * rr) >> 30);
            rr = (uint32_t)(((uint64_t)rr * rr) >> 30);
            e >>= 1;
        }
        g[k] = (int32_t)(acc >> 15);             /* (Q15) */
        if (!sm.rgl[k]) sm.rgl[k] = (int32_t)t;
        sm.rgs[k] = c2_clamp(((int32_t)t - sm.rgl[k]) >> 5, -64, 64);
    }
    for (i = 0; i < n; i++, sway += swinc) {
        int32_t x = (l[i] + r[i]) >> 2, y[4], a, b, c, d;
        for (k = 0; k < 2u; k++) {               /* two diffusers (all-passes of 142 and 379 samples, g 0.6) */
            static const uint16_t AP[2] = {142, 379};
            int32_t bv = ln_get(&sm.rd[k], (uint32_t)(AP[k] - 1u) << 8), w = x - ((bv * 19661) >> 15);
            ln_put(&sm.rd[k], w);
            x = bv + ((w * 19661) >> 15);
        }
        for (k = 0; k < 4u; k++) {
            int32_t v;
            sm.rgl[k] += sm.rgs[k];
            v = ln_get(&sm.rl[k], (uint32_t)(sm.rgl[k] + (c2_sin(sway + k * 0x40000000u) >> 7)) - 256u);
            sm.rlp[k] += c2_tz((int64_t)(v - sm.rlp[k]) * damp, 15);
            y[k] = c2_tz((int64_t)sm.rlp[k] * g[k], 15);   /* (towards zero: no tail held up by the last bits) */
        }
        a = y[0] + y[1]; b = y[0] - y[1]; c = y[2] + y[3]; d = y[2] - y[3];
        ln_put(&sm.rl[0], c2_tz(a + c, 1) + x);
        ln_put(&sm.rl[1], c2_tz(b + d, 1));
        ln_put(&sm.rl[2], c2_tz(a - c, 1) + x);
        ln_put(&sm.rl[3], c2_tz(b - d, 1));
        l[i] = mixin(l[i], y[0] + y[2], mix);
        r[i] = mixin(r[i], y[1] + y[3], mix);
    }
}

/* ---------------------------------------------------------------------------------------------- OOR --- */
/* BINAURAL: each channel through a Hilbert pair (two chains of four all-passes in z^-2, Olli Niemitalo's
 * coefficients; the first chain a sample late: in quadrature within a degree from ~20 Hz to ~20 kHz), then shifted:
 * the left down and the right up by half the BEAT, so the pitch stays and the ears differ by the BEAT (the tempo
 * x 1/8 .. 16, at most 40 Hz), its phase on the beat. FOCUS: only the part below ~250 Hz .. 4 kHz shifted (a
 * binaural beat lives on low carriers); 127 all of it. Off: no work; on and off fade over ~45 ms */
static const int32_t EAR_C[2][4] = {{514752760, 940832443, 1048613677, 1071056671},
                                    {173686865, 787083823, 1015061512, 1063647745}};   /* (a^2, Q30) */
static inline int32_t ear_chain(uint32_t c, uint32_t k, int32_t x)
{
    uint32_t s;
    for (s = 0; s < 4u; s++) {
        int32_t y = (int32_t)(((int64_t)EAR_C[k][s] * (x + sm.ey2[c][k][s]) + (1 << 29)) >> 30) - sm.ex2[c][k][s];
        sm.ex2[c][k][s] = sm.ex1[c][k][s];
        sm.ex1[c][k][s] = x;
        sm.ey2[c][k][s] = sm.ey1[c][k][s];
        sm.ey1[c][k][s] = y;
        x = y;
    }
    return x;
}
static void ear_block(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t bt = (uint32_t)(sm.ek[0] >> 16), step = bt ? 1u + (bt * 8u >> 7) : 0u, i, c, inc = 0, lp;
    int32_t j = 0, want = step ? 32767 : 0, fsel = sm.ek[1] >> 16;
    if (!step && !sm.efade)
        return;
    if (step) {                                  /* the half beat a cycle of 2^(5 - step) beats; over 40 Hz an octave down */
        j = 5 - (int32_t)step;
        while ((inc = beat_ph_inc(j)) * 2u > 3894000u && j < 8)
            j++;
        sm.eph += (uint32_t)((int32_t)(beat_ph(j) - sm.eph) >> 6);   /* (pulled to the beat, gently) */
    }
    lp = fsel >= 127 ? 0u : 2300u + (uint32_t)fsel * 200u;
    for (i = 0; i < n; i++) {
        int32_t cs, sn;
        sm.eph += inc;
        cs = c2_cos(sm.eph);
        sn = c2_sin(sm.eph);
        if (sm.efade < want) sm.efade = sm.efade + 16 > want ? want : sm.efade + 16;
        else if (sm.efade > want) sm.efade = sm.efade - 16 < want ? want : sm.efade - 16;
        for (c = 0; c < 2u; c++) {
            int32_t *x = c ? &r[i] : &l[i], a, q, sh;
            a = sm.ebd[c];
            sm.ebd[c] = ear_chain(c, 0, *x);
            q = ear_chain(c, 1, *x);
            if (lp) {
                sm.eli[c] += (int32_t)(((int64_t)(a - sm.eli[c]) * lp) >> 16);
                sm.elq[c] += (int32_t)(((int64_t)(q - sm.elq[c]) * lp) >> 16);
            } else {
                sm.eli[c] = a;
                sm.elq[c] = q;
            }
            sh = (int32_t)(((int64_t)sm.eli[c] * cs + (c ? (int64_t)sm.elq[c] : -(int64_t)sm.elq[c]) * sn) >> 15);
            sh += a - sm.eli[c];                 /* (above FOCUS: through the chain, not shifted) */
            *x += (int32_t)(((int64_t)(sh - *x) * sm.efade) >> 15);
        }
    }
}

/* ---------------------------------------------------------------------------------------------- UIT --- */
void c2_sum_block(int32_t *l, int32_t *r, int16_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t m;
    for (k = 0; k < 4u; k++) {                   /* the knobs, smoothed (~10 ms) */
        static const uint8_t FXD[4] = {C2_DST_FXMIX, C2_DST_FX1, C2_DST_FX2, C2_NDST};
        int32_t f = FXD[k] < C2_NDST ? c2_eff(c2.mix.fxk[k], FXD[k]) : (int32_t)(c2.mix.fxk[k] & 127u) << 8;
        int32_t rr = k == 0u ? c2_eff(c2.mix.rk[0], C2_DST_ROOM) : (int32_t)(c2.mix.rk[k] & 127u) << 8;
        sm.k[k] += ((f << 8) - sm.k[k]) >> 3;
        sm.rk[k] += ((rr << 8) - sm.rk[k]) >> 3;
    }
    for (k = 0; k < 2u; k++)
        sm.ek[k] = (int32_t)(c2.mix.ear[k] & 127u) << 16;   /* (the ear's steps are steps) */
    matter(l, r, n);
    fx_block(l, r, n);
    room_block(l, r, n);
    ear_block(l, r, n);
    m = (c2_eff(c2.mix.volume, C2_DST_VOLUME) >> 8) * (int32_t)(c2.mix.expr & 127u);   /* VOLUME (100 unity) x EXPRESSION */
    m = (m * 41) >> 7;                           /* (100 x 127 -> ~4069, Q12) */
    for (i = 0; i < n; i++) {                    /* (x 4: a voice's mean ~2000 a side, a struck one's first peak
                                                  * ~12000; chords meet the knee) */
        int32_t x[2], c;
        x[0] = (int32_t)(((int64_t)l[i] * m) >> 10);
        x[1] = (int32_t)(((int64_t)r[i] * m) >> 10);
        for (c = 0; c < 2; c++) {
            int32_t v = x[c];
            if (v > 24576 || v < -24576) {       /* the soft knee over 3/4: y = k + t - t^2 / 2^15, flat at the top */
                int32_t t = (v < 0 ? -v : v) - 24576;
                t = t > 16384 ? 16384 : t;
                t = 24576 + t - ((t * t) >> 15);
                v = v < 0 ? -t : t;
            }
            out[2u * i + (uint32_t)c] = (int16_t)c2_clamp(v, -32767, 32767);
        }
    }
}
