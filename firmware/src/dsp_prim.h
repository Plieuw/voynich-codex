/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the shared DSP primitives (the user's architecture: small mathematical functions shared, every model
 * its own algorithm and signal order). Q15 in and out unless said; angles 2^32 a turn. All bounded, no division by a
 * signal except ADAA's (guarded), no 64-bit division (the FM-1's toolchain has none).
 *
 *   phase   pr_saw (polyBLEP), pr_sq, pr_tri
 *   folds   the ten of the FOLD module: SINE (with ADAA), LOCKHART, BUCHLA (parallel stages), SERGE (multiply),
 *           WRAP, PHASE, ASYMMETRIC, SPECTRAL, CROSS, FEEDBACK
 *   shape   pr_sat (soft clip), pr_cheb (Chebyshev polynomials by their recursion)
 * (sine_at, clamp, lcg: synth.c) */

/* ---- division by constants without the divider (v0.3.3, the user's wish 12 Dec: do more with the chipset) ----
 * The PI32v2 compiler takes the chip's hardware divider for every division at -Os, by 2, 8, 256, 3, 27, 32767 too
 * (tools/chipset_probe.py: ~250 in the audio functions, dozens per sample). These give C's own quotient, bit for bit
 * (truncated toward zero), from the chip's 32 x 32 -> 64 multiply (one instruction: r1_r0 = r2 * r3) and shifts:
 * the magic numbers of Hacker's Delight, checked against '/' by tests/liminal_test.c div_tests() */
static inline int32_t pr_mulhs(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b >> 32); }
static inline int32_t pr_q_fix(int32_t q) { return q + (int32_t)((uint32_t)q >> 31); }   /* (toward zero) */
static inline int32_t pr_div3(int32_t n) { return pr_q_fix(pr_mulhs(0x55555556, n)); }
static inline int32_t pr_div5(int32_t n) { return pr_q_fix(pr_mulhs(0x66666667, n) >> 1); }
static inline int32_t pr_div6(int32_t n) { return pr_q_fix(pr_mulhs(0x2AAAAAAB, n)); }
static inline int32_t pr_div27(int32_t n) { return pr_q_fix(pr_mulhs(0x4BDA12F7, n) >> 3); }
static inline int32_t pr_div32767(int32_t n) { return pr_q_fix((pr_mulhs((int32_t)0x80010003u, n) + n) >> 14); }
static inline int32_t pr_div2k(int32_t n, uint32_t k)   /* n / 2^k as C has it (toward zero), k 1..30 */
{
    return (n + (int32_t)((uint32_t)(n >> 31) >> (32u - k))) >> k;
}

static inline int32_t pr_tri(uint32_t ph)        /* a triangle, its peak at a quarter turn (like the sine) */
{
    int32_t t = (int32_t)(ph >> 16);
    int32_t y = t < 16384 ? t * 2 : t < 49152 ? 32767 - (t - 16384) * 2 : (t - 65536) * 2;
    return clamp(y, -32767, 32767);
}
/* Q15 PolyBLEP residual for a periodic discontinuity. t and dt are phase fractions
 * in Q15 turns; dt must be the phase advance per sample. */
static inline int32_t pr_polyblep_q15(uint32_t t, uint32_t dt)
{
    int32_t x;
    if (!dt) dt = 1;
    if (t < dt) {
        x = (int32_t)(t * 32767u / dt);
        return (x + x) - ((x * x) >> 15) - 32767;
    }
    if (t > 32767u - dt) {
        x = (int32_t)(((int32_t)t - 32767) * 32767 / (int32_t)dt);
        return ((x * x) >> 15) + x + x + 32767;
    }
    return 0;
}

/* Causal BLEP residual for a one-off phase reset. Unlike periodic PolyBLEP,
 * this only covers the post-event side; width is deliberately two samples. */
static inline int32_t pr_blep_step_q15(uint32_t age, uint32_t width, int32_t delta)
{
    uint32_t t = age >> 17, dt = width >> 17, x;
    int32_t shape;
    if (!dt || t >= dt || !delta)
        return 0;
    x = t * 32767u / dt;
    shape = (int32_t)(x + x) - (int32_t)((x * x) >> 15) - 32767;
    return (int32_t)(((int64_t)delta * shape) >> 16);
}

/* Band-limited ramp and variable-width pulse. Pulse width is Q15: 16384 is 50%. */
static inline int32_t pr_saw(uint32_t ph, uint32_t inc)
{
    uint32_t t = ph >> 17, dt = inc >> 17;
    int32_t y = (int32_t)(t * 2u) - 32767;
    y -= pr_polyblep_q15(t, dt);
    return clamp(y, -32767, 32767);
}
static inline int32_t pr_pulse(uint32_t ph, uint32_t inc, uint16_t width)
{
    uint32_t t = ph >> 17, dt = inc >> 17;
    uint32_t edge;
    int32_t y;
    if (width < 1u) width = 1u;
    if (width > 32766u) width = 32766u;
    edge = (t - (uint32_t)width) & 32767u;
    y = t < width ? 32767 : -32767;
    y += pr_polyblep_q15(t, dt);
    y -= pr_polyblep_q15(edge, dt);
    return clamp(y, -32767, 32767);
}
static inline int32_t pr_sq(uint32_t ph, uint32_t inc)
{
    return pr_pulse(ph, inc, 16384u);
}
static inline int32_t pr_sat(int32_t x)          /* soft clip: x - 4/27 x^3 for |x| up to 1.5 (49151) */
{
    int32_t v = clamp(x, -49151, 49151), sq = (v >> 1) * (v >> 1) >> 13, t = (sq >> 1) * (v >> 1) >> 13;
    return clamp(v - pr_div27(t * 4), -32767, 32767);
}

/* ---- the folds. g: the drive, Q8 (256: unity, up to ~16 x) ---- */
/* x made opaque to the compiler: a clamped x is often the constant -32767, which x 128 becomes 0xFFC00080, an
 * immediate in the chip ROM's range that tools/build.py refuses (it cannot tell arithmetic from an address). pr_zero
 * is always 0 (synth_settle: the MASTER pot >> 15, at most 4096), but the compiler cannot know it; no asm outside hal/ */
static int32_t pr_zero;
#define PR_OPAQUE(x) ((x) ^= pr_zero)
static inline uint32_t pr_ang(int32_t x, int32_t g)   /* (x 1, g 1: a quarter turn) */
{
    PR_OPAQUE(x);
    return ((uint32_t)x * (uint32_t)g) << 7;    /* (v0.3.7: only the low 32 bits are kept, so the 32-bit product is
                                                  * the same angle, bit for bit, without the 64-bit multiply) */
}
static inline int32_t pf_sine(int32_t x, int32_t g) { return sine_at(pr_ang(x, g)); }
static inline int32_t pf_lockhart(int32_t x, int32_t g)   /* organic: a sine fold, its peaks rounded off */
{
    return pr_sat(pr_div2k(pf_sine(x, g) * 3, 1));
}
static inline int32_t pf_buchla(int32_t x, int32_t g)     /* parallel stages: each fold back past its threshold */
{
    int32_t a = (int32_t)((int64_t)x * g >> 8), s = a < 0 ? -1 : 1, k;
    a = a < 0 ? -a : a;
    for (k = 0; k < 6 && a > 32767; k++)        /* (a stage a threshold: 1, 3, 5 ... ) */
        a = a > 65534 ? a - 65534 : 65534 - a;
    return clamp(s * a, -32767, 32767);
}
static inline int32_t pf_serge(int32_t x, int32_t g)      /* wave multiplication: the wave times its own fold */
{
    return clamp((x * (pf_sine(x, g) >> 1)) >> 13, -32767, 32767);
}
/* Two-input Serge-style multiplication: the modulator is folded independently, then multiplies the carrier.
 * Unlike pf_serge(), A and B remain distinct signals. Q15 in/out; g is Q8 drive. */
static inline int32_t pf_serge_cross(int32_t carrier, int32_t modulator, int32_t g)
{
    int32_t magnitude = modulator < 0 ? -modulator : modulator;
    int32_t shaped = pf_sine(magnitude, g);
    if (modulator < 0)
        shaped = -shaped;
    return clamp((carrier * shaped) >> 15, -32767, 32767);
}
/* Forward declaration: the cross-ADAA helper is kept beside the non-ADAA form. */
static inline int32_t pf_sine_adaa(int32_t x1, int32_t *x0p, int32_t g);
/* First-order ADAA on the independently folded modulator. The caller owns x0p and
 * must clear it on note start. Drive is block-rate; carrier remains instantaneous. */
static inline int32_t pf_serge_cross_adaa(int32_t carrier, int32_t modulator, int32_t *x0p, int32_t g)
{
    int32_t shaped = pf_sine_adaa(modulator, x0p, g);
    return clamp((carrier * shaped) >> 15, -32767, 32767);
}
/* Pull one phase orbit toward another on the circular phase domain.
 * amount is Q15: 0 leaves it alone, 32767 almost hard-syncs to target.
 * Unsigned subtraction intentionally measures the forward modular arc. */
static inline uint32_t pr_phase_pull(uint32_t phase, uint32_t target, uint32_t amount)
{
    uint32_t delta = phase - target;
    uint32_t hi, lo, pull;
    if (amount > 32767u)
        amount = 32767u;
    /* Exact Q15 multiply using two 15-bit limbs; avoid a 64-bit multiply
       in the per-sample sync path on the FM1's small MCU. */
    hi = (delta >> 15) * amount;
    lo = ((delta & 32767u) * amount) >> 15;
    pull = hi + lo;
    return phase - pull;
}

/* Signed audio-rate FM step. Q15 modulator and depth; keep the phase increment inside Nyquist
 * instead of allowing an unsigned addition to wrap when the positive excursion is large. */
static inline uint32_t pr_fm_step(uint32_t base, int32_t modulator, int32_t depth)
{
    int64_t step = (int64_t)base + (((int64_t)modulator * depth * base) >> 31);
    if (step < 1)
        step = 1;
    if (step > 0x7FFFFFFFLL)
        step = 0x7FFFFFFFLL;
    return (uint32_t)step;
}
static inline int32_t pf_wrap(int32_t x, int32_t g)       /* wrap round: past the top it comes in at the bottom */
{
    return (int16_t)(x * g >> 8);
}
static inline int32_t pf_phase(int32_t x, int32_t g)      /* fold the phase, not the amplitude */
{
    return sine_at((uint32_t)pr_tri(pr_ang(x, g)) << 15);
}
static inline int32_t pf_asym(int32_t x, int32_t g, int32_t bias)   /* the halves folded differently */
{
    return x >= 0 ? pf_sine(x, g + bias) : pf_sine(x, g - pr_div2k(bias, 1));
}
static inline int32_t pf_spectral(int32_t x, int32_t g)   /* the odd and the even parts folded apart */
{
    int32_t e = 32767 - (x * x >> 14);           /* (the even part: the wave squared, centred and turned over; not
                                                  * x^2 - 1: the compiler folds that into a ROM-range constant) */
    return (pf_sine(x, g) + pf_sine(e, pr_div2k(g, 1) + 128)) >> 1;
}
/* SINE fold with ADAA (first order): the mean of the fold over the step, (F(x1) - F(x0)) / (x1 - x0), F = -cos / c;
 * for small steps the fold at the middle. Aliasing much lower at high drive (Parker, Zavalishin, Le Bivic 2016) */
static inline int32_t pf_sine_adaa(int32_t x1, int32_t *x0p, int32_t g)
{
    int32_t x0 = *x0p, den, y;
    int64_t dd;
    PR_OPAQUE(x1);
    dd = (int64_t)(x1 - x0) * g * 128;  /* (the true step in angle, not wrapped) */
    *x0p = x1;
    if (dd > -(1 << 20) && dd < (1 << 20))
        return sine_at((uint32_t)((x0 + x1) >> 1) * (uint32_t)g << 7);
    den = (int32_t)(dd >> 14);
    {
        int32_t num = sine_at(pr_ang(x0, g) + 0x40000000u) - sine_at(pr_ang(x1, g) + 0x40000000u);   /* cos - cos */
        int32_t q = num * 16384 / den;           /* num 2^28 / step */
        y = (int32_t)(((int64_t)q * 2607) >> 10);   /* x 2^32 / (2 pi) / 2^28 */
    }
    return clamp(y, -32767, 32767);
}
/* the Chebyshev polynomials T1 .. Tn of x (Q15), weighted: sum w[n-1] T_n(x) / 32767 */
static inline int32_t pr_cheb(int32_t x, const int16_t *w, uint32_t n)
{
    int32_t t0 = 32767, t1 = x, s = 0, t2;
    uint32_t k;
    for (k = 0; k < n; k++) {
        s += t1 * w[k] >> 15;
        t2 = clamp(((x * t1) >> 14) - t0, -32767, 32767);   /* T_{k+1} = 2 x T_k - T_{k-1} */
        t0 = t1;
        t1 = t2;
    }
    return s;
}

/* the FOLD module's twelve, one call (type 0..11). xb: another signal (CROSS), fb: the last out (FEEDBACK) */
enum { FOLD_SINE, FOLD_LOCKHART, FOLD_BUCHLA, FOLD_SERGE, FOLD_WRAP, FOLD_PHASE, FOLD_ASYM, FOLD_SPECTRAL,
       FOLD_CROSS, FOLD_FEEDBACK, FOLD_HALF_RECTIFY, FOLD_FULL_RECTIFY, NFOLD };
static const char *const FOLD_NAME[NFOLD] = {"SINE FOLD", "LOCKHART FOLD", "BUCHLA FOLD", "SERGE MULTIPLY",
                                             "WAVE WRAP", "PHASE FOLD", "ASYMMETRIC FOLD", "SPECTRAL FOLD", "CROSS FOLD",
                                             "FEEDBACK FOLD", "HALF RECTIFY", "FULL RECTIFY"};
/* (v0.5.3, the user: no folds that sound alike) the eight the TYPE knob walks through: SINE, LOCKHART, SERGE
 * MULTIPLY, WAVE WRAP, SPECTRAL, CROSS, FEEDBACK, FULL RECTIFY (BUCHLA ~ LOCKHART, PHASE and ASYMMETRIC ~ SINE with
 * BIAS, HALF ~ FULL RECTIFY: left out) */
#define NFOLD_SHOWN 8u
static const uint8_t FOLD_ORDER[NFOLD_SHOWN] = {FOLD_SINE, FOLD_LOCKHART, FOLD_SERGE, FOLD_WRAP, FOLD_SPECTRAL,
                                                FOLD_CROSS, FOLD_FEEDBACK, FOLD_FULL_RECTIFY};
static inline uint32_t fold_type_of(uint32_t knob) { return FOLD_ORDER[(knob & 127u) * NFOLD_SHOWN >> 7]; }
/* Rectification is phase-locked because it operates on this voice's current oscillator sample.
 * A per-voice DC tracker recentres the unipolar result; 1/256 settles within a few low-note cycles. */
static inline int32_t pf_rectify(int32_t x, uint32_t full, int32_t *dc)
{
    int32_t y = full ? (x < 0 ? -x : x) : (x > 0 ? x : 0);
    int32_t delta = y - *dc;
    /* Symmetric rounding is important: an arithmetic shift alone biases every positive DC estimate upward. */
    *dc += delta >= 0 ? (delta + 128) >> 8 : -(((-delta) + 128) >> 8);
    return clamp(y - *dc, -32767, 32767);
}
static inline int32_t pf_fold(uint32_t type, int32_t x, int32_t g, int32_t bias, int32_t xb, int32_t fb,
                              int32_t *adaa, int32_t *dc)
{
    switch (type) {
    case FOLD_SINE: return g < 2048 ? pf_sine(x, g) : pf_sine_adaa(x, adaa, g);   /* (ADAA, and its division,
                                                  * only where the drive makes aliasing: v0.2.7) */
    case FOLD_LOCKHART: return pf_lockhart(x, g);
    case FOLD_BUCHLA: return pf_buchla(x + (bias >> 2), g);
    case FOLD_SERGE: return pf_serge(x, g);
    case FOLD_WRAP: return pf_wrap(x + (bias >> 2), g);
    case FOLD_PHASE: return pf_phase(x, g);
    case FOLD_ASYM: return pf_asym(x, g, bias >> 6);
    case FOLD_SPECTRAL: return pf_spectral(x, g);
    case FOLD_CROSS: return pf_sine(x, g + (int32_t)((int64_t)g * xb >> 15));   /* (the other's level its drive) */
    case FOLD_FEEDBACK: return pf_sine(clamp(x + (int32_t)((int64_t)fb * bias >> 15), -49151, 49151), g);
    case FOLD_HALF_RECTIFY: return pf_rectify(x, 0u, dc);
    case FOLD_FULL_RECTIFY: return pf_rectify(x, 1u, dc);
    default: return x;
    }
}
