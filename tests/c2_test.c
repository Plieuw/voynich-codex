/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2's engine on the host: every model sounds, at about one level, bounded, falls silent, does not click when its
 * knobs turn, renders the same in any split between the two cores and on every run.
 * cc -O2 -o build/host/c2_test tests/c2_test.c -lm && build/host/c2_test   (SURVEY=1: the levels and costs per model) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../firmware/codex2/c2_unit.c"

static int fails;
static void check(const char *what, int ok)
{
    printf("%-66s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}

static void sound(uint32_t model)
{
    static const c2_sound_t S = {0, {64, 64, 64, 64}, {2, 60, 100, 50}, {100, 64, 64, 0}, {0, 64, 0}, {127, 0, 0, 0}};
    c2.snd = S;
    c2.snd.model = (uint8_t)model;
    c2.budget = 64;
    c2.bpm = 100;
    c2_reset();
}
static int32_t L[C2_CTL], R[C2_CTL];
static void block(uint32_t mask)
{
    memset(L, 0, sizeof L);
    memset(R, 0, sizeof R);
    c2_block_begin(C2_CTL);
    c2_render(mask, L, R, C2_CTL);
    c2_block_end(C2_CTL);
}
static uint32_t blocks_ms(uint32_t ms) { return ms * 44118u / 1000u / C2_CTL; }

/* mean |x| over a held note's first second, its peak; the largest |second difference| (a click's measure) */
static void play(uint32_t note, uint32_t ms, double *mean, int32_t *peak, int32_t *d2)
{
    uint32_t b, i, nb = blocks_ms(ms);
    int64_t sum = 0;
    int32_t p1 = 0, p2 = 0, mx = 0, md = 0;
    for (b = 0; b < nb; b++) {
        block(0xFFu);
        for (i = 0; i < C2_CTL; i++) {
            int32_t x = L[i] + R[i], a = x < 0 ? -x : x, dd = x - 2 * p1 + p2;
            dd = dd < 0 ? -dd : dd;
            sum += a;
            if (a > mx) mx = a;
            if (b > 4u && dd > md) md = dd;
            p2 = p1;
            p1 = x;
        }
    }
    (void)note;
    if (mean) *mean = (double)sum / (nb * C2_CTL);
    if (peak) *peak = mx;
    if (d2) *d2 = md;
}

static void models(int survey)
{
    uint32_t m, n;
    int sounds = 1, bounded = 1, level = 1, silent = 1, range = 1;
    for (m = 0; m < C2_NMODEL; m++) {
        double mean;
        int32_t peak;
        uint32_t b, k, on = 0;
        sound(m);
        c2_note_on(60, 100);
        play(60, 1000, &mean, &peak, 0);
        if (survey) printf("  %-12s mean %6.0f  peak %6d\n", C2_MODEL_NAME[m], mean, peak);
        sounds &= mean > 150.0;
        bounded &= peak < 60000;
        level &= mean > 500.0 && mean < 2000.0;
        if (mean <= 500.0 || mean >= 2000.0) printf("  (%s: mean %.0f)\n", C2_MODEL_NAME[m], mean);
        c2_note_off(60);
        for (b = 0; b < blocks_ms(4000); b++) block(0xFFu);
        for (k = 0; k < C2_NV; k++) on |= c2.v[k].stage != C2_OFF;
        silent &= !on;
        for (n = 24; n <= 108; n += 12) {        /* from low to high: it sounds and stays bounded */
            sound(m);
            c2_note_on(n, 100);
            play(n, 300, &mean, &peak, 0);
            if (survey) printf("    %-12s note %3u mean %6.0f peak %6d\n", C2_MODEL_NAME[m], n, mean, peak);
            if (!(mean > 30.0 && peak < 60000)) printf("  (%s note %u: mean %.0f peak %d)\n", C2_MODEL_NAME[m], n, mean, peak);
            range &= mean > 30.0 && peak < 60000;
        }
    }
    check("every model sounds", sounds);
    check("every model bounded", bounded);
    check("every model about one level (mean |x| 500 .. 2000)", level);
    check("every model silent after its release", silent);
    check("every model sounds and stays bounded from note 24 to 108", range);
}

static void clicks(void)
{
    uint32_t m, k;
    int ok = 1;
    for (m = 0; m < C2_NMODEL; m++)
        for (k = 0; k < 4u; k++) {
            int32_t still = 0, moved, d;
            uint32_t b, i, q;
            int32_t p1 = 0, p2 = 0;
            for (q = 0; q < 5u; q++) {           /* the still sound's edges at every place the knob visits */
                sound(m);
                c2.snd.knob[k] = (uint8_t)(30u + q * 16u);
                c2_reset();
                c2_note_on(57, 100);
                play(57, 600, 0, 0, &d);
                if (d > still) still = d;
            }
            sound(m);
            c2.snd.knob[k] = 30;
            c2_reset();
            c2_note_on(57, 100);
            moved = 0;
            for (b = 0; b < blocks_ms(600); b++) {   /* the knob turned up and down by steps of 8, every 10 ms */
                if (b % 14u == 0u) c2.snd.knob[k] = (uint8_t)(30 + ((b / 14u) % 8u < 4u ? (b / 14u) % 4u : 4u - (b / 14u) % 4u) * 16u);
                block(0xFFu);
                for (i = 0; i < C2_CTL; i++) {
                    int32_t x = L[i] + R[i], dd = x - 2 * p1 + p2;
                    dd = dd < 0 ? -dd : dd;
                    if (b > 4u && dd > moved) moved = dd;
                    p2 = p1;
                    p1 = x;
                }
            }
            if (moved > still * 3 + 300) {
                printf("  (%s %s: still %d, turned %d)\n", C2_MODEL_NAME[m], C2_KNOB_NAME[m][k], still, moved);
                ok = 0;
            }
        }
    check("no knob clicks: turning one stays within 3 x the still sounds' edges", ok);
}

static uint64_t passage(uint32_t split)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t m, b, i;
    for (m = 0; m < C2_NMODEL; m++) {
        sound(m);
        c2.snd.fold[2] = 60;
        c2.snd.filt[1] = 80;
        c2_note_on(48, 90); c2_note_on(55, 100); c2_note_on(64, 110); c2_note_on(71, 70); c2_note_on(76, 120);
        for (b = 0; b < 300u; b++) {
            memset(L, 0, sizeof L);
            memset(R, 0, sizeof R);
            c2_block_begin(C2_CTL);
            if (split) {                         /* core 0 the even voices, core 1 the odd */
                c2_render(0x55u, L, R, C2_CTL);
                c2_render(0xAAu, L, R, C2_CTL);
            } else
                c2_render(0xFFu, L, R, C2_CTL);
            c2_block_end(C2_CTL);
            if (b == 150u) c2_note_off(55);
            for (i = 0; i < C2_CTL; i++)
                h = (h ^ (uint32_t)L[i] ^ ((uint64_t)(uint32_t)R[i] << 32)) * 1099511628211ull;
        }
    }
    return h;
}

static void cores(void)
{
    uint64_t one = passage(0), two = passage(1), again = passage(0);
    check("two cores: any split sums to the same, bit for bit", one == two);
    check("every run the same", one == again);
}

static void beat_budget(void)
{
    uint32_t b, k, n = 0;
    sound(C2_HARP);
    for (b = 0; b < 100u; b++) block(0xFFu);
    c2_note_on(60, 100);
    check("the first note out of silence starts the beat", c2.beat == 0u && c2.beats == 0u);
    for (b = 0; b < 100u; b++) block(0xFFu);
    k = c2.beat;
    c2_note_on(64, 100);
    check("a note while one sounds leaves the beat", c2.beat == k);
    sound(C2_ROSETTA);                           /* cost 6: a budget of 20 holds three */
    c2.budget = 20;
    for (k = 0; k < 6u; k++) c2_note_on(60 + k, 100);
    for (k = 0; k < C2_NV; k++) n += c2.v[k].stage != C2_OFF;
    check("the budget: no more voices than it holds (the oldest give way)", n == 3u);
}

static void costs(void)
{
    uint32_t m, b, k;
    printf("  cost per voice (host, relative to ORBIT = 4):\n");
    double base = 0;
    for (m = 0; m < C2_NMODEL; m++) {
        clock_t t0;
        double t;
        uint32_t order[C2_NMODEL] = {C2_ORBIT};
        (void)order;
        sound(m);
        for (k = 0; k < C2_NV; k++) c2_note_on(48 + k * 5, 100);
        t0 = clock();
        for (b = 0; b < 20000u; b++) {
            c2_block_begin(C2_CTL);
            memset(L, 0, sizeof L);
            memset(R, 0, sizeof R);
            c2_render(0xFFu, L, R, C2_CTL);
            c2_block_end(C2_CTL);
            if ((b & 1023u) == 0u) for (k = 0; k < C2_NV; k++) if (c2.v[k].stage == C2_OFF) c2_note_on(48 + k * 5, 100);
        }
        t = (double)(clock() - t0);
        if (m == C2_ORBIT || !base) { }
        printf("    %-12s %8.0f\n", C2_MODEL_NAME[m], t);
        if (m == C2_ORBIT) base = t;
    }
    (void)base;
}

int main(void)
{
    int survey = getenv("SURVEY") != 0;
    models(survey);
    clicks();
    cores();
    beat_budget();
    if (survey) costs();
    printf(fails ? "%d FAILED\n" : "codex2 engine: all passed\n", fails);
    return fails != 0;
}
