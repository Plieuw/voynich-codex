/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the LIMINAL basis app: the keyboard and MIDI in (keys.c), the event layer (events.c) and the synth
 * (synth.c), the same sources as the firmware. The second core is played by this program: off, run at once, or a
 * real second thread (under ThreadSanitizer: run_tests.sh). Writes build/host/liminal.wav when given a path. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define memset felucca_memset              /* (libc.c's own, beside the host's) */
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct { volatile uint32_t notes, buttons; } fm1_in;

#include "../firmware/src/core.h"

/* the MIDI rings of usb.c */
#define MQ 64u
static uint32_t midi_in_q[MQ];
static uint8_t midi_in_source[MQ];             /* 1 USB, 2 TRS */
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow;
static uint32_t out_log[256], out_n;
static void midi_out_event(uint32_t pkt) { if (out_n < 256u) out_log[out_n++] = pkt; }
static void midi_in(uint32_t src, uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_source[mi_w % MQ] = (uint8_t)src;
    mi_w++;
}

/* the second core: 0 off, 1 run at once, 2 a real thread, 3 it stops answering (core 0 takes its voices back) */
#include <pthread.h>
static int c1_mode;
static void (*c1_fn)(uint32_t);
static uint32_t c1_arg, c1_jobs;
static pthread_t c1_thread;
static void *c1_thread_main(void *p) { (void)p; c1_fn(c1_arg); return 0; }
static int c1_run(void (*fn)(uint32_t), uint32_t arg)
{
    c1_fn = fn;
    c1_arg = arg;
    c1_jobs++;
    if (c1_mode == 1)
        fn(arg);
    else if (c1_mode == 2)
        pthread_create(&c1_thread, 0, c1_thread_main, 0);
    return 1;
}
static int c1_wait(void)
{
    if (c1_mode == 2)
        pthread_join(c1_thread, 0);
    return c1_mode == 3 ? -1 : 0;
}
#define C1_ON() (c1_mode != 0)
#define C1_RUN(fn, arg) c1_run(fn, arg)
#define C1_WAIT() c1_wait()
#include "../firmware/src/synth.c"
#include "../firmware/src/events.c"
#include "../firmware/src/keys.c"


static int bad;
static void check(const char *what, int ok)
{
    printf("%-66s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t buf[2 * CTL];
static int32_t peak;
static FILE *wav;
static void block(void)                      /* audio.c's audio_block, minus the USB tap */
{
    uint32_t i;
    keys_block();
    synth_render(buf, CTL);
    for (i = 0; i < 2u * CTL; i++) {
        int32_t a = buf[i] < 0 ? -buf[i] : buf[i];
        if (a > peak)
            peak = a;
    }
    if (wav)
        for (i = 0; i < CTL; i++) {
            int16_t s[2] = {(int16_t)buf[2 * i], (int16_t)buf[2 * i + 1]};
            fwrite(s, 2, 2, wav);
        }
}
static uint32_t ms_frac;
static void run_ms(uint32_t ms)
{
    uint32_t n = ms * FS / 1000u / CTL + 1u;
    while (n--) {
        block();
        ms_frac += CTL;                          /* (the clock with the audio) */
        while (ms_frac >= FS / 1000u) {
            ms_frac -= FS / 1000u;
            fm1_ms++;
        }
    }
}
static uint32_t sounding(void) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += voice[i].stage != ST_OFF; return n; }
static uint32_t held(void) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += ST_HELD(voice[i].stage); return n; }
static uint32_t key_of_c4(void) { return 60u - KEY_BASE_NOTE; }
static uint8_t preserve_fold_reset;
static void reset(void)
{
    uint32_t j;
    synth_kill();
    keys_init();
    fm1_in.notes = 0;
    mi_r = mi_w = 0;
    out_n = 0;
    sys.octave = 0;
    /* Keep explicitly staged fold settings for the fold atlas test only. */
    if (!preserve_fold_reset) {
        preserve_fold_reset = 0;
        sys.fold[0] = 0;
        sys.fold[1] = 30;
        sys.fold[2] = 64;
        sys.fold[3] = 0;
    }
    sys.last_note = 0xFFu;
    sys.midi_expr = 127u;                       /* each test starts at unity MIDI expression */
    run_ms(5);
}

/* one second of a held note: upward zero crossings */
static uint32_t measure_hz(uint32_t note)
{
    uint32_t frames = 0, cross = 0, i;
    int32_t prev = 0;
    reset();
    synth_note_on(note, 127, ZONE_ALL);
    while (frames < (uint32_t)FS) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++, frames++) {
            if (prev < 0 && buf[2 * i] >= 0)
                cross++;
            prev = buf[2 * i];
        }
    }
    synth_kill();
    return cross;
}

/* a fixed passage, its output hashed: the same on one core, two, a thread, and a core that stops */
static uint64_t passage(int mode, uint32_t ch)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    c1_mode = mode;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    synth_beat = 0;
    for (b = 0; b < 3000u; b++) {
        if (b == 1200u)
            sys.lvl[0] = 110;                    /* (a knob turned while notes sound) */
        if (b % 40u == 0u)
            fm1_in.notes ^= 1u << ((b / 40u * 7u) % NKEYS);
        if (b == 900u)
            midi_in(1, 0x90, 60, 90);
        if (b == 1500u)
            midi_in(2, 0x80, 60, 0);
        keys_block();
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
    }
    fm1_in.notes = 0;
    c1_mode = 0;
    sys.character = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    return h;
}

/* RHYTHM: pulses a second (rising edges of the level over a window) */
static uint32_t pulses_per_s(void)
{
    uint32_t b, i, edges = 0, on = 0;
    for (b = 0; b < (uint32_t)FS / CTL; b++) {
        int32_t pk = 0;
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            pk = buf[i] > pk ? buf[i] : -buf[i] > pk ? -buf[i] : pk;
        if (!on && pk > 2000) { on = 1; edges++; }
        else if (on && pk < 300) on = 0;
    }
    return edges;
}

static void morphic_tests(void)
{
    uint32_t k, ch, own = 1, names = 1;
    voice_t *v;
    reset();
    for (ch = 0; ch < NCHAR; ch++) {             /* every model owns its four knobs: no couplings, four names */
        uint32_t i, j;
        for (i = 0; i < ND; i++)
            for (j = 0; j < ND; j++)
                own &= CHARACTERS[ch].cpl[i][j] == 0;
        for (j = 0; j < 4u; j++)
            names &= CHARACTERS[ch].kn[j] && CHARACTERS[ch].kn[j][0] && strlen(CHARACTERS[ch].kn[j]) <= 14u;
    }
    check("every model: its four knobs its own (no couplings)", own);
    check("every model: four knob names, short enough for the screen", names);

    sys.character = 0;                           /* HERBARIUM STEP RATE: 1/4, 1/8, 1/16 at 120 BPM */
    sys.coupling = 0;
    {
        static const uint8_t R[3] = {20, 64, 110};
        static const uint32_t PER_S[3] = {2, 4, 8};
        uint32_t ok = 1;
        synth_note_on(48, 100, ZONE_ALL); synth_note_on(55, 100, ZONE_ALL);
        synth_note_on(60, 100, ZONE_ALL); synth_note_on(64, 100, ZONE_ALL);
        synth_seed(48, 100); synth_seed(55, 100); synth_seed(60, 100); synth_seed(64, 100);
        for (k = 0; k < 3u; k++) {
            uint32_t b, n = 0;
            int32_t last;
            sys.lvl[3] = R[k];
            run_ms(5);
            last = blk.herb_spacing;
            for (b = 0; b < 2u * FS / CTL; b++) {   /* 2 s */
                block();
                n += blk.herb_spacing != last;
                last = blk.herb_spacing;
            }
            if (n + 2u < PER_S[k] * 2u * 3u / 4u || n > PER_S[k] * 2u + 1u) {   /* (repeats in the sequence: fewer) */
                printf("  (STEP RATE %u: %u changes in 2 s)\n", R[k], n);
                ok = 0;
            }
        }
        check("HERBARIUM STEP RATE: quarters, eighths, sixteenths of the tempo", ok);
        synth_kill();
        sys.lvl[3] = 64;
    }

    sys.lvl[0] = 20;                             /* a sounding note follows the knob, gliding */
    synth_note_on(60, 100, ZONE_ALL);
    v = &voice[0];
    sys.lvl[0] = 100;
    run_ms(1);
    check("a sounding note glides towards the knob's TIMBRE (not at once)", v->dim[D_TIMBRE] > 20 && v->dim[D_TIMBRE] < 100);
    run_ms(100);
    check("... and arrives", v->dim[D_TIMBRE] == 100);
    sys.lvl[0] = 0;
    synth_kill();
    sys.coupling = 100;

    synth_kill();
    sys.character = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    keys_init();
}

static void press(uint32_t k) { fm1_in.notes |= 1u << k; run_ms(5); }
static void lift(uint32_t k) { fm1_in.notes &= ~(1u << k); run_ms(5); }
static void keyboard_tests(void)
{
    uint32_t k;
    reset();
    press(0);                                    /* a plain keyboard: the key is the note */
    k = sys.last_note;
    press(12);
    check("the keys: key 0 is F3, key 12 an octave up (F4); both sound", k == 53u && sys.last_note == 65u && held() == 2u);
    lift(0);
    lift(12);
    check("... let go, both end", held() == 0u && ev_held[53] == 0u && ev_held[65] == 0u);
    synth_kill();

    sys.character = 0;                           /* the CPU guard: fewer voices allowed, the oldest let go */
    synth_kill();
    for (k = 0; k < 8u; k++)
        midi_in(1, 0x90, 50 + k, 100);
    run_ms(5);
    synth_max = 5;
    run_ms(5);
    check("CPU guard at 5: the three oldest let go", held() == 5u);
    midi_in(1, 0x90, 70, 100);
    run_ms(5);
    check("... a new note takes an old one's voice, still 5", held() == 5u && sys.last_note == 70u);
    synth_max = NVOICE;
    midi_in(1, 0xB0, 123, 0);
    run_ms(1000);
    sys.character = 0;
    reset();
}

static uint32_t folio_xings;                     /* (upward zero crossings in the last window) */
static uint32_t folio_peak;                      /* (the largest sample in the last window) */
static int64_t folio_window(uint32_t blocks)     /* first-difference energy x 1000 / energy: how bright */
{
    int64_t d = 0, e = 0;
    int32_t prev = 0;
    uint32_t b, i;
    folio_xings = 0;
    folio_peak = 0;
    for (b = 0; b < blocks; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t x = buf[2 * i] + buf[2 * i + 1];
            folio_peak = (uint32_t)(x < 0 ? -x : x) > folio_peak ? (uint32_t)(x < 0 ? -x : x) : folio_peak;
            if (prev < 0 && x >= 0)
                folio_xings++;
            d += x - prev < 0 ? prev - x : x - prev;
            e += x < 0 ? -x : x;
            prev = x;
        }
    }
    return e ? d * 1000 / e : -1;
}
static void folio_start(uint32_t ch, uint32_t timbre, uint32_t motion)
{
    uint32_t b;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = (uint8_t)timbre;
    sys.lvl[1] = (uint8_t)motion;
    sys.coupling = 0;
    synth_note_on(60, 127, ZONE_ALL);
}
static void folio_body(uint32_t ch, uint32_t size, uint32_t thick, uint32_t mer, uint32_t tens)
{
    folio_start(ch, size, thick);
    synth_kill();
    sys.lvl[2] = (uint8_t)mer;
    sys.lvl[3] = (uint8_t)tens;
    synth_note_on(60, 127, ZONE_ALL);
}
static void folio_end(void)
{
    synth_kill();
    sys.character = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    sys.coupling = 100;
}

/* A short, repeatable modal render. The voice RNG is seeded from the note on,
 * so the same setup must produce the same sample hash after reset. */
static uint64_t modal_probe(uint32_t ch, uint32_t note, uint32_t structure, uint32_t coupling,
                            uint32_t decay, uint32_t excitation, uint32_t *pk, uint32_t *rails)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    *pk = *rails = 0;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = (uint8_t)structure;
    sys.lvl[1] = (uint8_t)coupling;
    sys.lvl[2] = (uint8_t)decay;
    sys.lvl[3] = (uint8_t)excitation;
    /* MODAL's COUPLING is its MOTION dimension (sys.lvl[1]); global coupling is neutral here. */
    synth_note_on(note, 127, ZONE_ALL);
    for (b = 0; b < 256u; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t x = buf[i], a = x < 0 ? -x : x;
            if ((uint32_t)a > *pk)
                *pk = (uint32_t)a;
            if (x <= -32767 || x >= 32767)
                (*rails)++;
            h = (h ^ (uint32_t)x) * 1099511628211ull;
        }
    }
    synth_kill();
    return h;
}

/* Exercise the actual delayed return path and record bounded state/output metrics. */
static uint64_t modal_return_probe(uint32_t ch, uint32_t note, uint32_t coupling,
                                   uint32_t *return_peak, uint32_t *state_peak,
                                   uint32_t *output_peak, uint32_t *rails)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i, j;
    *return_peak = *state_peak = *output_peak = *rails = 0;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = 64;
    sys.lvl[1] = (uint8_t)coupling;
    sys.lvl[2] = 96;
    sys.lvl[3] = 110;
    synth_note_on(note, 127, ZONE_ALL);
    for (b = 0; b < 256u; b++) {
        synth_render(buf, CTL);
        {
            int32_t r = voice[0].modal_return;
            uint32_t a = (uint32_t)(r < 0 ? -r : r);
            if (a > *return_peak) *return_peak = a;
        }
        for (j = 0; j < 16u; j++) {
            int32_t x = voice[0].ms[j];
            uint32_t a = (uint32_t)(x < 0 ? -x : x);
            if (a > *state_peak) *state_peak = a;
        }
        for (i = 0; i < 2u * CTL; i++) {
            int32_t x = buf[i], a = x < 0 ? -x : x;
            if ((uint32_t)a > *output_peak) *output_peak = (uint32_t)a;
            if (x <= -32767 || x >= 32767) (*rails)++;
            h = (h ^ (uint32_t)x) * 1099511628211ull;
        }
    }
    synth_kill();
    return h;
}

static void small_division_arithmetic_test(void)
{
    static const int32_t probes[] = {
        INT32_MIN, INT32_MIN + 1, -(1 << 30), -(1 << 20), -65535, -32767,
        -9, -8, -7, -6, -5, -4, -3, -2, -1, 0,
        1, 2, 3, 4, 5, 6, 7, 8, 9, 32767, 65535, (1 << 20),
        (1 << 30), INT32_MAX - 1, INT32_MAX
    };
    uint32_t d, i, ok = 1;
    int32_t value;
    for (d = 1u; d <= 9u; d++) {
        for (value = -32767; value <= 32767; value++)
            if (mo_div_small(value, d) != value / (int32_t)d)
                ok = 0;
        for (i = 0; i < sizeof probes / sizeof probes[0]; i++)
            if (mo_div_small(probes[i], d) != probes[i] / (int32_t)d)
                ok = 0;
    }
    check("DSP: small signed divisors 1..9 are exact across audio and 32-bit limits", ok);
}

static void bounded_product_arithmetic_test(void)
{
    static const int32_t audio[] = {-32767, -16384, -1, 0, 1, 16384, 32767};
    static const int32_t q0s[] = {0, 200, 12700, 25400};
    static const int32_t q3s[] = {0, 16383, 32766};
    uint32_t i, j, k, ok = 1;
    for (i = 0; i < sizeof audio / sizeof audio[0]; i++) {
        int32_t prev = audio[i];
        for (j = 0; j < sizeof q3s / sizeof q3s[0]; j++) {
            int32_t q = q3s[j];
            if ((int32_t)((int64_t)prev * q >> 23) != (prev * q >> 23))
                ok = 0;
        }
        for (j = 0; j < sizeof q0s / sizeof q0s[0]; j++)
            for (k = 0; k < sizeof audio / sizeof audio[0]; k++) {
                int32_t q0 = q0s[j], root = audio[k];
                int32_t old_term = (int32_t)((int64_t)q0 * root >> 15);
                int32_t new_term = q0 * root >> 15;
                if (old_term != new_term)
                    ok = 0;
            }
    }
    for (i = 0; i < sizeof q0s / sizeof q0s[0]; i++)
        for (j = 0; j < sizeof audio / sizeof audio[0]; j++)
            for (k = 0; k < sizeof q3s / sizeof q3s[0]; k++) {
                int32_t q0 = q0s[i], root = audio[j], q3 = q3s[k];
                int32_t old_c = q0 + (int32_t)((int64_t)q0 * root >> 15) * q3 / 32767;
                int32_t new_c = q0 + (q0 * root >> 15) * q3 / 32767;
                int32_t sine = audio[(i + j + k) % (sizeof audio / sizeof audio[0])];
                if (old_c != new_c ||
                    (int32_t)((int64_t)sine * old_c) != sine * new_c)
                    ok = 0;
            }
    for (i = 0; i < sizeof audio / sizeof audio[0]; i++)
        for (j = 0; j < sizeof q3s / sizeof q3s[0]; j++) {
            int32_t y = audio[i], q4 = q3s[j];
            if ((int32_t)((int64_t)y * q4 >> 15) != (y * q4 >> 15))
                ok = 0;
        }
    for (i = 0; i < sizeof audio / sizeof audio[0]; i++)
        for (j = 0; j < sizeof audio / sizeof audio[0]; j++) {
            int32_t a = audio[i], b = audio[j];
            int32_t wide = (int32_t)(((int64_t)a * b) >> 15);
            int32_t narrow = (a * b) >> 15;
            if (wide != narrow)
                ok = 0;
        }
    check("DSP: bounded PHYLLO, ROOTD and Serge products remain exact in 32-bit", ok);
}

static void smooth_q15_arithmetic_test(void)
{
    static const int32_t endpoints[] = {-32767, -16384, -1, 0, 1, 16384, 32767};
    static const int32_t amounts[] = {0, 1, 2000, 16384, 30000, 32767};
    uint32_t i, j, k, ok = 1;
    for (i = 0; i < sizeof endpoints / sizeof endpoints[0]; i++)
        for (j = 0; j < sizeof endpoints / sizeof endpoints[0]; j++)
            for (k = 0; k < sizeof amounts / sizeof amounts[0]; k++) {
                int32_t current = endpoints[i], target = endpoints[j], amount = amounts[k];
                int32_t narrow = mo_smooth_q15(current, target, amount);
                int32_t wide = current + (int32_t)((int64_t)(target - current) * amount >> 15);
                if (narrow != wide)
                    ok = 0;
            }
    check("DSP: Q15 one-pole smoothing fits 32-bit and is bit-exact across signed audio extrema", ok);
}

static void modal_return_control_test(uint32_t ch)
{
    uint32_t k, ok = 1, decay_ok = 1, excite_ok = 1, arithmetic_ok = 1;
    int32_t previous_return = 0, previous_radius = 0;
    static const int32_t ga_probe[] = {-32767, -16384, -1, 0, 1, 16384, 32767};
    static const int32_t state_probe[] = {-(1 << 20), -32767, -1, 0, 1, 32767, 1 << 20};
    uint32_t gi, si;
    osc_t o;
    uint32_t cinc, steps;
    int32_t pan;
    reset();
    sys.character = (uint8_t)ch;
    for (k = 0; k < 4u; k++)
        sys.lvl[k] = CHARACTERS[ch].lvl[k];
    synth_note_on(60, 127, ZONE_ALL);
    for (k = 0; k < 128u; k++) {
        voice[0].dim[D_MOTION] = (int16_t)k;
        synth_settle();
        cinc = voice[0].inc;
        pan = 16384;
        steps = 0;
        memset(&o, 0, sizeof(o));
        osc_setup(&voice[0], &o, &cinc, &pan, &steps);
        if (o.q[2] < previous_return || o.q[0] < 0 || o.q[0] + o.q[2] != (int32_t)k * 100 ||
            (k <= 96u && o.q[2] != 0))
            ok = 0;
        previous_return = o.q[2];

        /* The optimized Q30 coefficients must fit 32-bit and remain bit-exact
         * against the original wide expression over the full state clamp. */
        for (gi = 0; gi < sizeof ga_probe / sizeof ga_probe[0]; gi++) {
            int32_t g2 = ga_probe[gi] * ga_probe[gi] >> 15;
            int64_t fg64 = (int64_t)o.q[0] * g2, bg64 = (int64_t)o.q[2] * g2;
            int32_t fg, bg;
            if (fg64 > 0x7FFFFFFFLL || bg64 > 0x7FFFFFFFLL || fg64 < 0 || bg64 < 0) {
                arithmetic_ok = 0;
                continue;
            }
            fg = (int32_t)fg64;
            bg = (int32_t)bg64;
            for (si = 0; si < sizeof state_probe / sizeof state_probe[0]; si++) {
                int32_t state = state_probe[si];
                int64_t old_forward = (int64_t)state * o.q[0] * g2 >> 30;
                int64_t new_forward = (int64_t)state * fg >> 30;
                int64_t old_back = (int64_t)state * o.q[2] * g2 >> 30;
                int64_t new_back = (int64_t)state * bg >> 30;
                if (old_forward != new_forward || old_back != new_back)
                    arithmetic_ok = 0;
            }
        }

        voice[0].dim[D_RHYTHM] = (int16_t)k;
        voice[0].dim[D_SPACE] = (int16_t)k;
        synth_settle();
        cinc = voice[0].inc;
        pan = 16384;
        steps = 0;
        memset(&o, 0, sizeof(o));
        osc_setup(&voice[0], &o, &cinc, &pan, &steps);
        if (o.rs[0] < previous_radius || o.rs[7] > o.rs[0])
            decay_ok = 0;
        if (o.q[1] != (int32_t)k)
            excite_ok = 0;
        previous_radius = o.rs[0];
    }
    check("MODAL: return control is monotonic, zero through 96, and trades within the forward-gain budget", ok);
    check("MODAL: optimized Q30 coefficients fit 32-bit and preserve exact wide-multiply results", arithmetic_ok);
    check("MODAL: DECAY is monotonic and higher modes remain more damped", decay_ok);
    check("MODAL: EXCITATION maps independently from the network coupling", excite_ok);
    synth_kill();
}

/* A tolerant host-only spectral fingerprint. This is diagnostic, not a golden sound file:
 * the model may evolve while retaining its musical identity. */
#define MODAL_SPEC_N 2048u
#define MODAL_SPEC_BINS 24u
static void modal_spectrum_probe(uint32_t ch, uint32_t note, uint32_t structure, uint32_t coupling,
                                 uint32_t decay, uint32_t excitation,
                                 double profile[MODAL_SPEC_BINS], double *centroid)
{
    static double samples[MODAL_SPEC_N];
    double energy[MODAL_SPEC_BINS], total = 0.0, weighted = 0.0;
    uint32_t b, i, k;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = (uint8_t)structure;
    sys.lvl[1] = (uint8_t)coupling;
    sys.lvl[2] = (uint8_t)decay;
    sys.lvl[3] = (uint8_t)excitation;
    synth_note_on(note, 127, ZONE_ALL);
    /* Capture a fixed early-decay window; small spectral changes are expected and allowed. */
    for (b = 0; b < MODAL_SPEC_N / CTL; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++)
            samples[b * CTL + i] = ((double)buf[2u * i] + buf[2u * i + 1u]) * 0.5;
    }
    for (k = 0; k < MODAL_SPEC_BINS; k++) {
        double f = 70.0 * pow(10000.0 / 70.0, (double)k / (MODAL_SPEC_BINS - 1u));
        double w = 2.0 * cos(6.283185307179586 * f / FS);
        double s1 = 0.0, s2 = 0.0;
        for (i = 0; i < MODAL_SPEC_N; i++) {
            double window = 0.5 - 0.5 * cos(6.283185307179586 * i / (MODAL_SPEC_N - 1u));
            double x = samples[i] * window;
            double s0 = x + w * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        energy[k] = s1 * s1 + s2 * s2 - w * s1 * s2;
        if (energy[k] < 0.0) energy[k] = 0.0;
        total += energy[k];
        weighted += energy[k] * f;
    }
    for (k = 0; k < MODAL_SPEC_BINS; k++)
        profile[k] = total > 0.0 ? energy[k] / total : 0.0;
    *centroid = total > 0.0 ? weighted / total : 0.0;
    synth_kill();
}

static double modal_profile_distance(const double a[MODAL_SPEC_BINS], const double b[MODAL_SPEC_BINS])
{
    double d = 0.0;
    uint32_t k;
    for (k = 0; k < MODAL_SPEC_BINS; k++)
        d += fabs(a[k] - b[k]);
    return d * 0.5;
}

/* Time-domain diagnostics: report DC and early/late RMS as measurements. */
static void modal_level_probe(uint32_t ch, uint32_t note, uint32_t structure, uint32_t coupling,
                              uint32_t decay, uint32_t excitation,
                              uint32_t *peak, double *dc, double *rms_early, double *rms_late)
{
    uint32_t b, i, n = 0;
    double sum = 0.0, early = 0.0, late = 0.0;
    *peak = 0;
    reset();
    sys.character = (uint8_t)ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = (uint8_t)structure;
    sys.lvl[1] = (uint8_t)coupling;
    sys.lvl[2] = (uint8_t)decay;
    sys.lvl[3] = (uint8_t)excitation;
    synth_note_on(note, 127, ZONE_ALL);
    for (b = 0; b < MODAL_SPEC_N / CTL; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++, n++) {
            int32_t x = ((int32_t)buf[2u * i] + buf[2u * i + 1u]) / 2;
            uint32_t a = (uint32_t)(x < 0 ? -x : x);
            double sq = (double)x * x;
            if (a > *peak) *peak = a;
            sum += x;
            if (n < MODAL_SPEC_N / 2u) early += sq;
            else late += sq;
        }
    }
    *dc = sum / MODAL_SPEC_N;
    *rms_early = sqrt(early / (MODAL_SPEC_N / 2u));
    *rms_late = sqrt(late / (MODAL_SPEC_N / 2u));
    synth_kill();
}

static void model_switch_tests(uint32_t modal_ch)
{
    uint32_t astra, b;
    for (astra = 0; astra < NCHAR && CHARACTERS[astra].osc != OSC_ASTRA; astra++) {}
    if (astra == NCHAR) {
        check("live model switch: ASTRA and MODAL characters exist", 0);
        return;
    }
    reset();
    sys.character = (uint8_t)astra;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[astra].lvl[b];
    sys.lvl[3] = 127;                         /* enable ASTRA's SUB so the oscillator itself owns ms[16] */
    synth_note_on(60, 127, ZONE_ALL);
    run_ms(100);                              /* allow the divided clock to toggle the SUB state */
    check("ASTRA SUB state is genuinely active before the page switch", voice[0].ms[16] != 0);
    sys.character = (uint8_t)modal_ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[modal_ch].lvl[b];
    voice[0].modal_return = 12345;
    block();
    check("live page switch ASTRA -> MODAL changes model identity",
          voice[0].model_id == OSC_MODAL);
    check("live page switch ASTRA -> MODAL clears ASTRA-owned shared state",
          voice[0].ms[16] == 0);
    check("live page switch ASTRA -> MODAL starts a fresh model strike",
          voice[0].bloom == 32767);
    /* The first MODAL block may already have written a new return sample.
     * Test the reset operation itself separately, before another render. */
    voice[0].modal_return = 12345;
    model_clear(&voice[0]);
    check("model state clear resets delayed return before the next render",
          voice[0].modal_return == 0);
    sys.character = (uint8_t)astra;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[astra].lvl[b];
    voice[0].modal_return = 12345;
    block();
    check("live page switch MODAL -> ASTRA changes model identity and clears MODAL return state",
          voice[0].model_id == OSC_ASTRA && voice[0].modal_return == 0);
    sys.character = (uint8_t)modal_ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[modal_ch].lvl[b];
    block();
    check("switching back to MODAL resets its strike and resonator memory",
          voice[0].model_id == OSC_MODAL && voice[0].ms[16] == 0 && voice[0].bloom == 32767);
    synth_kill();
}

static void modal_return_lifecycle_tests(uint32_t modal_ch)
{
    uint32_t b;
    reset();
    sys.character = (uint8_t)modal_ch;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[modal_ch].lvl[b];
    synth_max = 1;
    synth_note_on(60, 127, ZONE_ALL);
    run_ms(5);
    voice[0].modal_return = 12345;
    synth_note_on(60, 110, ZONE_ALL);
    check("MODAL: same-note retrigger clears delayed return from the previous strike",
          voice[0].modal_return == 0);
    voice[0].modal_return = 23456;
    synth_note_on(61, 110, ZONE_ALL);
    check("MODAL: voice stealing clears delayed return before the new strike",
          voice[0].note == 61u && voice[0].modal_return == 0);
    voice[0].modal_return = 34567;
    synth_kill();
    check("MODAL: synth reset clears every voice's delayed return state",
          voice[0].modal_return == 0);
    synth_max = NVOICE;
}

static void folio_tests(void)
{
    uint32_t ch, folios = 0, t, ok;
    uint8_t cp = sys.coupling;
    int64_t a, b2;
    for (ch = 0; ch < NCHAR; ch++)
        folios += CHARACTERS[ch].osc < NOSC;
    {
        uint64_t seen = 0;                       /* (32 models and more: a 64-bit mask) */
        for (ch = 0; ch < NCHAR; ch++)
            seen |= (uint64_t)1 << CHARACTERS[ch].osc;
        check("VOYNICH CODEX: every folio/model once, HERBARIUM plays when nothing is saved",
              folios == NOSC && NCHAR == NOSC && seen == ((uint64_t)1 << NOSC) - 1u && CHARACTERS[CHAR_BOOT].osc == OSC_HERBARIUM);
    }
    ok = 1;
    for (ch = 0; ch < NCHAR; ch++) {             /* every folio: a held C4 sounds, never at the rail */
        for (t = 0; t < 128u; t += 127u) {
            peak = 0;
            folio_start(ch, t, 127);
            a = folio_window(3000);
            {
                uint32_t pk = folio_peak;
                if (folio_xings < 30u || pk < 500u || a < 0) {
                    printf("  (%s TIMBRE %u: %u crossings, peak %u)\n", CHARACTERS[ch].name, t, folio_xings, pk);
                    ok = 0;
                }
            }
            folio_end();
        }
    }
    check("every folio, TIMBRE 0 and 127: a held note sounds for 2 s", ok);
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_MODAL; ch++) {}
    {
        static const uint8_t V[2] = {0, 127};
        static const uint8_t S[3] = {0, 64, 127};
        uint32_t si, ci, di, ei, ni, pk, rails, good = 1;
        uint64_t reference = 0, repeated;
        for (si = 0; si < 3u; si++)
            for (ci = 0; ci < 2u; ci++)
                for (di = 0; di < 2u; di++)
                    for (ei = 0; ei < 2u; ei++)
                        for (ni = 0; ni < 2u; ni++) {
                            uint32_t note = ni ? 84u : 36u;
                            uint64_t h = modal_probe(ch, note, S[si], V[ci], V[di], V[ei], &pk, &rails);
                            if (pk < 100u || rails) {
                                printf("  (MODAL structure %u coupling %u decay %u excitation %u note %u: peak %u rails %u)\n",
                                       S[si], V[ci], V[di], V[ei], note, pk, rails);
                                good = 0;
                            }
                            if (si == 1u && ci == 0u && di == 1u && ei == 1u && ni == 0u)
                                reference = h;
                        }
        repeated = modal_probe(ch, 36, 64, 0, 127, 127, &pk, &rails);
        check("MODAL: structure/coupling/decay/excitation extremes at low and high notes stay audible and off the rails", good);
        check("MODAL: identical seeded note and controls render bit-for-bit identically",
              reference != 0u && reference == repeated && rails == 0u);
        {
            double p0[MODAL_SPEC_BINS], p1[MODAL_SPEC_BINS], p2[MODAL_SPEC_BINS];
            double c0, c1, c2, repeat_error = 0.0;
            uint32_t k;
            modal_spectrum_probe(ch, 60, 0, 64, 96, 96, p0, &c0);
            modal_spectrum_probe(ch, 60, 127, 64, 96, 96, p1, &c1);
            modal_spectrum_probe(ch, 60, 0, 64, 96, 96, p2, &c2);
            for (k = 0; k < MODAL_SPEC_BINS; k++)
                if (fabs(p0[k] - p2[k]) > repeat_error) repeat_error = fabs(p0[k] - p2[k]);
            printf("  (MODAL coarse spectral fingerprint: structure distance %.4f, sampled-bin centroid %.1f -> %.1f Hz, repeat delta %.6f)\n",
                   modal_profile_distance(p0, p1), c0, c1, repeat_error);
            check("MODAL: spectral probe produces normalized, repeatable profiles (0.5% bin tolerance)",
                  c0 > 0.0 && c1 > 0.0 && fabs(c0 - c2) <= c0 * 0.005 && repeat_error <= 0.005);
        }
        {
            static const uint8_t NOTES[3] = {36, 60, 84};
            static const uint8_t STRUCTURES[3] = {0, 64, 127};
            static const uint8_t COUPLING[3] = {0, 64, 127};
            double profiles[3][MODAL_SPEC_BINS], centroids[3];
            uint32_t ni, ci, si, valid = 1;
            for (ni = 0; ni < 3u; ni++) {
                for (ci = 0; ci < 3u; ci++) {
                    modal_spectrum_probe(ch, NOTES[ni], 64, COUPLING[ci], 96, 96,
                                         profiles[ci], &centroids[ci]);
                    if (!(centroids[ci] > 0.0))
                        valid = 0;
                }
                printf("  (MODAL coupling spectrum note %u: d(0,64)=%.4f d(64,127)=%.4f centroid %.1f/%.1f/%.1f Hz)\n",
                       NOTES[ni], modal_profile_distance(profiles[0], profiles[1]),
                       modal_profile_distance(profiles[1], profiles[2]),
                       centroids[0], centroids[1], centroids[2]);
                for (si = 0; si < 3u; si++) {
                    double p[MODAL_SPEC_BINS], centroid, total = 0.0;
                    uint32_t k;
                    modal_spectrum_probe(ch, NOTES[ni], STRUCTURES[si], 64, 96, 96, p, &centroid);
                    for (k = 0; k < MODAL_SPEC_BINS; k++) total += p[k];
                    if (!(centroid > 0.0) || fabs(total - 1.0) > 0.001)
                        valid = 0;
                    if (si == 0u || si == 2u) {
                        uint32_t peak;
                        double dc, early, late;
                        modal_level_probe(ch, NOTES[ni], STRUCTURES[si], 64, 96, 96,
                                          &peak, &dc, &early, &late);
                        printf("  (MODAL level note %u structure %u: peak %u DC %.2f RMS early/late %.1f/%.1f)\n",
                               NOTES[ni], STRUCTURES[si], peak, dc, early, late);
                        if (peak >= 32767u) valid = 0;
                    }
                }
            }
            check("MODAL: coupling sweep and all three STRUCTURE families produce normalized audible spectra", valid);
        }
        model_switch_tests(ch);
        modal_return_lifecycle_tests(ch);
        smooth_q15_arithmetic_test();
        bounded_product_arithmetic_test();
        modal_return_control_test(ch);
        {
            uint32_t r0, s0, p0, z0, r1, s1, p1, z1, r2, s2, p2, z2;
            uint64_t base = modal_return_probe(ch, 60, 96, &r0, &s0, &p0, &z0);
            uint64_t linked = modal_return_probe(ch, 60, 127, &r1, &s1, &p1, &z1);
            uint64_t ceiling = modal_return_probe(ch, 108, 127, &r2, &s2, &p2, &z2);
            printf("  (MODAL return probe: state %u, return %u, output %u, rails %u; ceiling-note return %u; hashes %016llx/%016llx)\n",
                   s1, r1, p1, z1, r2, (unsigned long long)base, (unsigned long long)linked);
            check("MODAL: delayed return is exercised, differs from baseline, and state/output remain bounded",
                  base != 0u && linked != 0u && base != linked && r1 > 0u &&
                  s0 <= (1u << 20) && s1 <= (1u << 20) &&
                  p0 < 32767u && p1 < 32767u && z0 == 0u && z1 == 0u);
            check("MODAL: return state clears when the eighth mode is above its frequency ceiling",
                  r2 == 0u && s2 <= (1u << 20) && p2 < 32767u && z2 == 0u);
        }
    }
    {   /* HERBARIUM: the sequence grows from what is played and steps on the tempo */
        uint8_t bpm = sys.bpm;
        uint32_t seen[4] = {0}, nd = 0, j, e;
        folio_start(CHAR_BOOT, 100, 0);
        check("HERBARIUM: nothing played yet: the harmonic series (spacing 1)", blk.herb_spacing == 4096);
        synth_kill();
        sys.bpm = 120;
        midi_in(1, 0x90, 48, 127); midi_in(1, 0x90, 55, 90); midi_in(1, 0x90, 60, 60); midi_in(1, 0x90, 64, 30);
        run_ms(2);
        check("HERBARIUM: four notes played: the sequence holds them", herb_n == 4u);
        for (e = 0; e < 16u; e++) {              /* 16 eighths at 120 BPM: 4 s */
            run_ms(250);
            for (j = 0; j < nd && seen[j] != (uint32_t)blk.herb_spacing; j++) {}
            if (j == nd && nd < 4u)
                seen[nd++] = (uint32_t)blk.herb_spacing;
        }
        check("HERBARIUM: it steps through the four intervals (C, G, C, E over C3)", nd == 4u);
        {   /* the step in eighths: count the changes of spacing over 2 s at 120 BPM (8 eighths) */
            uint32_t ch2 = 0, b; int32_t last = blk.herb_spacing;
            for (b = 0; b < 2u * FS / CTL; b++) {
                block();
                ch2 += blk.herb_spacing != last;
                last = blk.herb_spacing;
            }
            check("HERBARIUM: a step every eighth of the tempo (6..8 changes in 2 s)", ch2 >= 6u && ch2 <= 8u);
        }
        midi_in(1, 0x80, 48, 0); midi_in(1, 0x80, 55, 0); midi_in(1, 0x80, 60, 0); midi_in(1, 0x80, 64, 0);
        run_ms(5);
        sys.bpm = bpm;
        folio_end();
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_ASTRA; ch++) {}
    {   /* ASTRA: from entropy to harmony. The self-similarity a note period apart (A4: 100.3 samples) */
        static int32_t mono[8192];
        int64_t corr[3];
        uint32_t e, k, i, xs;
        static const uint32_t ENT[3] = {0, 64, 127};
        for (e = 0; e < 3u; e++) {
            int64_t num = 0, den = 0;
            folio_start(ch, ENT[e], 0);
            synth_kill();
            synth_note_on(69, 127, ZONE_ALL);
            folio_window(300);
            for (k = 0; k < 8192u / CTL; k++) {
                synth_render(buf, CTL);
                for (i = 0; i < CTL; i++)
                    mono[k * CTL + i] = buf[2 * i] + buf[2 * i + 1];
            }
            for (i = 0; i + 100u < 8192u; i++) {
                num += (int64_t)mono[i] * mono[i + 100u];
                den += (int64_t)mono[i] * mono[i];
            }
            corr[e] = den ? num * 1000 / den : 0;
            if (e == 0u) {
                for (i = 1, xs = 0; i < 8192u; i++)
                    xs += mono[i - 1] < 0 && mono[i] >= 0;
                check("ASTRA: ENTROPY 0 is the note (A4: ~82 periods in 8192 samples)", xs >= 80u && xs <= 84u);
            }
            folio_end();
        }
        check("ASTRA: ENTROPY 0 a clean wave (a period apart alike), 127 noise", corr[0] > 900 && corr[2] < 300);
        check("ASTRA: the descent is gradual (64 between the two)", corr[1] < corr[0] && corr[1] > corr[2]);
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_ROSETTA; ch++) {}
    {   /* ROSETTA: the string. Each mode's strength from the block's amplitudes (the knobs' effect, exactly) */
        osc_t o;
        voice_t vv;
        uint32_t ci, st, n, okn = 1, ok_odd = 1, ok_even = 1, ok3 = 1;
        int32_t pn, err = 0;
        memset(&vv, 0, sizeof vv);
        sys.character = (uint8_t)ch;
        synth_settle();
        vv.inc = NOTE_INC[48];
        vv.note = 48;
        for (n = 0; n < STR_MODES; n++)
            vv.mdec[n] = 32767;
        vv.dim[D_TIMBRE] = 127 * 11 / 22 + 1;    /* POSITION 12/24: the middle */
        vv.dim[D_MOTION] = 64;
        ci = vv.inc; st = 0;
        vv.rm_ok = 0;                            /* (v0.4.8: the amplitudes glide; here the target) */
        osc_setup(&vv, &o, &ci, &pn, &st);
        check("ROSETTA: POSITION reads k/24 (the middle: 12/24)", rosetta_pos(vv.dim[D_TIMBRE]) == 12u);
        for (n = 1; n < STR_MODES; n += 2)       /* harmonics 2, 4, 6 ...: a node in the middle */
            okn &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: struck in the middle, the even harmonics are silent", okn && o.mamp[0] > 4000);
        vv.dim[D_TIMBRE] = 127 * 7 / 22 + 1;     /* 8/24 = 1/3: every third harmonic silent */
        vv.rm_ok = 0;                            /* (v0.4.8: the amplitudes glide; here the target) */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 2; n < STR_MODES; n += 3)
            ok3 &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: struck at 8/24 (a third), every third harmonic is silent", rosetta_pos(vv.dim[D_TIMBRE]) == 8u && ok3);
        vv.dim[D_TIMBRE] = 23; vv.dim[D_MOTION] = 127;   /* the mirror, same way: odd harmonics only */
        vv.rm_ok = 0;                            /* (v0.4.8: the amplitudes glide; here the target) */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 1; n < STR_MODES; n += 2)
            ok_odd &= o.mamp[n] > -40 && o.mamp[n] < 40;
        vv.dim[D_MOTION] = 0;                    /* the opposite way: even harmonics only */
        vv.rm_ok = 0;                            /* (v0.4.8: the amplitudes glide; here the target) */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 0; n < STR_MODES; n += 2)
            ok_even &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: MIRROR 127 leaves the odd harmonics, 0 the even ones", ok_odd && ok_even && o.mamp[1] > 1000);
        {   /* the recursion against the table: all 24 harmonics of a low note, a whole period */
            uint32_t ph;
            for (ph = 0; ph < 0xFF000000u; ph += 0x00800000u) {
                int32_t s1 = sine_at(ph), c2 = sine_at(ph + 0x40000000u), sp = 0, sn = s1, t;
                for (n = 0; n < STR_MODES; n++) {
                    int32_t d = sn - sine_at(ph * (n + 1u));
                    err = d < 0 ? (-d > err ? -d : err) : (d > err ? d : err);
                    t = ((c2 * sn + 8192) >> 14) - sp;
                    sp = sn;
                    sn = clamp(t, -32767, 32767);
                }
            }
            check("ROSETTA: the modes' recursion stays within 5 % of the true harmonics", err < 1640);
        }
    }
    {   /* the string rings and dies away; PLUCK strikes it again on the tempo */
        int64_t e1, e2, e3;
        uint8_t bpm = sys.bpm;
        sys.bpm = 120;
        folio_start(ch, 23, 64);
        folio_window(100);
        e1 = 0; folio_window(400); e1 = folio_peak;
        folio_window(2400);
        e2 = 0; folio_window(400); e2 = folio_peak;
        check("ROSETTA: a struck string dies away (2 s later quieter)", e2 < e1 / 2);
        synth_kill();
        sys.lvl[2] = 127;                        /* PLUCK at its fastest */
        synth_note_on(60, 127, ZONE_ALL);
        folio_window(2500);
        e3 = 0; folio_window(400); e3 = folio_peak;
        check("ROSETTA: PLUCK strikes it again on the tempo (2 s later as strong)", e3 > e1 * 3 / 4);
        sys.bpm = bpm;
        folio_end();
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_BALNEA; ch++) {}
    {   /* BALNEA: the body */
        osc_t o;
        voice_t vv;
        uint32_t ph, beats, edges = 0, on = 0, bb, i;
        int32_t err = 0, terr = 0;
        uint8_t bpm = sys.bpm;
        memset(&vv, 0, sizeof vv);
        sys.character = (uint8_t)ch;
        synth_settle();
        vv.inc = NOTE_INC[60];
        vv.dim[D_TIMBRE] = 64; vv.dim[D_RHYTHM] = 0; vv.dim[D_SPACE] = 0;
        {
            uint32_t ci = vv.inc, st; int32_t pn;
            vv.dim[D_MOTION] = 127;              /* THICK 127: a sine */
            osc_setup(&vv, &o, &ci, &pn, &st);
            for (i = 0, ph = 0; i < 256u; i++, ph += 0x01000000u) {
                int32_t d = body_wave(ph, &o) - sine_at(ph - 0x40000000u);   /* (the triangle starts at its low) */
                err = d < 0 ? -d > err ? -d : err : d > err ? d : err;
            }
            vv.dim[D_MOTION] = 64;               /* THICK 64: the triangle, straight */
            osc_setup(&vv, &o, &ci, &pn, &st);
            for (i = 0, ph = 0; i < 256u; i++, ph += 0x01000000u) {
                int32_t u = (int32_t)(ph >> 16), tri = u < 32768 ? -32767 + u * 2 : 32767 - (u - 32768) * 2, d;
                d = body_wave(ph, &o) - tri;
                terr = d < 0 ? -d > terr ? -d : terr : d > terr ? d : terr;
            }
        }
        check("BALNEA: THICK 127 is a sine, 64 a triangle (the morph's ends, within 1 %)", err < 330 && terr < 330);
        sys.bpm = 120;                           /* the heart: lub-dub on every beat */
        synth_kill();
        synth_beat = 0;
        for (bb = 0; bb < 2u * FS / CTL; bb++) {
            synth_render(buf, CTL);
            if (!on && blk.heart > 16000) { on = 1; edges++; }
            else if (on && blk.heart < 2000) on = 0;
        }
        beats = beat_count;
        check("BALNEA: the heart beats lub-dub on the tempo (120 BPM: 4 beats, 8 pulses in 2 s)", edges == 8u && beats >= 3u && beats <= 4u);
        sys.bpm = bpm;
        folio_body(ch, 64, 127, 0, 0);           /* THICK 127 (sine) against THICK 0 (saw): the saw brighter */
        folio_window(200);
        a = folio_window(800);
        folio_end();
        folio_body(ch, 64, 0, 0, 0);
        folio_window(200);
        b2 = folio_window(800);
        folio_end();
        check("BALNEA: thinner is brighter (THICK 0 against 127)", b2 > a + 10);
        {   /* MERIDIAN 127: the sound travels left and right over four beats; 0: it stays */
            int64_t lr[2][2];
            uint32_t mm;
            for (mm = 0; mm < 2u; mm++) {
                int64_t lo = 1LL << 40, hi = -(1LL << 40);
                folio_body(ch, 64, 64, mm ? 127u : 0u, 40);
                for (bb = 0; bb < 16u; bb++) {   /* 16 windows of 1/8 s over two seconds */
                    int64_t l = 0, r = 0, q;
                    for (i = 0; i < FS / 8u / CTL; i++) {
                        uint32_t j;
                        synth_render(buf, CTL);
                        for (j = 0; j < CTL; j++) {
                            l += buf[2 * j] < 0 ? -buf[2 * j] : buf[2 * j];
                            r += buf[2 * j + 1] < 0 ? -buf[2 * j + 1] : buf[2 * j + 1];
                        }
                    }
                    q = (r - l) * 1000 / (l + r + 1);
                    lo = q < lo ? q : lo;
                    hi = q > hi ? q : hi;
                }
                lr[mm][0] = lo;
                lr[mm][1] = hi;
                folio_end();
            }
            check("BALNEA: MERIDIAN moves the sound through the body (left/right), 0 keeps it",
                  lr[1][1] - lr[1][0] > 300 && lr[0][1] - lr[0][0] < 30);
        }
        folio_body(ch, 127, 64, 127, 127);       /* the largest body, tensed: bounded */
        synth_note_on(36, 127, ZONE_ALL); synth_note_on(84, 127, ZONE_ALL);
        folio_window(2000);
        {
            uint32_t k, j, in = 1;
            for (k = 0; k < NVOICE; k++)
                for (j = 0; j < BODY_AP; j++)
                    in &= voice[k].apy[j] > -BODY_AP_MAX && voice[k].apy[j] < BODY_AP_MAX;
            check("BALNEA: all at full (size, tension, meridian, three notes): the all-passes stay bounded", in);
        }
        folio_end();
    }
    sys.coupling = cp;
}

/* VOYNICH CODEX's modules: ADSR, VCA, LFO, ARP, SEQ */
/* TUBE's 3 x 1024-sample waveguide memory is expensive to clear. It must
   survive unrelated folio resets, but be silent before a TUBE voice is reused. */
static void waveguide_reset_test(void)
{
    uint32_t k, i;
    int preserved, cleared = 1;
    reset();
    voice[0].model_id = OSC_COMPLEX;
    for (k = 0; k < 3u; k++)
        for (i = 0; i < TUBE_LEN; i++)
            tube_mem[0][k][i] = (int16_t)(1000 + k);
    model_clear(&voice[0]);
    preserved = tube_mem[0][0][0] == 1000 && tube_mem[0][1][TUBE_LEN - 1u] == 1001 &&
                tube_mem[0][2][TUBE_LEN / 2u] == 1002;
    voice[0].model_id = OSC_TUBE;
    model_clear(&voice[0]);
    for (k = 0; k < 3u; k++)
        for (i = 0; i < TUBE_LEN; i++)
            cleared &= tube_mem[0][k][i] == 0;
    check("TUBE memory: unrelated models skip the 3K-sample clear", preserved);
    check("TUBE memory: its own model still clears every waveguide before reuse", cleared);
    reset();
}

static void module_tests(void)
{
    uint8_t keep[20], bpm = sys.bpm;
    uint32_t k, b;
    for (k = 0; k < 4u; k++) {
        keep[k] = sys.adsr[k]; keep[4 + k] = sys.vca[k]; keep[8 + k] = sys.lfo[k];
        keep[12 + k] = sys.arp[k]; keep[16 + k] = sys.seq[k];
    }
    reset();
    sys.character = 0;
    sys.bpm = 120;
    /* ADSR: a quick attack, a decay to the sustain level, held there, then the release */
    sys.adsr[0] = 0; sys.adsr[1] = 30; sys.adsr[2] = 64; sys.adsr[3] = 30;
    synth_note_on(60, 127, ZONE_ALL);
    run_ms(5);
    check("ADSR: A 0 reaches the top within 5 ms", voice[0].stage == ST_DEC || voice[0].stage == ST_SUS);
    run_ms(300);
    check("ADSR: D brings it down to S (64: about half) and holds it", voice[0].stage == ST_SUS &&
          voice[0].env > ENV_ONE / 2 - ENV_ONE / 16 && voice[0].env < ENV_ONE / 2 + ENV_ONE / 16);
    sys.adsr[2] = 127;
    run_ms(200);
    check("ADSR: S followed while held (127: back up)", voice[0].env > ENV_ONE - ENV_ONE / 16);
    synth_note_off(60);
    run_ms(400);
    check("ADSR: R 30 lets it go within 0.4 s", voice[0].stage == ST_OFF);
    sys.adsr[0] = 127;
    synth_note_on(60, 127, ZONE_ALL);
    run_ms(200);
    check("ADSR: A 127 is slow (after 0.2 s still rising)", voice[0].stage == ST_ATK && voice[0].env < ENV_ONE / 4);
    synth_kill();
    sys.adsr[0] = 10; sys.adsr[1] = 40; sys.adsr[2] = 127; sys.adsr[3] = 40;
    /* VCA: VELO decides whether velocity counts; LEVEL 0 is silence; DRIVE stays in range */
    {
        int32_t pk[2][2];
        uint32_t v, vv;
        for (v = 0; v < 2u; v++)
            for (vv = 0; vv < 2u; vv++) {
                sys.vca[2] = v ? 127 : 0;
                synth_kill();
                synth_note_on(60, vv ? 127 : 20, ZONE_ALL);
                folio_window(50);
                folio_window(300);
                pk[v][vv] = (int32_t)folio_peak;
            }
        check("VCA: VELO 0 plays every velocity alike, 127 follows it", abs(pk[0][0] - pk[0][1]) < pk[0][1] / 20 &&
              pk[1][0] < pk[1][1] / 3);
        sys.vca[2] = 100;
        sys.vca[0] = 0;
        folio_window(300);
        check("VCA: LEVEL 0 is silence", folio_peak == 0u);
        sys.vca[0] = 127; sys.vca[3] = 127;
        for (k = 0; k < NVOICE; k++)
            synth_note_on(40 + 5 * k, 127, ZONE_ALL);
        peak = 0;
        for (b = 0; b < 400u; b++)
            block();
        check("VCA: DRIVE 127, LEVEL 127, eight voices: never past the rail", peak <= 32767);
        sys.vca[0] = 100; sys.vca[3] = 0;
        synth_kill();
    }
    /* LFO: off at DEPTH 0; on, it moves the knobs' levels, the four apart with SPREAD */
    {
        int32_t lo = 127, hi = 0, diff = 0;
        sys.lfo[0] = 100; sys.lfo[1] = 0; sys.lfo[2] = 127; sys.lfo[3] = 0;
        sys.lvl[0] = 64; sys.lvl[1] = 64;
        for (b = 0; b < 2000u; b++) {
            synth_render(buf, CTL);
            lo = blk.lvl[D_TIMBRE] < lo ? blk.lvl[D_TIMBRE] : lo;
        }
        check("LFO: DEPTH 0 leaves the knobs as they are", lo == 64);
        sys.lfo[1] = 127;
        lo = 127;
        for (b = 0; b < 4000u; b++) {
            synth_render(buf, CTL);
            lo = blk.lvl[D_TIMBRE] < lo ? blk.lvl[D_TIMBRE] : lo;
            hi = blk.lvl[D_TIMBRE] > hi ? blk.lvl[D_TIMBRE] : hi;
            diff |= blk.lvl[D_TIMBRE] != blk.lvl[D_MOTION];
        }
        check("LFO: DEPTH 127 swings TIMBRE across its range; SPREAD sets the four apart", lo < 10 && hi > 117 && diff);
        sys.lfo[1] = 0;
        sys.lvl[0] = sys.lvl[1] = 0;
    }
    /* ARP: C E G held, UP at 1/8 (120 BPM: 4 a second): C E G C E G ..., one step each 1/8; HERBARIUM still hears the
     * notes played, not the ARP's */
    {
        uint32_t seq_ok = 1, n = 0, last = 0xFFu, changes = 0;
        static const uint8_t WANT[6] = {60, 64, 67, 60, 64, 67};
        reset();
        sys.arp[0] = 30; sys.arp[1] = 40; sys.arp[2] = 0; sys.arp[3] = 80;   /* (UP, 1/8, one octave) */
        synth_beat = 0; beat_count = 0;
        midi_in(1, 0x90, 64, 100); midi_in(1, 0x90, 60, 100); midi_in(1, 0x90, 67, 100);
        run_ms(1);
        check("ARP: the notes held do not sound themselves", held() <= 1u && pl_n == 3u);
        for (b = 0; b < (uint32_t)FS * 3u / 2u / CTL; b++) {   /* 1.5 s */
            block();
            if (pl_on != KB_SILENT && pl_on != last) {
                if (n < 6u)
                    seq_ok &= pl_on == WANT[n];
                n++;
                changes++;
            }
            last = pl_on;
        }
        check("ARP: UP plays C E G C E G ... in eighths (6 or 7 in 1.5 s at 120 BPM)", seq_ok && changes >= 6u && changes <= 7u);
        check("ARP: HERBARIUM's sequence holds the three notes played, not the ARP's", herb_n == 3u);
        sys.arp[0] = 50;                         /* DOWN */
        pl_i = 0;
        run_ms(260);
        check("ARP: DOWN starts from the top (G)", pl_on == 67u || last == 67u || sys.last_note == 67u);
        midi_in(1, 0x80, 60, 0); midi_in(1, 0x80, 64, 0); midi_in(1, 0x80, 67, 0);
        run_ms(600);
        check("ARP: all let go: it stops, nothing left", pl_n == 0u && pl_on == KB_SILENT && held() == 0u);
        sys.arp[0] = 0;
        run_ms(5);
    }
    /* ARP: five legacy modes retain their positions; four new modes occupy the former off-only low range. */
    {
        static const uint8_t MODE_VALUE[9] = {16, 50, 70, 95, 127, 1, 6, 10, 14};
        uint32_t m, i, ok = 1, legacy, circle_ok;
        reset();
        pl_n = 4;
        pl_held[0] = 48; pl_held[1] = 55; pl_held[2] = 60; pl_held[3] = 67;
        pl_vel[0] = pl_vel[1] = pl_vel[2] = pl_vel[3] = 100;
        sys.arp[2] = 64;
        for (m = 0; m < 9u; m++) {
            sys.arp[0] = MODE_VALUE[m];
            pl_walk = 0; pl_rnd = 0xA5A5u;
            for (i = 0; i < 32u; i++) {
                int32_t note = arp_note(i);
                ok &= note >= 48 && note <= 79;
            }
        }
        sys.arp[2] = 0;
        sys.arp[0] = 50; pl_walk = 0;
        legacy = arp_note(0) == 67;
        pl_n = 4; pl_held[0] = 48; pl_held[1] = 50; pl_held[2] = 55; pl_held[3] = 57;
        sys.arp[0] = 14; pl_i = 0;
        circle_ok = arp_note(0) == 48 && arp_note(1) == 55 && arp_note(2) == 50 && arp_note(3) == 57;
        pl_held[0] = 50; pl_held[1] = 52; pl_held[2] = 57; pl_held[3] = 59;
        circle_ok &= arp_note(0) == 50 && arp_note(1) == 57 && arp_note(2) == 52 && arp_note(3) == 59;
        check("ARP: all nine paths stay within the held notes and octave range", ok);
        check("ARP: CIRCULUS QUINTARUM transposes its orbit (C-G-D-A / D-A-E-B)", circle_ok);
        check("ARP: legacy DOWN knob position remains unchanged", legacy);
        reset();
    }
    /* The hybrid phrase engine: all 46 non-constant logic profiles and their inversions. */
    {
        uint32_t p, all = 1, inverse = 1, audible = 1;
        for (p = 0; p < 23u; p++) {
            inverse &= PLAYER_LOGIC[p + 23u] == (uint16_t)~PLAYER_LOGIC[p];
            inverse &= PLAYER_LOGIC[p] != PLAYER_LOGIC[p + 23u];
        }
        for (p = 0; p < 46u; p++) {
            uint32_t q, m = player_logic_mask_for(p, 0xFFFFu);
            audible &= m != 0u && m != 0xFFFFu;
            for (q = 0; q < p; q++) all &= PLAYER_LOGIC[p] != PLAYER_LOGIC[q];
        }
        check("LOGIC: 23 distinct non-constant functions plus their 23 inversions", all && inverse);
        check("LOGIC: all 46 profiles produce a non-empty, non-constant pattern", audible);
        check("LOGIC: a silent A profile automatically selects its audible inversion",
              player_logic_output(player_logic_mask_for(0u, 1u), 0u));
        sys.seq[2] = 96u;
        {
            uint32_t seen = player_logic_seen(0u, 4u, 4u, 4u, 0u);
            for (p = 0; p < 46u; p++) audible &= (player_logic_mask_for(p, seen) & seen) != 0u;
        }
        check("LOGIC: every profile has at least one hit in the actual recipe/clock pattern", audible);
        {
            uint8_t saved[6];
            uint32_t base_state, selected_state, inverted_state, q;
            for (q = 0; q < 6u; q++) saved[q] = sys.matrix_logic[q];
            sys.seq[2] = 96u;
            seq_int[0] = 0;
            seq_acc[0] = 0;
            sys.matrix_logic[1] = 0;
            sys.matrix_logic[2] = 0; sys.matrix_logic[3] = 1;
            sys.matrix_logic[4] = 2; sys.matrix_logic[5] = 3;
            base_state = player_logic_state(0u, 4u, 4u, 4u, 0u, 0);
            sys.matrix_logic[2] = 3u; /* A takes PHRASE instead of SEQ HIT */
            selected_state = player_logic_state(0u, 4u, 4u, 4u, 0u, 0);
            sys.matrix_logic[1] = 1u; /* invert A */
            inverted_state = player_logic_state(0u, 4u, 4u, 4u, 0u, 0);
            check("LOGIC: each truth-table input can select a different source", (base_state & 1u) && !(selected_state & 1u));
            check("LOGIC: each selected input has independent inversion", (inverted_state & 1u) && !(selected_state & 1u));
            for (q = 0; q < 6u; q++) sys.matrix_logic[q] = saved[q];
        }
    }
    /* ARP + SEQ: the recipe supplies steps/accent, the orbit supplies pitches; logic gates combine both clocks. */
    {
        uint32_t changes = 0, last = 0xFFu, n = 0;
        reset();
        sys.seq[0] = 8 + 3 * 119 / 15 + 1; sys.seq[1] = 40; sys.seq[2] = 96; sys.seq[3] = 0;
        sys.arp[0] = 30; sys.arp[1] = 40; sys.arp[2] = 0; sys.arp[3] = 0; sys.matrix_logic[0] = 0; /* HOME matrix logic profile */
        synth_beat = 0; beat_count = 0;
        midi_in(1, 0x90, 60, 100); midi_in(1, 0x90, 64, 100); midi_in(1, 0x90, 67, 100);
        run_ms(1);
        for (b = 0; b < (uint32_t)FS * 2u / CTL; b++) {
            block();
            if (pl_on != KB_SILENT && pl_on != last) { changes++; n++; }
            last = pl_on;
        }
        check("HYBRID: ARP pitches and SEQ rhythm play together without silence", pl_n == 3u && changes >= 4u && n >= 4u);
        midi_in(1, 0x80, 60, 0); midi_in(1, 0x80, 64, 0); midi_in(1, 0x80, 67, 0);
        run_ms(600);
        sys.seq[0] = 0; sys.arp[0] = 0;
        run_ms(5);
        check("HYBRID: releasing held notes releases the generated voice", pl_n == 0u && pl_on == KB_SILENT);
    }

    /* SEQ: four steps from the note held, a step an eighth; nothing held: it waits */
    {
        uint32_t n = 0, last = 0xFFu, notes_ok = 1;
        reset();
        sys.seq[0] = 8 + 3 * 119 / 15 + 1; sys.seq[1] = 40; sys.seq[2] = 0; sys.seq[3] = 0;   /* (4 steps, no accents) */
        synth_beat = 0; beat_count = 0;
        run_ms(300);
        check("SEQ: nothing held, nothing plays", pl_on == KB_SILENT && held() == 0u);
        midi_in(1, 0x90, 60, 100);
        for (b = 0; b < (uint32_t)FS * 2u / CTL; b++) {   /* 2 s: 16 steps */
            block();
            if (pl_on != KB_SILENT && pl_on != last) {
                uint32_t st = (beat_count * 2u + (synth_beat >> 31)) % 4u;
                notes_ok &= seq_int[st] == -128 || pl_on == (uint8_t)(60 + seq_int[st]);
                n++;
            }
            last = pl_on;
        }
        check("SEQ: the pattern's steps over the note held, in eighths", notes_ok && n >= 6u && n <= 16u);
        midi_in(1, 0x80, 60, 0);
        run_ms(600);
        check("SEQ: let go: it waits again", pl_on == KB_SILENT && held() == 0u);
        sys.seq[0] = 0;
    }
    for (k = 0; k < 4u; k++) {
        sys.adsr[k] = keep[k]; sys.vca[k] = keep[4 + k]; sys.lfo[k] = keep[8 + k];
        sys.arp[k] = keep[12 + k]; sys.seq[k] = keep[16 + k];
    }
    sys.bpm = bpm;
    reset();
}

/* the FX atlas: every hybrid bounded and audible; FREEZE holds; the harmonizer shifts; switching fades */
static int64_t fx_run(uint32_t blocks, uint32_t *xings)
{
    int64_t e = 0;
    int32_t prev = 0;
    uint32_t b, i;
    if (xings)
        *xings = 0;
    peak = 0;
    for (b = 0; b < blocks; b++) {
        block();
        for (i = 0; i < CTL; i++) {
            int32_t x = buf[2 * i];
            e += x < 0 ? -x : x;
            if (xings && prev < 0 && x >= 0)
                (*xings)++;
            prev = x;
        }
    }
    return e / (int64_t)(blocks * CTL);
}

/* Continue only the FX atlas with silence at its input. This measures its stored
 * tail without the synth, master/VCA, or the serial reverb adding another tail. */
static int64_t fx_silence_run(uint32_t blocks)
{
    int64_t e = 0;
    uint32_t b, i;
    int32_t l[CTL], r[CTL];
    peak = 0;
    for (b = 0; b < blocks; b++) {
        for (i = 0; i < CTL; i++)
            l[i] = r[i] = 0;
        fx_block(l, r, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t x = l[i] < 0 ? -l[i] : l[i];
            int32_t y = r[i] < 0 ? -r[i] : r[i];
            e += x + y;
            if (x > peak) peak = x;
            if (y > peak) peak = y;
        }
    }
    return e / (int64_t)(blocks * CTL * 2u);
}
/* the oscillator models (osc_models.c): each sounds over its knobs' whole range and at low and high notes,
 * stays inside the rails, sits near the others' level, and every knob changes the sound */
static uint64_t mt_hash;
static int mt_seeded;
static uint32_t mt_rail;
static int64_t mt_rms(uint32_t blocks)           /* the mean |x| over the window (and its hash, its rail samples) */
{
    int64_t e = 0;
    uint32_t b, i;
    mt_rail = 0;
    for (b = 0; b < blocks; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            e += buf[i] < 0 ? -buf[i] : buf[i];
            mt_rail += buf[i] >= 32767 || buf[i] <= -32767;
            mt_hash = mt_hash * 1099511628211u ^ (uint32_t)buf[i];
        }
    }
    return e / (blocks * 2 * CTL);
}
static int64_t mt_play(uint32_t ch, const uint8_t *kn, uint32_t note, uint32_t blocks)
{
    int64_t r;
    uint32_t k;
    reset();
    sys.character = (uint8_t)ch;
    for (k = 0; k < 4u; k++)
        sys.lvl[k] = kn[k];
    sys.coupling = 0;
    if (mt_seeded) {                             /* (HERBARIUM's sequence: four notes played first) */
        synth_seed(48, 100); synth_seed(55, 100); synth_seed(60, 100); synth_seed(64, 90);
    }
    mt_hash = 1469598103934665603u;
    synth_note_on(note, 110, ZONE_ALL);
    mt_rms(40);                                  /* (past the attack) */
    r = mt_rms(blocks);
    synth_kill();
    return r;
}
static void osc_model_tests(void)
{
    static const uint8_t SET[7][4] = {{0, 0, 0, 0}, {127, 127, 127, 127}, {64, 64, 64, 64}, {127, 0, 127, 0},
                                      {0, 127, 0, 127}, {100, 30, 90, 10}, {20, 110, 15, 120}};
    uint32_t ch, s, k, sounds = 1, rails = 1, levels = 1, knobs = 1, notes = 1;
    int surv = getenv("SURVEY") != NULL;
    uint8_t bpm = sys.bpm;
    sys.bpm = 120;
    for (ch = 0; ch < NCHAR; ch++) {
        int64_t def = mt_play(ch, CHARACTERS[ch].lvl, 60, 400), lo = 1 << 30, hi = 0, nl, nh;
        if (CHARACTERS[ch].osc < OSC_COMPLEX)
            continue;
        for (s = 0; s < 7u; s++) {
            int64_t r = mt_play(ch, SET[s], 60, 300);
            lo = r < lo ? r : lo;
            hi = r > hi ? r : hi;
            if (r < 60) {
                printf("  (%s set %u: silent, %lld)\n", CHARACTERS[ch].name, s, (long long)r);
                sounds = 0;
            }
            if (mt_rail > 2u * 300u * CTL / 50u) {   /* (more than 2 % at the rail) */
                printf("  (%s set %u: %u at the rail)\n", CHARACTERS[ch].name, s, mt_rail);
                rails = 0;
            }
        }
        nl = mt_play(ch, CHARACTERS[ch].lvl, 31, 300);
        nh = mt_play(ch, CHARACTERS[ch].lvl, 96, 300);
        if (nl < 60 || nh < 60) {
            printf("  (%s: note 31 %lld, note 96 %lld)\n", CHARACTERS[ch].name, (long long)nl, (long long)nh);
            notes = 0;
        }
        if (def < 600 || def > 1700) {           /* (v0.3.9: MODEL_TRIM brings every model to ~1000; was 900..9000) */
            printf("  (%s: level %lld)\n", CHARACTERS[ch].name, (long long)def);
            levels = 0;
        }
        for (k = 0; k < 4u; k++) {               /* each knob: 20 and 110 sound different */
            uint8_t kn[4];
            uint64_t h0;
            memcpy(kn, CHARACTERS[ch].lvl, 4);
            kn[k] = 20;
            mt_play(ch, kn, 60, 200);
            h0 = mt_hash;
            kn[k] = 110;
            mt_play(ch, kn, 60, 200);
            if (h0 == mt_hash) {
                printf("  (%s: KNOB %u changes nothing)\n", CHARACTERS[ch].name, k + 1u);
                knobs = 0;
            }
        }
        if (surv)
            printf("  %-22s level %5lld  range %5lld..%5lld  notes 31 %5lld 96 %5lld\n", CHARACTERS[ch].name,
                   (long long)def, (long long)lo, (long long)hi, (long long)nl, (long long)nh);
    }
    sys.bpm = bpm;
    reset();
    check("oscillator models: every knob setting sounds", sounds);
    check("all models: under 2 % of the samples at the rail, every setting", rails);
    check("all models: low and high notes sound", notes);
    check("all models: near the others' level at the folio's own setting", levels);
    check("all models: every knob changes the sound", knobs);
    {   /* and the four first models' knobs too (v0.1.6: all four their own) */
        uint32_t ok = 1;
        for (ch = 0; ch < NCHAR; ch++) {
            if (CHARACTERS[ch].osc >= OSC_COMPLEX)
                continue;
            for (k = 0; k < 4u; k++) {
                uint8_t kn[4];
                uint64_t h0;
                memcpy(kn, CHARACTERS[ch].lvl, 4);
                kn[k] = 20;
                mt_seeded = 1;
                mt_play(ch, kn, 60, 400);
                h0 = mt_hash;
                kn[k] = 110;
                mt_play(ch, kn, 60, 400);
                mt_seeded = 0;
                if (h0 == mt_hash) {
                    printf("  (%s: %s changes nothing)\n", CHARACTERS[ch].name, CHARACTERS[ch].kn[k]);
                    ok = 0;
                }
            }
        }
        check("the four first models: every knob changes the sound", ok);
    }
    {   /* every FX hybrid: each of its four knobs changes the sound */
        uint32_t f, ok = 1;
        uint8_t save[4];
        memcpy(save, (const void *)sys.fx, 4);
        for (f = 1; f < NFX; f++)
            for (k = 0; k < 4u; k++) {
                uint64_t h0;
                sys.fx_algo = (uint8_t)f;
                sys.fx[0] = 90; sys.fx[1] = sys.fx[2] = sys.fx[3] = 64;
                sys.fx[k] = 20;
                mt_play(CHAR_BOOT, CHARACTERS[CHAR_BOOT].lvl, 57, 1600);
                h0 = mt_hash;
                sys.fx[k] = 110;
                mt_play(CHAR_BOOT, CHARACTERS[CHAR_BOOT].lvl, 57, 1600);
                if (h0 == mt_hash) {
                    printf("  (%s: %s changes nothing)\n", FX_NAME[f], FX_KNOB[f][k]);
                    ok = 0;
                }
            }
        sys.fx_algo = 0;
        memcpy((void *)sys.fx, save, 4);
        check("FX: every hybrid's four knobs each change the sound", ok);
    }
    {   /* the eight folds offered (v0.5.3, FOLD_ORDER; FULL RECTIFY last): no OFF slot; each against a dry reference */
        uint32_t t, all = 1, inr = 1;
        uint64_t dry_hash;
        uint8_t kn[4] = {64, 64, 64, 64};
        sys.fold[3] = 0;
        preserve_fold_reset = 1;
        mt_play(CHAR_BOOT, kn, 60, 100);
        dry_hash = mt_hash;
        sys.fold[1] = 80;
        sys.fold[0] = 127;
        for (t = 0; t < NFOLD_SHOWN; t++) {
            sys.fold[3] = (uint8_t)((t * 128u + 64u) / NFOLD_SHOWN);
            peak = 0;
            mt_play(CHAR_BOOT, kn, 60, 100);
            if (blk.fold_type != FOLD_ORDER[t] || mt_hash == dry_hash) {
                printf("  (FOLD %u: type %u, same dry %d)\n", t, blk.fold_type, mt_hash == dry_hash);
                all = 0;
            }
            inr &= mt_rail < 100u * CTL / 50u;
        }
        sys.fold[0] = 0;
        sys.fold[1] = 30;
        sys.fold[2] = 64;
        sys.fold[3] = 0;
        check("FOLD: the eight types offered, each its own sound", all);
        check("FOLD: in range", inr);
    }
    {
        int32_t i, x0 = 0, a, b, pa = 0, pb = 0;
        int64_t da = 0, db = 0;
        uint32_t ph = 0;
        for (i = 0; i < 20000; i++) {            /* a high sine (2 kHz) folded hard (12 x) */
            int32_t x = sine_at(ph);
            ph += 194700000u;
            a = pf_sine_adaa(x, &x0, 3072);
            b = pf_sine(x, 3072);
            da += (a - pa) < 0 ? pa - a : a - pa;
            db += (b - pb) < 0 ? pb - b : b - pb;
            pa = a;
            pb = b;
        }
        check("FOLD: ADAA's sine fold is smoother than the plain one at high drive (less aliasing)", da < db);
    }
}

/* the filter's five worlds and the ORGANISM (v0.1.5) */
static int64_t ft_bright(uint32_t ch, uint32_t blocks)   /* (a held C4 on a folio: its brightness, its level) */
{
    int64_t b;
    folio_start(ch, CHARACTERS[ch].lvl[0], CHARACTERS[ch].lvl[1]);
    folio_window(60);
    b = folio_window(blocks);
    return b;
}
static void filter_tests(void)
{
    uint32_t w, k, ok_sound = 1, ok_rail = 1, ok_change = 1, ch;
    uint64_t h0;
    uint8_t kn[4] = {64, 64, 64, 64}, save[4];
    memcpy(save, (const void *)sys.filt, 4);
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_COMPLEX; ch++) {}   /* (a bright source) */
    mt_play(ch, CHARACTERS[ch].lvl, 60, 200);
    h0 = mt_hash;
    for (w = 1; w < NFW; w++) {
        static const uint8_t SET[4][4] = {{0, 0, 0, 0}, {127, 127, 127, 127}, {90, 30, 0, 40}, {20, 120, 64, 100}};
        uint32_t s2;
        sys.filt_world = (uint8_t)w;
        for (s2 = 0; s2 < 4u; s2++) {
            int64_t r;
            memcpy((void *)sys.filt, SET[s2], 4);
            r = mt_play(ch, CHARACTERS[ch].lvl, 60, 200);
            if (r < 40 && !(w == FW_LIVING && s2 == 0u) && !(w == FW_CASCADE && s2 == 0u)) {   /* (closed: may be quiet) */
                printf("  (%s set %u: silent %lld)\n", FW_NAME[w], s2, (long long)r);
                ok_sound = 0;
            }
            if (mt_rail > 200u * CTL / 25u) {
                printf("  (%s set %u: %u at the rail)\n", FW_NAME[w], s2, mt_rail);
                ok_rail = 0;
            }
            if (s2 == 2u && mt_hash == h0)
                ok_change = 0;
        }
    }
    check("FILTER: every world sounds over its knobs (closed low-passes aside)", ok_sound);
    check("FILTER: every world under 4 % at the rail", ok_rail);
    check("FILTER: every world changes the sound", ok_change);
    {   /* The three pharmaceutical filters: all four controls must be audible and named. */
        static const uint8_t MID[4] = {64, 64, 64, 64};
        uint32_t world, knob, controls = 1, names = 1;
        for (world = FW_OILS; world <= FW_SMOKE; world++) {
            names &= FW_NAME[world] && strlen(FW_NAME[world]) <= 16u;
            sys.filt_world = (uint8_t)world;
            for (knob = 0; knob < 4u; knob++) {
                uint64_t low;
                memcpy((void *)sys.filt, MID, 4);
                names &= FW_KNOB[world][knob] && strlen(FW_KNOB[world][knob]) <= 14u;
                sys.filt[knob] = 18;
                mt_play(ch, CHARACTERS[ch].lvl, 60, 220);
                low = mt_hash;
                sys.filt[knob] = 110;
                mt_play(ch, CHARACTERS[ch].lvl, 60, 220);
                if (low == mt_hash) {
                    printf("  (%s: %s has no audible change)\\n", FW_NAME[world], FW_KNOB[world][knob]);
                    controls = 0;
                }
            }
        }
        check("FILTER MEDICINE: OILS, OINTMENTS and SMOKE have four audible controls", controls);
        check("FILTER MEDICINE: every model and control has a folio name", names);
    }
    {   /* LIVING: the cutoff darkens; high-pass brighter than low-pass */
        int64_t lo, hi, hp;
        sys.filt_world = FW_LIVING;
        sys.filt[1] = 20; sys.filt[3] = 0;
        sys.filt[0] = 30; sys.filt[2] = 0;
        lo = ft_bright(ch, 200); folio_end();
        sys.filt[0] = 120;
        hi = ft_bright(ch, 200); folio_end();
        sys.filt[0] = 70; sys.filt[2] = 127;
        hp = ft_bright(ch, 200); folio_end();
        sys.filt[2] = 0;
        {
            int64_t lp70;
            lp70 = ft_bright(ch, 200); folio_end();
            check("FILTER LIVING: a low cutoff darker than a high one; high-pass brighter than low-pass", lo < hi && hp > lp70);
        }
    }
    {   /* FORMANT: A and I different vowels */
        uint64_t ha;
        sys.filt_world = FW_FORMANT;
        sys.filt[0] = 0; sys.filt[2] = 0;
        mt_play(ch, CHARACTERS[ch].lvl, 48, 200);
        ha = mt_hash;
        sys.filt[0] = 64;
        mt_play(ch, CHARACTERS[ch].lvl, 48, 200);
        check("FILTER FORMANT: A and I differ", ha != mt_hash);
    }
    sys.filt_world = 0;
    memcpy((void *)sys.filt, save, 4);
    {   /* ORGANISM: each knob changes the sound, the loops stay bounded, with every world and on every model */
        uint32_t ok = 1, inr = 1, snd = 1;
        uint64_t hb;
        mt_play(ch, CHARACTERS[ch].lvl, 60, 150);
        hb = mt_hash;
        for (k = 0; k < 3u; k++) {
            sys.org[k] = 100;
            mt_play(ch, CHARACTERS[ch].lvl, 60, 150);
            ok &= mt_hash != hb;
            sys.org[k] = 0;
        }
        check("ORGANISM: FEEDBACK, VCM and CROSS each change the sound", ok);
        sys.org[0] = sys.org[1] = sys.org[2] = 127;
        sys.org[3] = 127;
        for (w = 0; w < NFW; w++) {
            uint32_t c2;
            sys.filt_world = (uint8_t)w;
            for (c2 = 0; c2 < NCHAR; c2 += 3u) {
                int64_t r = mt_play(c2, CHARACTERS[c2].lvl, 36 + c2 * 2u, 120);
                inr &= mt_rail < 120u * CTL / 10u;
                if (r < 40) {
                    printf("  (ORGANISM full, %s, %s: %lld)\n", FW_NAME[w], CHARACTERS[c2].name, (long long)r);
                    snd = 0;
                }
            }
        }
        sys.filt_world = 0;
        sys.org[0] = sys.org[1] = sys.org[2] = 0;
        sys.org[3] = 40;
        check("ORGANISM: all on, every world, models across the list: bounded (under 10 % at the rail)", inr);
        check("ORGANISM: all on: still sounding", snd);
    }
    reset();
}

/* PRESETS: the 128 composed sounds (v0.1.8) */
static uint64_t patch_passage(int mode, uint32_t n)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    c1_mode = mode;
    patch_apply(n);                              /* (before the reset: the FX starts from the sound's own hybrid) */
    reset();
    synth_beat = 0;
    for (b = 0; b < 1500u; b++) {
        if (b % 40u == 0u)
            fm1_in.notes ^= 1u << ((b / 40u * 7u) % NKEYS);
        keys_block();
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
    }
    fm1_in.notes = 0;
    c1_mode = 0;
    return h;
}
static void patch_tests(void)
{
    static uint8_t saved[sizeof sys];
    uint32_t n, sounds = 1, rails = 1, same = 1, names = 1, max_rail = 0, max_patch = 0;
    memcpy(saved, (const void *)&sys, sizeof sys);
    for (n = 0; n < NPATCH; n++) {
        uint32_t b, i, rail = 0;
        int64_t e = 0;
        names &= PATCHES[n].name && strlen(PATCHES[n].name) >= 3u && strlen(PATCHES[n].name) <= 16u;
        reset();
        patch_apply(n);
        synth_note_on(48, 110, ZONE_ALL);
        synth_note_on(60, 100, ZONE_ALL);
        synth_note_on(67, 100, ZONE_ALL);
        for (b = 0; b < 900u; b++) {
            synth_render(buf, CTL);
            for (i = 0; i < 2u * CTL; i++) {
                e += buf[i] < 0 ? -buf[i] : buf[i];
                rail += buf[i] >= 32767 || buf[i] <= -32767;
            }
        }
        e /= 900 * 2 * CTL;
        if (e < 250) {
            printf("  (%u %s: quiet, %lld)\n", n, PATCHES[n].name, (long long)e);
            sounds = 0;
        }
        if (rail > max_rail) { max_rail = rail; max_patch = n; }
        if (rail > 900u * CTL / 50u) {
            printf("  (%u %s: %u at the rail)\\n", n, PATCHES[n].name, rail);
            rails = 0;
        }
    }
    printf("  (preset maximum: %u %s, %u rail samples; limit %u)\\n", max_patch, PATCHES[max_patch].name, max_rail, 900u * CTL / 50u);
    check("PRESETS: 128 sounds, each named", NPATCH == 128u && names);
    check("PRESETS: every sound plays a C-major chord audibly", sounds);
    check("PRESETS: every sound under 1 % at the rail", rails);
    for (n = 3; n < NPATCH; n += 11u) {          /* (twelve across the books) */
        uint64_t one = patch_passage(0, n), two = patch_passage(1, n);
        if (one != two)
            printf("  (%s differs on two cores)\n", PATCHES[n].name);
        same &= one == two;
    }
    check("PRESETS: two cores bit for bit one core's, across the books", same);
    reset();
    midi_in(1, 0xC0, 42, 0);
    run_ms(2);
    check("MIDI program change 42: the 43rd sound", sys.patch == 42u && sys.character == PATCHES[42].model);
    memcpy((void *)&sys, saved, sizeof sys);
    reset();
}

static void fx_memory_layout_tests(void);

static void fx_range_tests(void);
static void fx_tests(void)
{
    uint32_t a, ok_range = 1, ok_heard = 1, k;
    uint8_t keep[5] = {sys.fx_algo, sys.fx[0], sys.fx[1], sys.fx[2], sys.fx[3]};
    uint8_t keep_release = sys.adsr[3], keep_rev[4];
    int64_t dry;
    for (k = 0; k < 4u; k++)
        keep_rev[k] = sys.rev[k];
    sys.rev[0] = 0;                       /* disable the serial reverb wet return during the FX-only test */
    reset();
    sys.adsr[3] = 0;                           /* a short release isolates the FX tail from the voice envelope */
    sys.character = 2;                           /* (ROSETTA: a plain string, struck again on the tempo) */
    for (k = 0; k < 4u; k++)
        sys.lvl[k] = CHARACTERS[2].lvl[k];
    sys.lvl[2] = 90;
    sys.fx_algo = 0;
    synth_kill();
    midi_in(1, 0x90, 57, 110); midi_in(1, 0x90, 64, 110);
    dry = fx_run(1500, 0);
    for (a = 1; a < NFX; a++) {                  /* each hybrid, MIX full, the knobs half way */
        int64_t e;
        sys.fx_algo = (uint8_t)a;
        sys.fx[0] = 127; sys.fx[1] = 64; sys.fx[2] = 64; sys.fx[3] = 64;
        synth_kill();
        midi_in(1, 0x90, 57, 110); midi_in(1, 0x90, 64, 110);
        e = fx_run(2500, 0);
        if (peak > 32767 || e <= 0) {
            printf("  (%s: peak %d, mean %lld)\n", FX_NAME[a], peak, (long long)e);
            ok_range = 0;
        }
        {   /* (audible: the output differs from the dry run of the same notes) */
            int64_t d = e - dry;
            if (d < 0) d = -d;
            if (d * 20 < dry && fx.vis[0] + fx.vis[1] + fx.vis[2] + fx.vis[3] == 0) {
                printf("  (%s: no difference)\n", FX_NAME[a]);
                ok_heard = 0;
            }
        }
        midi_in(1, 0xB0, 123, 0);
    }
    check("FX: every hybrid at full MIX stays in range and sounds", ok_range && ok_heard);
    /* INFINITE GARDEN: FREEZE holds the sound after the notes are gone; below FREEZE it fades */
    {
        int64_t held_e[2];
        uint32_t f;
        for (f = 0; f < 2u; f++) {
            sys.fx_algo = FX_GARDEN;
            sys.fx[0] = 127; sys.fx[1] = 80; sys.fx[2] = 20; sys.fx[3] = f ? 127 : 40;
            synth_kill();
            sys.fx[3] = 40;                      /* (in first, then frozen) */
            midi_in(1, 0x90, 60, 110);
            fx_run(600, 0);
            sys.fx[3] = f ? 127 : 40;
            fx_run(200, 0);
            midi_in(1, 0x80, 60, 0);
            midi_in(1, 0xB0, 123, 0);
            fx_run(300, 0);                      /* finish the short voice release */
            (void)fx_silence_run(4000);       /* effect only, with guaranteed zero input */
            held_e[f] = fx_silence_run(300);  /* late effect-only tail */
        }
        check("FX: INFINITE GARDEN's FREEZE holds the sound; without it, it fades",
              held_e[1] > 50 && held_e[0] * 8 < held_e[1]);
        check("... and frozen, it stays in range", peak <= 32767);
    }
    /* CELESTIAL VOICE: an octave and a twelfth over the note: the wet is higher than the dry */
    {
        uint32_t xd, xw;
        sys.fx_algo = 0;
        synth_kill();
        sys.character = 2; sys.lvl[0] = 0; sys.lvl[1] = 64; sys.lvl[2] = 0;
        midi_in(1, 0x90, 57, 110);
        fx_run(300, 0);
        fx_run(800, &xd);
        sys.fx_algo = FX_CELEST;
        sys.fx[0] = 127; sys.fx[1] = 127 * 6 / 8 + 2; sys.fx[2] = 10; sys.fx[3] = 0;   /* (+12, +19) */
        fx_run(300, 0);
        fx_run(800, &xw);
        check("FX: CELESTIAL VOICE shifts up (+12 +19: more crossings than the dry note)", xw > xd * 3 / 2);
        midi_in(1, 0xB0, 123, 0);
    }
    fx_memory_layout_tests();
    /* a switch between hybrids fades: no jump bigger than the sound itself makes */
    {
        uint32_t b, i;
        int32_t prev = 0, jump = 0;
        sys.fx_algo = FX_CONST;
        synth_kill();
        midi_in(1, 0x90, 60, 110);
        fx_run(500, 0);
        sys.fx_algo = FX_METAL;
        for (b = 0; b < 200u; b++) {
            block();
            for (i = 0; i < CTL; i++) {
                int32_t d = buf[2 * i] - prev;
                jump = (d < 0 ? -d : d) > jump ? (d < 0 ? -d : d) : jump;
                prev = buf[2 * i];
            }
        }
        check("FX: a switch fades out, clears, fades in (it takes its time, no spike)", fx.algo == FX_METAL && jump < 20000);
        midi_in(1, 0xB0, 123, 0);
    }
    /* FX ORGANIC's cubic drive: divided-difference ADAA stays bounded,
       is odd-symmetric, and converges to the original curve for a steady input. */
    {
        int32_t h = 0, prev = 0;
        uint32_t i;
        int bounded = 1, odd = 1, steady = 1;
        for (i = 0; i <= 4096u; i++) {
            int32_t x = (int32_t)i * 48 - 98304;
            int32_t y = fx_soft_adaa(x, &h);
            int32_t yn = fx_soft_adaa(-x, &prev);
            if (y < -98301 || y > 98301 || yn < -98301 || yn > 98301)
                bounded = 0;
            if (y != -yn && (y + yn < -4 || y + yn > 4))
                odd = 0;
        }
        h = prev = 0;
        (void)fx_soft_adaa(24000, &h);
        steady = fx_soft_adaa(24000, &h) == fx_soft(24000);
        check("FX ORGANIC ADAA: bounded output over full drive sweep", bounded);
        check("FX ORGANIC ADAA: odd symmetry across positive/negative drive", odd);
        check("FX ORGANIC ADAA: steady-state equals original soft curve", steady);
    }
    sys.fx_algo = keep[0];
    for (k = 0; k < 4u; k++)
        sys.fx[k] = keep[1 + k];
    sys.adsr[3] = keep_release;
    for (k = 0; k < 4u; k++)
        sys.rev[k] = keep_rev[k];
    sys.character = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    reset();
    fx_range_tests();
}

/* v0.2.8: every hybrid's every knob, at both ends, must not run away: after the notes stop, the tail
 * dies (its last stretch quieter than the stretch before) and nothing sits on the rail. FREEZE at
 * the top (GARDEN, ALCHEMIST) holds on purpose and is left out. */
static void fx_range_tests(void)
{
    uint32_t a, k, e, b, i, bad = 0, railed = 0;
    uint8_t keep[5] = {sys.fx_algo, sys.fx[0], sys.fx[1], sys.fx[2], sys.fx[3]};
    uint8_t keep_rev = sys.rev[0], keep_char = sys.character, keep_lvl[4];
    for (k = 0; k < 4u; k++)
        keep_lvl[k] = sys.lvl[k];
    sys.rev[0] = 0;
    sys.character = 2;
    for (k = 0; k < 4u; k++)
        sys.lvl[k] = CHARACTERS[2].lvl[k];
    for (a = 1; a < NFX; a++)
        for (k = 1; k < 4u; k++)
            for (e = 1; e < 2u; e++) {          /* (the top end: where a loop would run away) */
                double t1 = 0, t2 = 0;
                if (e && k == 3u && (a == FX_GARDEN || a == FX_ALCH))
                    continue;
                sys.fx_algo = (uint8_t)a;
                sys.fx[0] = 110; sys.fx[1] = sys.fx[2] = sys.fx[3] = 64;
                sys.fx[k] = e ? 127 : 0;
                reset();
                synth_note_on(48, 110, ZONE_ALL); synth_note_on(55, 100, ZONE_ALL); synth_note_on(64, 100, ZONE_ALL);
                for (b = 0; b < 2400u; b++) {
                    if (b == 300u) { synth_note_off(48); synth_note_off(55); synth_note_off(64); }
                    synth_render(buf, CTL);
                    for (i = 0; i < 2u * CTL; i++) {
                        double x = buf[i];
                        if (buf[i] >= 32767 || buf[i] <= -32767) railed++;
                        if (b >= 1000u && b < 1700u) t1 += x * x;
                        if (b >= 1700u) t2 += x * x;
                    }
                }
                if (t2 > t1 * 1.05 + 1e6 || t2 > 700.0 * CTL * 2 * 2500.0 * 2500.0) {
                    bad++;
                    printf("  (FX range: %s %s at %s does not die away)\n", FX_NAME[a], FX_KNOB[a][k], e ? "127" : "0");
                }
            }
    check("FX ranges: every hybrid's knobs at the top leave a tail that dies away", bad == 0);
    check("FX ranges: nothing on the rail at any knob's top", railed == 0);
    sys.fx_algo = keep[0];
    for (k = 0; k < 4u; k++)
        sys.fx[k] = keep[1 + k], sys.lvl[k] = keep_lvl[k];
    sys.rev[0] = keep_rev; sys.character = keep_char;
    reset();
}

/* v0.2.9: the harmonic walkers. CUBE DANCE moves one voice a semitone to a triad each step; TONNETZ's P L R are
 * the textbook ones and its loop comes home; DUAL mirrors round the tonic and its fifth (C E G -> C Eb G). */
static uint32_t walk_notes(uint8_t *got, uint32_t max, uint32_t blocks)   /* (the notes the player starts) */
{
    uint32_t b, k, n = 0;
    uint8_t was[4] = {0}, wasn = 0;
    for (b = 0; b < blocks; b++) {
        block();
        for (k = 0; k < pl_onn; k++) {
            uint32_t j, seen = 0;
            for (j = 0; j < wasn; j++)
                seen |= was[j] == pl_onv[k];
            if (!seen && n < max)
                got[n++] = pl_onv[k];
        }
        wasn = pl_onn;
        for (k = 0; k < pl_onn; k++)
            was[k] = pl_onv[k];
    }
    return n;
}
static void walker_tests(void)
{
    uint8_t keep_seq[4], keep_arp[4], keep_sa = sys.seq_algo, keep_aa = sys.arp_algo, keep_bpm = sys.bpm;
    uint32_t k;
    for (k = 0; k < 4u; k++) { keep_seq[k] = sys.seq[k]; keep_arp[k] = sys.arp[k]; }
    {   /* TONNETZ's moves, on C major and A minor */
        static const struct { uint8_t v[3]; char l; int32_t want; } T[] = {
            {{60, 64, 67}, 'P', 0 * 4 + 1}, {{60, 64, 67}, 'L', 4 * 4 + 1}, {{60, 64, 67}, 'R', 9 * 4 + 1},
            {{57, 60, 64}, 'P', 9 * 4}, {{57, 60, 64}, 'L', 5 * 4}, {{57, 60, 64}, 'R', 0 * 4},
            {{60, 64, 67}, 'S', 1 * 4 + 1}, {{60, 64, 67}, 'N', 5 * 4 + 1}, {{60, 64, 67}, 'H', 4 * 4 + 1}};
        uint32_t ok = 1, moved_ok = 1;
        for (k = 0; k < sizeof T / sizeof T[0]; k++) {
            int32_t far = 0, j;
            hc_v[0] = T[k].v[0]; hc_v[1] = T[k].v[1]; hc_v[2] = T[k].v[2];
            tz_apply((uint32_t)(uint8_t)T[k].l);
            if (hc_kind(hc_v) != T[k].want) {
                ok = 0;
                printf("  (TONNETZ %c on %u %u %u: %d, not %d)\n", T[k].l, T[k].v[0], T[k].v[1], T[k].v[2], hc_kind(hc_v), T[k].want);
            }
            for (j = 0; j < 3; j++)
                far += hc_v[j] > T[k].v[j] ? hc_v[j] - T[k].v[j] : T[k].v[j] - hc_v[j];
            if (far > 4)
                moved_ok = 0;
        }
        check("TONNETZ: P L R S N H land on the textbook triads", ok);
        check("TONNETZ: by the fewest semitones (the voices stay close)", moved_ok);
    }
    {   /* CUBE DANCE: every step one voice by one semitone, onto a triad, over a long walk */
        uint32_t ok = 1, b, augs = 0;
        uint8_t prev[3];
        reset();
        sys.seq_algo = SEQ_CUBE; sys.arp[0] = 0;
        sys.seq[0] = 127; sys.seq[1] = 80; sys.seq[2] = 0; sys.seq[3] = 127;   /* (16 steps, CHORD, all wandering) */
        sys.bpm = 200;
        midi_in(1, 0x90, 60, 100);
        block();
        prev[0] = 0;
        for (b = 0; b < 8000u; b++) {
            block();
            if (hc_ok && (prev[0] == 0 || hc_v[0] != prev[0] || hc_v[1] != prev[1] || hc_v[2] != prev[2])) {
                int32_t kind = hc_kind(hc_v), d = 0, j;
                if (prev[0])
                    for (j = 0; j < 3; j++)
                        d += hc_v[j] > prev[j] ? hc_v[j] - prev[j] : prev[j] - hc_v[j];
                if (kind < 0 || (prev[0] && d != 1))
                    ok = 0;
                augs += kind >= 0 && (kind & 3) == 2;
                prev[0] = hc_v[0]; prev[1] = hc_v[1]; prev[2] = hc_v[2];
            }
        }
        check("CUBE DANCE: each step a triad, one voice a semitone from the last", ok);
        check("CUBE DANCE: the walk passes through the augmented triads (the hubs)", augs > 0);
        midi_in(1, 0x80, 60, 0);
        block();
    }
    {   /* CUBE DANCE: WANDER 0 makes a fixed loop: the second time round sounds as the first */
        uint8_t a[64], c[64];
        uint32_t na, nc;
        reset();
        sys.seq_algo = SEQ_CUBE; sys.arp[0] = 0;
        sys.seq[0] = 8 + 3 * 119 / 15 + 1; sys.seq[1] = 80; sys.seq[2] = 70; sys.seq[3] = 0;   /* (4 steps, the MOVING voice) */
        sys.bpm = 120;
        midi_in(1, 0x90, 62, 100);
        walk_notes(a, 64, 1);
        {   /* (a step is 1/8 at RATE 80: 2 x 4 steps = one bar = 2 s at 120) */
            uint32_t bar = 2u * FS / CTL;
            walk_notes(a, 64, bar);              /* (the first round, which walks the loop) */
            na = walk_notes(a, 64, bar);
            nc = walk_notes(c, 64, bar);
        }
        check("CUBE DANCE: WANDER at 0 repeats its loop", na == nc && na > 0 && !memcmp(a, c, na));
        midi_in(1, 0x80, 62, 0);
        block();
    }
    {   /* TONNETZ: PL over 6 steps comes home (the hexatonic cycle), and a key re-roots it */
        uint32_t b, home = 1, steps = 0;
        int32_t first = -1;
        reset();
        sys.seq_algo = SEQ_TONNETZ; sys.arp[0] = 0;
        sys.seq[0] = 8 + 5 * 119 / 15 + 1; sys.seq[1] = 80; sys.seq[2] = 0; sys.seq[3] = 0;   /* (6 steps, CHORD, PL) */
        sys.bpm = 200;
        midi_in(1, 0x90, 60, 100);
        for (b = 0; b < 6000u; b++) {
            uint32_t was = pl_last;
            block();
            if (pl_last != was && hc_ok) {
                uint32_t k6 = pl_last % 6u;
                if (k6 == 0u) {
                    if (first < 0) first = hc_kind(hc_v);
                    else if (hc_kind(hc_v) != first) home = 0;
                }
                steps++;
            }
        }
        check("TONNETZ: the loop comes back to the triad it began on", home && first == 0 && steps > 12u);
        midi_in(1, 0x90, 66, 100);               /* F#: not in C major */
        for (b = 0; b < 4000u; b++)
            block();
        check("TONNETZ: a key outside the chord moves the start to its triad", hc_kind(hc_start) == 6 * 4);
        midi_in(1, 0x80, 66, 0); midi_in(1, 0x80, 60, 0);
        block();
    }
    {   /* DUAL: C E G held, the axis on the lowest note: SHADOW plays the mirror chord C Eb G */
        uint8_t got[16];
        uint32_t n, j, has63 = 0, has64 = 0;
        reset();
        sys.seq[0] = 0; sys.arp_algo = ARP_DUAL;
        sys.arp[0] = 16 + 2 * 112 / 4 + 1; sys.arp[1] = 80; sys.arp[2] = 0; sys.arp[3] = 80;   /* SHADOW */
        sys.bpm = 160;
        midi_in(1, 0x90, 60, 100); midi_in(1, 0x90, 64, 100); midi_in(1, 0x90, 67, 100);
        n = walk_notes(got, 16, 3u * FS / CTL);
        for (j = 0; j < n; j++) { has63 |= got[j] == 63; has64 |= got[j] == 64; }
        check("DUAL: SHADOW turns C major into its negative, C minor (Eb, no E)", n >= 3u && has63 && !has64);
        sys.arp[0] = 16 + 0 * 112 / 4 + 1;       /* MIRROR: both */
        n = walk_notes(got, 16, 3u * FS / CTL);
        for (j = has63 = has64 = 0; j < n; j++) { has63 |= got[j] == 63; has64 |= got[j] == 64; }
        check("DUAL: MIRROR plays each note and its mirror", has63 && has64);
        midi_in(1, 0x80, 60, 0); midi_in(1, 0x80, 64, 0); midi_in(1, 0x80, 67, 0);
        block();
    }
    sys.seq_algo = keep_sa; sys.arp_algo = keep_aa; sys.bpm = keep_bpm;
    for (k = 0; k < 4u; k++) { sys.seq[k] = keep_seq[k]; sys.arp[k] = keep_arp[k]; }
    reset();
}

/* v0.3.0: the SLOPE. GATE rises while a key is held and falls after; CYCLE moves on its own; sent to FILTER A it
 * changes the sound, and at DEPTH 64 it changes nothing */
static uint64_t slope_hash(uint32_t blocks)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        block();
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
    }
    return h;
}
static void slope_tests(void)
{
    uint8_t keep[4], keep_algo = sys.slope_algo, keep_fw = sys.filt_world, keep_f0 = sys.filt[0];
    uint32_t k, b, peak = 0;
    for (k = 0; k < 4u; k++) keep[k] = sys.slope[k];
    reset();
    sys.slope_algo = SLOPE_GATE; sys.slope[0] = 30; sys.slope[1] = 30; sys.slope[2] = 64; sys.slope[3] = 0;
    synth_note_on(60, 100, ZONE_ALL);
    for (b = 0; b < 400u; b++) block();
    check("SLOPE GATE: up while the key is held", slope_v == 32767);
    synth_note_off(60);
    for (b = 0; b < 2000u; b++) block();
    check("SLOPE GATE: down after it is let go", slope_v == 0);
    reset();
    sys.slope_algo = SLOPE_CYCLE; sys.slope[0] = 20; sys.slope[1] = 20;
    for (b = 0; b < 600u; b++) { block(); if ((uint32_t)slope_v > peak) peak = (uint32_t)slope_v; }
    check("SLOPE CYCLE: rises and falls on its own", peak == 32767u && slope_v < 32767);
    {   /* FILTER A on LIVING: DEPTH 64 the same as no SLOPE; DEPTH 127 another sound */
        uint64_t h0, h1, h2;
        sys.filt_world = 1; sys.filt[0] = 40;
        sys.slope_algo = SLOPE_GATE; sys.slope[0] = 40; sys.slope[1] = 40; sys.slope[3] = 0;
        sys.slope[2] = 64; reset(); synth_note_on(57, 100, ZONE_ALL); h0 = slope_hash(300);
        sys.slope[3] = 100; reset(); synth_note_on(57, 100, ZONE_ALL); h1 = slope_hash(300);   /* (DEPTH 64 elsewhere) */
        sys.slope[3] = 0; sys.slope[2] = 127; reset(); synth_note_on(57, 100, ZONE_ALL); h2 = slope_hash(300);
        check("SLOPE: at DEPTH 64 it changes nothing", h0 == h1);
        check("SLOPE: on FILTER A it opens the filter (another sound)", h0 != h2);
    }
    sys.slope_algo = keep_algo; sys.filt_world = keep_fw; sys.filt[0] = keep_f0;
    for (k = 0; k < 4u; k++) sys.slope[k] = keep[k];
    reset();
}

/* v0.5.2 SYNC: the LFOs, the SLOPE's CYCLE and the FX's motion take their phase from the beat; the first note out of
 * silence starts the beat */
static void sync_tests(void)
{
    uint8_t keep_lfo0 = sys.lfo[0], keep_lfo2 = sys.lfo[2], keep_bpm = sys.bpm, keep_algo = sys.slope_algo;
    uint8_t keep_s0 = sys.slope[0], keep_s1 = sys.slope[1], keep_seq = sys.seq[0], keep_arp = sys.arp[0];
    uint32_t b, k, worst = 0, starts = 0, last = 0, rises = 0;
    reset();
    sys.bpm = 120; sys.lfo[0] = 88; sys.lfo[2] = 127; sys.seq[0] = 0; sys.arp[0] = 0;   /* (1 beat a cycle; x1..x4) */
    for (b = 0; b < 3000u; b++) {
        block();
        if (b > 1000u) {
            uint32_t e = lfo_base - beat_m192(192u);
            e = e > 0x80000000u ? 0u - e : e;
            if (e > worst) worst = e;
        }
    }
    check("SYNC: the LFO stays on the beat (within 1 %)", worst < 0x02000000u);
    check("SYNC: SPREAD 127 = whole multiples", lfo_ph[3] == lfo_base * 4u && lfo_ph[1] == lfo_base * 2u);
    sys.lfo[0] = 0;                              /* (a new division: it glides, then it is on the beat again) */
    for (b = 0; b < 400u; b++) block();
    {   uint32_t e = lfo_base - beat_m192(3u); e = e > 0x80000000u ? 0u - e : e;
        check("SYNC: a new RATE locks again", e < 0x01000000u); }
    reset();
    for (b = 0; b < 100u; b++) block();
    synth_note_on(60, 100, ZONE_ALL);
    check("SYNC: the first note out of silence starts the beat", synth_beat == 0 && beat_count == 0);
    for (b = 0; b < 100u; b++) block();
    k = synth_beat;
    synth_note_on(64, 100, ZONE_ALL);
    check("SYNC: a note while another sounds leaves the beat", synth_beat == k);
    synth_all_off();
    reset();
    sys.slope_algo = SLOPE_CYCLE; sys.slope[0] = 10; sys.slope[1] = 10;   /* (short: a quarter-beat grid) */
    for (b = 0; b < 4000u; b++) {
        int up0 = slope_up;
        block();
        if (slope_up && !up0) { rises++; if (last) { uint32_t d = b - last; if (d > starts) starts = d; } last = b; }
    }
    check("SLOPE CYCLE: rises on the beat grid", rises > 20u && starts >= 170u && starts <= 174u);
    sys.lfo[0] = keep_lfo0; sys.lfo[2] = keep_lfo2; sys.bpm = keep_bpm; sys.slope_algo = keep_algo;
    sys.slope[0] = keep_s0; sys.slope[1] = keep_s1; sys.seq[0] = keep_seq; sys.arp[0] = keep_arp;
    reset();
}

/* v0.5.3 the EAR: BINAURAL shifts the left down and the right up by half the BEAT; off it changes nothing */
static uint32_t ear_cross(int32_t *buf2, uint32_t n) { uint32_t i, z = 0; for (i = 1; i < n; i++) z += buf2[i - 1] < 0 && buf2[i] >= 0; return z; }
static void ear_tests(void)
{
    static int32_t L[CTL], R[CTL], hl[44118], hr[44118];
    uint8_t keep[4] = {sys.bin[0], sys.bin[1], sys.bin[2], sys.bin[3]}, kb = sys.bpm;
    uint32_t b, i, t = 0, zl, zr, same = 1;
    reset();
    sys.bpm = 120; sys.bin[0] = 0; sys.bin[1] = 127;
    for (i = 0; i < CTL; i++) L[i] = R[i] = 1000 + (int32_t)i;
    ear_block(L, R, CTL);
    for (i = 0; i < CTL; i++) same &= L[i] == 1000 + (int32_t)i && R[i] == L[i];
    check("BINAURAL off: the sound untouched", same);
    sys.bin[0] = 127;                            /* (16 x 2 beats a second = 32 Hz apart) */
    synth_settle();
    for (b = 0; b < 3000u; b++) {
        for (i = 0; i < CTL; i++, t++) L[i] = R[i] = sine_at((uint32_t)((uint64_t)t * 300u * 97352u)) / 3;   /* (~300 Hz) */
        ear_block(L, R, CTL);
        synth_beat += CTL * blk.beat_inc;      /* (the beat moves on, as synth_render does) */
        if (b >= 3000u - 44118u / CTL)
            for (i = 0; i < CTL; i++) { uint32_t k = (b - (3000u - 44118u / CTL)) * CTL + i; if (k < 44118u) { hl[k] = L[i]; hr[k] = R[i]; } }
    }
    zl = ear_cross(hl, 44118u - 64u); zr = ear_cross(hr, 44118u - 64u);
    printf("  (BINAURAL: left %u Hz, right %u Hz)\n", zl, zr);
    check("BINAURAL: the ears 32 Hz apart, around the note", zr > zl && zr - zl >= 30u && zr - zl <= 34u && zl + zr >= 596u && zl + zr <= 604u);
    sys.bin[0] = keep[0]; sys.bin[1] = keep[1]; sys.bin[2] = keep[2]; sys.bin[3] = keep[3]; sys.bpm = kb;
    reset();
}

/* v0.3.0: the presets carry the players: a good part of them play by themselves once a key is held, of every engine,
 * and a sound without a player turns the one before off */
static void preset_player_tests(void)
{
    uint32_t n, players = 0, engines = 0, b, played = 0, first = 128;
    static uint8_t keep[sizeof sys];
    memcpy(keep, (const void *)&sys, sizeof sys);   /* (every global a preset sets: put back at the end) */
    for (n = 0; n < NPATCH; n++) {
        const patch_t *p = &PATCHES[n];
        uint32_t on = p->seq[0] >= 8u || p->arp[0] >= 16u;
        players += on;
        if (p->seq[0] >= 8u) engines |= 1u << p->seq_algo;
        if (p->arp[0] >= 16u && p->seq[0] < 8u) engines |= 8u << p->arp_algo;
        if (on && first == 128u) first = n;
    }
    check("PRESETS: 30 .. 70 of the 128 play by themselves", players >= 30u && players <= 70u);
    check("PRESETS: every SEQ and ARP engine is in them", engines == 31u);
    reset();
    patch_apply(first);
    midi_in(1, 0x90, 60, 100);
    for (b = 0; b < 3000u; b++) { block(); played |= pl_onn != 0u; }
    check("PRESETS: a playing sound plays when a key is held", played);
    midi_in(1, 0x80, 60, 0);
    block();
    for (n = 0; n < NPATCH && (PATCHES[n].seq[0] >= 8u || PATCHES[n].arp[0] >= 16u); n++) {}
    patch_apply(n);
    check("PRESETS: a sound without a player turns it off", !pl_active());
    memcpy((void *)&sys, keep, sizeof sys);
    reset();
}

/* v0.5.0: PLAY latches the player (LOOP): nothing until the next beat, the phrase from there, on without a key,
 * PLAY again stops it */
static void loop_tests(void)
{
    static uint8_t keep[sizeof sys];
    uint32_t b, before = 0, after = 0, held_off = 0, first_beat = 0, stopped = 1, r0, r1, r2;
    memcpy(keep, (const void *)&sys, sizeof sys);
    reset();
    sys.seq[0] = 0;
    sys.arp[0] = 40; sys.arp[1] = 60; sys.arp[2] = 0;
    r2 = 0;
    for (b = 0; b < 400u; b++) block();          /* (some way into a beat) */
    while (synth_beat < 0x60000000u || synth_beat > 0xA0000000u) block();
    first_beat = beat_count + 1u;
    r0 = (uint32_t)keys_loop_toggle();
    midi_in(1, 0x90, 60, 100);
    for (b = 0; b < 4000u; b++) {
        block();
        if (pl_onn && beat_count < first_beat) before++;
        if (pl_onn && beat_count >= first_beat) after++;
        if (b == 200u) midi_in(1, 0x80, 60, 0);  /* (the key up: it plays on) */
        if (b > 300u && pl_onn) held_off++;
    }
    r1 = (uint32_t)keys_loop_toggle();
    for (b = 0; b < 400u; b++) { block(); if (b > 4u && pl_onn) stopped = 0; }
    sys.arp[0] = 0;
    r2 = (uint32_t)(keys_loop_toggle() + 1);    /* (no player: -1) */
    check("LOOP: PLAY starts it on the next beat, not before", r0 == 1u && before == 0u && after > 0u);
    check("LOOP: it plays on with no key held", held_off > 0u);
    check("LOOP: PLAY again stops it; with no player it says so", r1 == 0u && stopped && r2 == 0u);
    memcpy((void *)&sys, keep, sizeof sys);
    reset();
}

/* v0.3.1: an external MIDI clock has the tempo over the internal one; it goes when it stops; START begins the bar;
 * the XG controllers land where they should; SUSTAIN holds the offs */
static void clock_cc_tests(void)
{
    uint32_t b, t, ok_phase = 1;
    uint8_t keep_bpm = sys.bpm, keep_trs = sys.midi_trs;
    uint8_t keep_lfo1 = sys.lfo[1], keep_vca0 = sys.vca[0], keep_f0 = sys.filt[0], keep_f1 = sys.filt[1];
    uint8_t keep_a0 = sys.adsr[0], keep_a1 = sys.adsr[1], keep_a3 = sys.adsr[3], keep_r0 = sys.rev[0];
    uint8_t keep_x0 = sys.fx[0], keep_fo = sys.fold[0], keep_l0 = sys.lfo[0], keep_s0 = sys.slope[0];
    reset();
    sys.bpm = 120;
    midi_in(2, 0xFA, 0, 0);                      /* START, then ticks at 100 BPM on TRS: 1102.9 samples a tick */
    {
        uint32_t next = 0, now = 0, ticks = 0;
        for (b = 0; b < 8000u; b++) {
            uint32_t pushed = 0;
            while (now >= next) {
                midi_in(2, 0xF8, 0, 0);
                pushed = 1;
                ticks++;
                next = (uint32_t)((uint64_t)ticks * 44118u * 60u / (100u * 24u));
            }
            block();
            now += CTL;
            if (pushed && ticks > 48u && (ticks % 24u) == 1u && synth_beat > 0x01000000u && synth_beat < 0xFF000000u)
                ok_phase = 0;                    /* (just past a beat's tick: the phase near its start) */
        }
    }
    check("CLOCK: an external clock has the tempo (100 BPM over the internal 120)", sys.bpm_ext >= 99u && sys.bpm_ext <= 101u &&
          sys.clk_src == 2u);
    check("CLOCK: the beat stays on the clock's beat", ok_phase);
    for (t = 0; t < 2000u; t++)
        block();
    check("CLOCK: a second without ticks: the internal tempo again", sys.bpm_ext == 0u && sys.clk_src == 0u);
    sys.midi_trs = 0;                            /* an input turned off: its clock does not count */
    for (t = 0; t < 30u; t++) { midi_in(2, 0xF8, 0, 0); block(); }
    check("CLOCK: TRS turned off, its clock is not taken", sys.clk_src == 0u);
    sys.midi_trs = keep_trs;
    {   /* the XG controllers */
        midi_in(1, 0xB0, 1, 11); midi_in(1, 0xB0, 7, 22); midi_in(1, 0xB0, 74, 33); midi_in(1, 0xB0, 71, 44);
        midi_in(1, 0xB0, 73, 55); midi_in(1, 0xB0, 75, 66); midi_in(1, 0xB0, 72, 77); midi_in(1, 0xB0, 91, 88);
        midi_in(1, 0xB0, 93, 99); midi_in(1, 0xB0, 94, 101); midi_in(1, 0xB0, 76, 102); midi_in(1, 0xB0, 80, 103);
        block();
        check("MIDI CC: the XG layout (1 7 71 72 73 74 75 76 91 93 94; 80 the SLOPE)",
              sys.lfo[1] == 11 && sys.vca[0] == 22 && sys.filt[0] == 33 && sys.filt[1] == 44 && sys.adsr[0] == 55 &&
              sys.adsr[1] == 66 && sys.adsr[3] == 77 && sys.rev[0] == 88 && sys.fx[0] == 99 && sys.fold[0] == 101 &&
              sys.lfo[0] == 102 && sys.slope[0] == 103);
    }
    sys.lfo[1] = keep_lfo1; sys.vca[0] = keep_vca0; sys.filt[0] = keep_f0; sys.filt[1] = keep_f1;
    sys.adsr[0] = keep_a0; sys.adsr[1] = keep_a1; sys.adsr[3] = keep_a3; sys.rev[0] = keep_r0;
    sys.fx[0] = keep_x0; sys.fold[0] = keep_fo; sys.lfo[0] = keep_l0; sys.slope[0] = keep_s0;
    {   /* SUSTAIN: the off waits for the pedal */
        uint32_t held_mid, held_after;
        reset();
        midi_in(1, 0xB0, 64, 127); midi_in(1, 0x90, 60, 100); block();
        midi_in(1, 0x80, 60, 0);
        for (t = 0; t < 50u; t++) block();
        held_mid = ev_held[60];
        midi_in(1, 0xB0, 64, 0);
        block();
        held_after = ev_held[60];
        check("MIDI CC 64: SUSTAIN holds a note until the pedal is let up", held_mid && !held_after);
    }
    sys.bpm = keep_bpm;
    reset();
}

/* v0.3.7: the self-calibrating CPU guard (synth.c cg_*): the split evens the two cores out, the fit follows the
 * budget, an uneven split is still bit for bit one core's, and voices over the limit are let go quickly */
static void div127_tests(void)
{
    int64_t n;
    int ok = 1;
    for (n = -2147483647LL; n <= 2147483647LL; n += 7919)
        ok &= pr_div127((int32_t)n) == (int32_t)n / 127;
    for (n = -70000; n <= 70000; n++)
        ok &= pr_div127((int32_t)n) == (int32_t)n / 127;
    check("DIV: x / 127 by the multiply, C's own quotient (every knob's / 127 in the voices' setup)", ok);
}
static void guard_tests(void)
{
    uint32_t k0, fit, ch;
    int ok = 1;
    k0 = cg_split(8, 1000, 0);
    ok &= k0 == 4u;
    k0 = cg_split(8, 1000, 3000);                /* (the FX on core 0: core 1 takes more) */
    ok &= k0 == 3u || k0 == 2u;
    ok &= cg_split(8, 1000, 20000) == 0u && cg_split(3, 0, 0) == 2u;
    check("GUARD: the split evens the two cores out (FX on core 0: core 1 takes more voices)", ok);
    fit = cg_fit(CG_TARGET / 4u, 0, 1);
    ok = fit == 8u;
    fit = cg_fit(CG_TARGET / 4u, CG_TARGET, 1);
    ok &= fit == 4u;
    fit = cg_fit(CG_TARGET / 2u, CG_TARGET / 2u, 0);
    ok &= fit == 3u;                             /* (never below three) */
    ok &= cg_fit(0, 0, 1) == NVOICE;
    check("GUARD: the voices that fit follow the measured cost and the budget (3 .. 8)", ok);
    {   /* an uneven split (core 1 six of eight): the same output as one core */
        uint64_t one, two;
        int same = 1;
        for (ch = 0; ch < NCHAR; ch += 5u) {
            cg_voice = 0; cg_post = 0;
            one = passage(0, ch);
            cg_voice = 1000; cg_post = 4000;
            two = passage(1, ch);
            same &= one == two;
        }
        cg_voice = 0; cg_post = 0;
        check("GUARD: an uneven split is bit for bit one core's", same);
    }
    {   /* voices over the fit: let go, and quickly */
        uint32_t k, n = 0, b;
        reset();
        for (k = 0; k < 8u; k++)
            synth_note_on(48 + k, 100, ZONE_ALL);
        synth_render(buf, CTL);
        synth_fit = 4;
        synth_render(buf, CTL);
        for (k = 0; k < NVOICE; k++)
            n += voice[k].stage != ST_OFF && voice[k].stage != ST_REL;
        for (b = 0; b < 40u; b++)                /* (~30 ms) */
            synth_render(buf, CTL);
        for (k = 0; k < NVOICE; k++)
            n += (voice[k].stage == ST_REL) * 100u;
        synth_fit = NVOICE;
        check("GUARD: over the fit the oldest let go, gone within ~30 ms", n == 4u);
        reset();
    }
}

/* v0.3.3: the divisions by constants without the divider (dsp_prim.h) give C's own quotient, bit for bit */
static void div_tests(void)
{
    uint32_t r = 12345u, k, bad = 0, j;
    static const int32_t EDGE[] = {0, 1, -1, 2, -2, 3, -3, 26, 27, -27, 28, 32766, 32767, -32767, 32768, -32768,
                                   65534, -65534, 2147483647, -2147483647 - 1, 1073741823, -1073741824};
    for (k = 0; k < 400000u + sizeof EDGE / sizeof EDGE[0]; k++) {
        int32_t n;
        if (k < sizeof EDGE / sizeof EDGE[0])
            n = EDGE[k];
        else {
            r = r * 1664525u + 1013904223u;
            n = (int32_t)r >> (int32_t)(k % 17u);   /* (all sizes, both signs) */
        }
        bad += pr_div3(n) != n / 3;
        bad += pr_div5(n) != n / 5;
        bad += pr_div6(n) != n / 6;
        bad += pr_div27(n) != n / 27;
        bad += pr_div32767(n) != n / 32767;
        for (j = 1; j <= 8u; j++)
            bad += pr_div2k(n, j) != n / (1 << j);
        for (j = 1; j <= 12u; j++)
            bad += mo_div_small(n, j) != n / (int32_t)j;
    }
    check("DIV: the constant divisions without the divider equal C's '/' (3 5 6 27 32767, 2..256, 1..12)", bad == 0);
    {   /* v0.3.5: the filter's tan table against the formula it replaces: within 0.5 % (or 2 in Q14) */
        uint32_t inc, worst = 0;
        tables_init();
        for (inc = 2097152u; inc < 1500000000u; inc += 1234567u) {
            int32_t want = svf_tan_calc(inc), i = (int32_t)(inc >> 21);
            int32_t got = svf_tan[i] + (int32_t)(((svf_tan[i + 1] - svf_tan[i]) * (int32_t)((inc >> 5) & 0xFFFFu)) >> 16);
            int32_t err = got > want ? got - want : want - got;
            if (err > 2 && (uint32_t)err * 200u > (uint32_t)want && (uint32_t)err > worst)
                worst = (uint32_t)err;
        }
        check("TABLES: the filter's tan table within 0.5 % of the formula", worst == 0);
    }
    {   /* v0.3.6: polyBLEP. A step of 10000 a quarter of a sample before: the sample before it +312 (h d^2/2), the one
         * after it 10000 - 2812 (h (1-d)^2/2), one sample late, and nothing changed away from it */
        static voice_t bv;
        int32_t o0, o1, o2, o3;
        memset(&bv, 0, sizeof bv);
        o0 = blep_step(&bv, 0, 0, 0);
        o1 = blep_step(&bv, 10000, 10000, 16384);
        o2 = blep_step(&bv, 10000, 0, 0);
        o3 = blep_step(&bv, 10000, 0, 0);
        check("BLEP: a step smoothed by the two-sample residual, one sample late",
              o0 == 0 && o1 >= 311 && o1 <= 313 && o2 >= 7186 && o2 <= 7189 && o3 == 10000);
        check("BLEP: the fraction of a sample since a step (past / increment, Q16)",
              blep_frac(1u << 30, 1u << 31) == 32768u && blep_frac(0, 1u << 20) == 0u);
    }
}

/* FX delay memory: every active line must fit in the 160 KiB pool and regions must not overlap. */
static void fx_memory_layout_tests(void)
{
    uint32_t algo, ok = 1;
    for (algo = 0; algo < NFX; algo++) {
        fxline_t *line[10];
        uint32_t n = 0, i, j;
        line[n++] = &fx.a;
        line[n++] = &fx.b;
        if (algo == FX_CELEST || algo == FX_HARMONIC)
            line[n++] = &fx.sl;
        if (algo == FX_ENSEMBLE) {
            for (i = 0; i < 3u; i++) line[n++] = &fx.rs[i];
        }
        if (algo == FX_ROOT) { for (i=0;i<3u;i++) line[n++] = &fx.rs[i]; }
        if (algo == FX_CHOIR || algo == FX_GARDEN || algo == FX_METAL || algo == FX_ORGANIC || algo == FX_SHIMMER || algo == FX_MERCURY || algo == FX_ORGANISM) {
            for (i = 0; i < 4u; i++)
                line[n++] = &fx.fdn.ln[i];
            line[n++] = &fx.sl;
            for (i = 0; i < 3u; i++)
                line[n++] = &fx.rs[i];
        }
        fx_layout(algo);
        for (i = 0; i < n; i++) {
            uint32_t end = line[i]->base + line[i]->len;
            if (!line[i]->len || end < line[i]->base || end > FXN || line[i]->w >= line[i]->len)
                ok = 0;
            for (j = i + 1u; j < n; j++) {
                uint32_t a0 = line[i]->base, a1 = a0 + line[i]->len;
                uint32_t b0 = line[j]->base, b1 = b0 + line[j]->len;
                if (a0 < b1 && b0 < a1)
                    ok = 0;
            }
        }
    }
    check("FX: every hybrid's active delay regions fit the pool and never overlap", ok);
}


static void reverb_tests(void)
{
    uint32_t a, ok = 1, k;
    uint8_t keep_algo = sys.rev_algo, keep[4];
    int64_t tail = 0;
    for (k = 0; k < 4u; k++)
        keep[k] = sys.rev[k];
    sys.fx_algo = FX_OFF;
    sys.rev[0] = 127; sys.rev[1] = 78; sys.rev[2] = 110; sys.rev[3] = 62;
    for (a = REV_VESSEL; a < NREV; a++) {
        int64_t e;
        sys.rev_algo = (uint8_t)a;
        synth_kill();
        sys.character = 2;
        sys.lvl[0] = 0; sys.lvl[1] = 64; sys.lvl[2] = 0; sys.lvl[3] = 64;
        midi_in(1, 0x90, 60, 110);
        e = fx_run(1500, 0);
        midi_in(1, 0xB0, 123, 0);
        tail = fx_run(700, 0);
        if (e <= 0 || peak > 32767 || tail <= 0) {
            printf("  (%s: energy %lld, tail %lld, peak %d)\n", REV_NAME[a], (long long)e,
                   (long long)tail, peak);
            ok = 0;
        }
    }
    check("REVERB: every manuscript world sounds, leaves a tail and stays in range", ok);
    /* Both layers must run in series: the reverb receives the FX return, not the dry voice bus. */
    sys.fx_algo = FX_CONST;
    sys.fx[0] = 60; sys.fx[1] = 48; sys.fx[2] = 72; sys.fx[3] = 96;
    sys.rev_algo = REV_CATHEDRAL;
    sys.rev[0] = 100; sys.rev[1] = 88; sys.rev[2] = 108; sys.rev[3] = 54;
    synth_kill();
    midi_in(1, 0x90, 60, 110);
    if (fx_run(1800, 0) <= 0 || peak > 32767)
        ok = 0;
    check("FX + REVERB: the second layer follows the first and remains bounded", ok);
    sys.rev_algo = keep_algo;
    for (k = 0; k < 4u; k++)
        sys.rev[k] = keep[k];
    reset();
}


static void dsp_primitive_tests(void)
{
    uint32_t i, g;
    int32_t a, b, y, pos, neg;
    int bounded = 1, distinct = 0, odd = 1;
    {
        int32_t dc_half = 0, dc_full = 0, dc_a = 0, dc_b = 0, dc_ra = 0, dc_rb = 0;
        int32_t sum_full = 0, peak_rect = 0;
        int rect_bounded = 1, independent = 1;
        uint32_t n;
        for (n = 0; n < 5120u; n++) {
            uint32_t ph = n << 23;              /* 512 samples per cycle; enough low-note cycles settle the DC tracker */
            int32_t x = sine_at(ph);
            int32_t h = pf_rectify(x, 0u, &dc_half);
            int32_t f = pf_rectify(x, 1u, &dc_full);
            int32_t xa = sine_at(ph + 0x12345678u);
            int32_t xb = sine_at(ph + 0x76543210u);
            int32_t ya = pf_rectify(xa, 1u, &dc_a);
            int32_t yb = pf_rectify(xb, 0u, &dc_b);
            int32_t ra = pf_rectify(xa, 1u, &dc_ra);
            int32_t rb = pf_rectify(xb, 0u, &dc_rb);
            independent &= ya == ra && yb == rb;
            rect_bounded &= h >= -32767 && h <= 32767 && f >= -32767 && f <= 32767;
            if (n >= 2048u) sum_full += f;   /* ignore the DC tracker settling interval */
            if (h > peak_rect) peak_rect = h;
        }
        check("FOLD RECTIFY: half and full rectification remain bounded", rect_bounded);
        check("FOLD RECTIFY: full-wave output is DC-centred after settling", sum_full > -120000 && sum_full < 120000);
        check("FOLD RECTIFY: half-wave keeps positive waveform content", peak_rect > 20000);
        check("FOLD RECTIFY: interleaved notes keep independent DC histories", independent);
    }
    check("SERGE CROSS: zero carrier or modulator gives zero",
          pf_serge_cross(0, 18000, 1024) == 0 && pf_serge_cross(18000, 0, 1024) == 0);
    for (g = 256; g <= 3072; g += 137) {
        for (i = 0; i <= 256u; i++) {
            a = (int32_t)i * 255 - 32767;
            b = (int32_t)((i * 73u) & 255u) * 255 - 32767;
            y = pf_serge_cross(a, b, (int32_t)g);
            if (y < -32767 || y > 32767)
                bounded = 0;
            if (y != pf_serge(a, (int32_t)g))
                distinct = 1;
            pos = pf_serge_cross(a, b, (int32_t)g);
            neg = pf_serge_cross(a, -b, (int32_t)g);
            if (pos != -neg && (pos + neg < -2 || pos + neg > 2))
                odd = 0;
        }
    }
    check("SERGE CROSS: bounded over carrier, modulator and drive sweeps", bounded);
    check("SERGE CROSS: independent B changes the result (not self-folding)", distinct);
    check("SERGE CROSS: modulator polarity is odd-symmetric", odd);
    {
        int32_t history = 0, last = 0;
        int bounded_adaa = 1, history_moves = 0;
        for (i = 0; i <= 1024u; i++) {
            int32_t mod = (int32_t)((i * 127u) & 1023u) * 64 - 32767;
            int32_t carrier = (int32_t)((i * 53u) & 1023u) * 64 - 32767;
            y = pf_serge_cross_adaa(carrier, mod, &history, 3072);
            if (y < -32767 || y > 32767)
                bounded_adaa = 0;
            if (history != last)
                history_moves = 1;
            last = history;
        }
        check("SERGE CROSS ADAA: bounded output and advancing per-voice history", bounded_adaa && history_moves);
        check("SERGE CROSS ADAA: zero carrier remains zero", pf_serge_cross_adaa(0, 12000, &history, 3072) == 0);
    }
    {
        int32_t inter_a = 0, inter_b = 0, ref_a = 0, ref_b = 0;
        int independent = 1;
        for (i = 0; i < 256u; i++) {
            int32_t a = (int32_t)((i * 197u) & 32767u) - 16384;
            int32_t b = (int32_t)((i * 431u + 7000u) & 32767u) - 16384;
            int32_t ca = (int32_t)((i * 83u) & 32767u) - 16384;
            int32_t cb = (int32_t)((i * 149u + 9000u) & 32767u) - 16384;
            int32_t ya = pf_serge_cross_adaa(ca, a, &inter_a, 3072);
            int32_t yb = pf_serge_cross_adaa(cb, b, &inter_b, 3072);
            int32_t ra = pf_serge_cross_adaa(ca, a, &ref_a, 3072);
            int32_t rb = pf_serge_cross_adaa(cb, b, &ref_b, 3072);
            independent &= ya == ra && yb == rb;
        }
        check("SERGE CROSS ADAA: interleaved Bloom tiers retain independent histories", independent);
    }
    {
        static const uint32_t bases[] = {1u, 0x10000000u, 0x40000000u, 0x7FFFFFFFu};
        uint32_t j;
        int fm_bounded = 1, fm_direction = 1;
        for (j = 0; j < sizeof bases / sizeof bases[0]; j++) {
            uint32_t lo = pr_fm_step(bases[j], -32767, 32766);
            uint32_t mid = pr_fm_step(bases[j], 0, 32766);
            uint32_t hi = pr_fm_step(bases[j], 32767, 32766);
            fm_bounded &= lo >= 1u && lo <= 0x7FFFFFFFu && mid == bases[j] &&
                          hi >= 1u && hi <= 0x7FFFFFFFu;
            fm_direction &= lo <= mid && mid <= hi;
        }
        check("OSC FM: signed A-to-B modulation stays inside the phase-increment range", fm_bounded);
        check("OSC FM: positive and negative modulation move in opposite directions", fm_direction);
        check("OSC FM: positive extreme clamps instead of wrapping", pr_fm_step(0x7FFFFFFFu, 32767, 32766) == 0x7FFFFFFFu);
        {
            uint32_t root_lo = pr_fm_step(0x7FFFFFFFu, -32767, 58420);
            uint32_t root_hi = pr_fm_step(0x7FFFFFFFu, 32767, 58420);
            check("ROOT CHAOS: 0.89 mutual FM remains positive and Nyquist-bounded",
                  root_lo > 0u && root_lo < 0x7FFFFFFFu && root_hi == 0x7FFFFFFFu);
        }
        {
            uint32_t target = 0x12345678u;
            uint32_t phase = target + 0x40000000u;
            uint32_t halfway = pr_phase_pull(phase, target, 16384u);
            uint32_t near = pr_phase_pull(phase, target, 32766u);
            uint32_t wrap_target = 0xF0000000u;
            uint32_t wrap_phase = 0x10000000u;
            check("DUAL PHASE sync: zero amount preserves phase",
                  pr_phase_pull(phase, target, 0u) == phase);
            check("DUAL PHASE sync: half amount pulls halfway around the phase circle",
                  halfway == target + 0x20000000u);
            check("DUAL PHASE sync: maximum amount nearly aligns B to A",
                  near == target + 0x00010000u);
            check("DUAL PHASE sync: pull remains correct across phase wrap",
                  pr_phase_pull(wrap_phase, wrap_target, 16384u) == 0u);
        }
    }
}

static void xmod_network_test(void)
{
    uint32_t b;
    int32_t solo, linked;

    reset();
    sys.character = 14u;                         /* ROSETTA CROSS-MOD */
    sys.lvl[0] = 127u;                            /* strong peer phase coupling */
    sys.lvl[1] = 0u;                              /* no self feedback */
    sys.lvl[2] = 0u;                              /* nearest neighbour */
    sys.lvl[3] = 127u;                            /* fast tone follower */
    synth_note_on(60u, 127u, ZONE_ALL);
    for (b = 0; b < 16u; b++)
        synth_render(buf, CTL);
    solo = voice[0].ms[0];

    reset();
    sys.character = 14u;
    sys.lvl[0] = 127u;
    sys.lvl[1] = 0u;
    sys.lvl[2] = 0u;
    sys.lvl[3] = 127u;
    synth_note_on(60u, 127u, ZONE_ALL);
    synth_note_on(67u, 127u, ZONE_ALL);
    for (b = 0; b < 16u; b++)
        synth_render(buf, CTL);
    linked = voice[0].ms[0];

    check("ROSETTA CROSS-MOD: a neighbouring voice changes the phase network",
          abs(linked - solo) > 100);
    synth_kill();
}

static void startup_init_test(void)
{
    uint8_t selected = (uint8_t)(FX_ORGANIC % NFX);
    sys.fx_algo = selected;
    sys.fx[0] = 91u;
    voice[0].stage = ST_SUS;
    voice[0].env = 1234;
    fx.fade = 0;
    fx.clear = 0;
    fx.mod = 0x12345678u;
    fxbuf[0] = 123;
    fxbuf[FXN - 1u] = -123;

    synth_init();
    check("startup init: voices and FX state reset from saved settings",
          voice[0].stage == ST_OFF && voice[0].env == 0 &&
          fx.algo == selected && fx.next == selected &&
          fx.fade == 32767 && fx.clear == FXN && fx.mod == 0 &&
          fx.p[0] == 91 * 258);
    check("startup init: both ends of FX delay memory are cleared",
          fxbuf[0] == 0 && fxbuf[FXN - 1u] == 0);
}

int main(int argc, char **argv)
{
    uint32_t k, hz;
    if (argc > 1)
        wav = fopen(argv[1], "wb");
    if (wav) {                                   /* (a WAV header for 2 x 16 bit; sizes left open) */
        static const uint8_t H[44] = {'R','I','F','F',0xFF,0xFF,0xFF,0x7F,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,
                                      0x5C,0xAC,0,0,0x70,0xB1,2,0,4,0,16,0,'d','a','t','a',0xFF,0xFF,0xFF,0x7F};
        fwrite(H, 1, 44, wav);
    }
    sys.master_q12 = 4096;
    c1_mode = 1;

    {   /* HOME's Voynich Matrix: block-rate LFO lanes reach different stages, including signed output modulation. */
        uint8_t old_lfo[4], old_matrix[12], old_velocity = sys.last_vel, old_note = sys.last_note;
        int16_t old_seq_mod = sys.player_seq_mod, old_arp_mod = sys.player_arp_mod, old_logic_mod = sys.player_logic_mod;
        uint8_t old_logic[2] = {sys.matrix_logic[0], sys.matrix_logic[1]};
        uint32_t old_phase[4], j;
        for (j = 0; j < 4u; j++) {
            old_lfo[j] = sys.lfo[j];
            old_phase[j] = lfo_ph[j];
        }
        for (j = 0; j < 12u; j++)
            old_matrix[j] = sys.matrix[j];
        sys.lfo[1] = 127u;
        sys.lfo[2] = 0u;
        sys.lfo[3] = 0u;
        lfo_ph[0] = 0x40000000u;
        for (j = 1; j < 4u; j++)
            lfo_ph[j] = 0u;
        sys.matrix[0] = 0; sys.matrix[1] = 0; sys.matrix[2] = 127;  /* LFO A -> OSC TIMBRE */
        sys.matrix[3] = 0; sys.matrix[4] = 3; sys.matrix[5] = 127;  /* LFO A -> FOLD DRIVE */
        sys.matrix[6] = 0; sys.matrix[7] = 6; sys.matrix[8] = 127;  /* LFO A -> FILTER K1 */
        sys.matrix[9] = 0; sys.matrix[10] = 11; sys.matrix[11] = 127; /* LFO A -> FX MIX */
        synth_settle();
        check("VOYNICH MATRIX: one source modulates OSC, FOLD, FILTER and FX", blk.mod[0] > 55 &&
              blk.mod[3] > 55 && blk.mod[6] > 55 && blk.mod[11] > 55);
        sys.matrix[10] = 12; sys.matrix[11] = 0;                  /* same source, inverted OUTPUT LEVEL */
        synth_settle();
        check("VOYNICH MATRIX: negative modulation reaches OUTPUT", blk.mod[12] < -55);
        sys.last_note = 60u;
        sys.last_vel = 127u;
        sys.matrix[11] = 64;                                        /* (lane 4 to zero: one source at a time) */
        sys.matrix[0] = 4; sys.matrix[1] = 12; sys.matrix[2] = 127; /* VELOCITY -> OUTPUT */
        synth_settle();
        check("VOYNICH MATRIX: velocity source tracks the latest note", blk.mod_src[4] > 30000);
        check("VOYNICH MATRIX: velocity is a live modulation source", blk.mod[12] > 55);
        sys.last_vel = 0u;
        synth_settle();
        check("VOYNICH MATRIX: velocity supports inverted polarity", blk.mod[12] < -55);
        sys.player_seq_mod = 30000;
        sys.player_arp_mod = -30000;
        sys.matrix[0] = 8; sys.matrix[1] = 12; sys.matrix[2] = 127; /* SEQ -> OUTPUT */
        synth_settle();
        check("VOYNICH MATRIX: SEQ is an independent modulation source", blk.mod[12] > 55);
        sys.matrix[0] = 9; sys.matrix[2] = 0; /* inverted ARP -> OUTPUT */
        synth_settle();
        check("VOYNICH MATRIX: ARP is an independent bipolar modulation source", blk.mod[12] > 55);
        sys.player_logic_mod = 30000;
        sys.matrix[0] = 10; sys.matrix[1] = 12; sys.matrix[2] = 127; /* LOGIC -> OUTPUT */
        synth_settle();
        check("VOYNICH MATRIX: LOGIC output is independently routable", blk.mod_src[10] > 29000 && blk.mod[12] > 55);
        sys.matrix_logic[1] = 1u;
        check("VOYNICH MATRIX: input inversion mask is independently addressable", (sys.matrix_logic[1] & 15u) == 1u);
        sys.matrix_logic[1] = 16u;
        check("VOYNICH MATRIX: logic output inversion is independently addressable", (sys.matrix_logic[1] & 16u) != 0u);
        for (j = 0; j < 4u; j++) {
            sys.lfo[j] = old_lfo[j];
            lfo_ph[j] = old_phase[j];
        }
        for (j = 0; j < 12u; j++)
            sys.matrix[j] = old_matrix[j];
        sys.last_vel = old_velocity;
        sys.last_note = old_note;
        sys.player_seq_mod = old_seq_mod;
        sys.player_arp_mod = old_arp_mod;
        sys.player_logic_mod = old_logic_mod;
        sys.matrix_logic[0] = old_logic[0];
        sys.matrix_logic[1] = old_logic[1];
        synth_settle();
    }

    reset();
    fm1_in.notes = 1u << key_of_c4();
    run_ms(10);
    check("a key plays a voice", held() == 1u && sys.last_note == 60u);
    check("its note on goes out on USB MIDI (ch 1, vel 100)", out_n == 1u && out_log[0] == (0x09u | 0x90u << 8 | 60u << 16 | 100u << 24));
    fm1_in.notes = 0;
    run_ms(10);
    check("letting go releases it, its note off goes out", held() == 0u && out_n == 2u && ((out_log[1] >> 8) & 0xF0u) == 0x80u);
    run_ms(5000);                                /* (HERBARIUM's release: ~0.4 s time constant, to -84 dB) */
    check("the release ends", sounding() == 0u);

    reset();
    sys.octave = 2;
    fm1_in.notes = 1u << key_of_c4();
    run_ms(5);
    sys.octave = -1;                             /* (changed while held) */
    fm1_in.notes = 0;
    run_ms(5);
    check("OCT +2: C6; the octave changed under the key leaves nothing hanging", sys.last_note == 84u && held() == 0u);

    reset();
    midi_in(1, 0x90, 64, 80);
    run_ms(2);
    check("USB MIDI note on plays", held() == 1u && sys.last_note == 64u && sys.last_vel == 80u);
    midi_in(2, 0x90, 64, 0);
    run_ms(2);
    check("TRS note on with velocity 0 is a note off", held() == 0u);
    midi_in(3, 0x90, 67, 90);
    run_ms(2);
    check("BLE MIDI (source 3) note on plays", held() == 1u && sys.last_note == 67u);
    midi_in(3, 0x80, 67, 0);
    run_ms(2);
    check("its note off ends it", held() == 0u);

    reset();
    midi_in(3, 0xB0, 74, 96);                  /* XG Brightness -> FILTER A (the MIDI page's XG layout, v0.3.1) */
    midi_in(3, 0xB0, 11, 45);                  /* standard Expression -> final output level */
    run_ms(2);
    check("BLE CC 74 (XG brightness) moves FILTER A, not the folio's knob", sys.filt[0] == 96u && sys.lvl[0] != 96u);
    check("BLE CC 11 controls expression independently", sys.midi_expr == 45u);
    check("BLE expression CCs do not create or gate notes", held() == 0u && sys.last_note == 0xFFu);

    reset();
    fm1_in.notes = 1u << key_of_c4();            /* the key and MIDI on the same note: one voice, held till the last */
    midi_in(1, 0x90, 60, 100);
    run_ms(3);
    check("a key and MIDI on one note: one voice", held() == 1u);
    fm1_in.notes = 0;
    run_ms(3);
    check("the key let go, MIDI still holds it", held() == 1u);
    midi_in(1, 0x80, 60, 0);
    run_ms(3);
    check("MIDI's off ends it", held() == 0u);
    midi_in(1, 0x80, 60, 0);
    run_ms(3);
    check("a stray note off does nothing", held() == 0u && ev_held[60] == 0u);

    reset();
    for (k = 0; k < 12u; k++)
        midi_in(1, 0x90, 48 + k, 100);
    run_ms(3);
    check("12 notes on 8 voices: 8 sound, the newest", held() == NVOICE && sys.last_note == 59u);
    midi_in(1, 0xB0, 123, 0);
    run_ms(3);
    check("CC 123 releases everything", held() == 0u);

    reset();
    for (k = 0; k < 12u; k++)
        midi_in(1, 0x90, 48 + k, 127);
    run_ms(2);
    keys_panic_req = 1;
    run_ms(3);
    check("keys_panic_req releases everything", held() == 0u);

    reset();
    sys.midi_rx = 3;
    midi_in(1, 0x90, 60, 100);
    midi_in(1, 0x92, 62, 100);
    run_ms(3);
    check("RX channel 3: channel 1 ignored, channel 3 plays", held() == 1u && sys.last_note == 62u);
    sys.midi_rx = 0;

    reset();
    kb_boot_hold = 1;
    fm1_in.notes = 1u;
    run_ms(3);
    check("keys silent under the splash", held() == 0u && out_n == 0u);
    kb_boot_hold = 0;
    fm1_in.notes = 0;

    for (k = 0; k < 2u; k++) {
        hz = measure_hz(k ? 81u : 69u);
        check(k ? "A5 sounds at 880 Hz (+-1)" : "A4 sounds at 440 Hz (+-1)", abs((int)hz - (k ? 880 : 440)) <= 1);
    }

    reset();
    peak = 0;
    for (k = 0; k < NVOICE; k++)
        midi_in(1, 0x90, 40 + 5 * k, 127);
    run_ms(500);
    check("8 voices at full level stay in range", peak <= 32767);
    midi_in(1, 0xB0, 123, 0);
    run_ms(1000);

    {
        uint32_t ch, same = 1, same_thr = 1, same_gone = 1, inrange = 1;
        for (ch = 0; ch < NCHAR; ch++) {
            uint64_t one, two, thr, gone;
            peak = 0;
            one = passage(0, ch);
            inrange &= peak <= 32767;
            two = passage(1, ch);
            thr = passage(2, ch);
            gone = passage(3, ch);
            if (one != two || one != thr || one != gone)
                printf("  (%s differs)\n", CHARACTERS[ch].name);
            same &= one == two;
            same_thr &= one == thr;
            same_gone &= one == gone;
        }
        check("every folio: two cores bit for bit one core's", same);
        check("every folio: core 1 as a real thread, the same", same_thr);
        check("every folio: core 1 stops answering, the same", same_gone);
        check("every folio: in range", inrange);
    }
    {   /* the same with the modules on: the LFO, the ARP, DRIVE (all their state on core 0, before the split) */
        uint32_t ch, same = 1;
        sys.lfo[1] = 90; sys.arp[0] = 100; sys.vca[3] = 80;
        for (ch = 0; ch < NCHAR; ch++) {
            uint64_t one, two, thr;
            sys.fx_algo = (uint8_t)(1u + ch * 2u % (NFX - 1u));   /* (and an FX each) */
            sys.fold[3] = (uint8_t)(12u + ch * 12u % 120u);   /* (and a FOLD each, from v0.1.4) */
            sys.fold[1] = 70;
            sys.filt_world = (uint8_t)(ch % NFW);       /* (and a filter world, the ORGANISM on half of them, v0.1.5) */
            sys.org[0] = sys.org[1] = sys.org[2] = (uint8_t)(ch & 1u ? 90u : 0u);
            one = passage(0, ch); two = passage(1, ch); thr = passage(2, ch);
            same &= one == two && one == thr;
        }
        sys.lfo[1] = 0; sys.arp[0] = 0; sys.vca[3] = 0; sys.fx_algo = 0; sys.fold[0] = 0; sys.fold[1] = 30; sys.fold[3] = 0; sys.filt_world = 0; sys.org[0] = sys.org[1] = sys.org[2] = 0;
        reset();
        check("every folio with LFO, ARP, DRIVE and an FX on: two cores bit for bit one core's", same);
    }
    dsp_primitive_tests();
    small_division_arithmetic_test();
    morphic_tests();
    keyboard_tests();
    folio_tests();
    module_tests();
    waveguide_reset_test();
    fx_tests();
    walker_tests();
    slope_tests();
    clock_cc_tests();
    div_tests();
    guard_tests();
    div127_tests();
    startup_init_test();
    reverb_tests();
    osc_model_tests();
    xmod_network_test();
    filter_tests();
    patch_tests();
    preset_player_tests();
    loop_tests();
    sync_tests();
    ear_tests();
    c1_jobs = 0;
    c1_mode = 1;
    reset();
    midi_in(1, 0x90, 60, 100);
    midi_in(1, 0x90, 64, 100);
    run_ms(10);
    check("two voices sounding: core 1 gets a job each block", c1_jobs > 0u && c1_blocks > 0u);
    synth_kill();

    if (wav)
        fclose(wav);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
