/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the voices. BRON (the model, its soft edge) and VORM (fold, filter, VCA, pan) a sample at a time; the
 * notes; the budget. The block's shared values are worked out once on core 0 (c2_block_begin); c2_render runs any set
 * of voices (core 0 one half, core 1 the other) and adds them in: the sum is the same however they are split.
 *
 * Built as one unit: #include "c2_tables.h", "c2.h", then this file (which includes c2_models.c) */

#ifndef C2_POOL_ATTR
#define C2_POOL_ATTR
#endif
c2_engine_t c2 C2_POOL_ATTR;                     /* (~36 KiB with the voices' delay lines: the FM-1's pool, not its RAM) */

#include "c2_models.c"

/* each model's level (Q12): every one at about the same loudness (tests/c2_test.c SURVEY=1 measures them; the struck
 * ones, ROSETTA MODAL MEMBRANE, by their peak: a hit's first moment ~24000, their mean lower) and its
 * cost in units (ORBIT 4; host-measured with VORM included, to be measured again on the FM-1's CHIP page) */
static const uint16_t C2_TRIM[C2_NMODEL] = {4400, 6704, 1655, 416, 2300, 3300, 1387, 546, 537, 1070, 928, 845};
static const uint8_t C2_COST[C2_NMODEL] = {6, 3, 4, 7, 6, 6, 4, 4, 4, 4, 6, 4};

uint32_t c2_model_cost(uint32_t model) { return C2_COST[model % C2_NMODEL]; }

/* a knob as it plays: its own value and what the lanes add (Q8 knob units, 0 .. 127 << 8) */
static inline int32_t c2_eff(uint32_t base, uint32_t d) { return c2_clamp((int32_t)((base & 127u) << 8) + c2.mod[d], 0, 127 << 8); }

void c2_reset(void)
{
    uint32_t k;
    uint8_t *b = (uint8_t *)c2.v;
    for (k = 0; k < sizeof c2.v; k++)
        b[k] = 0;
    for (k = 0; k < 4u; k++)
        c2.ks[k] = (int32_t)c2.snd.knob[k] << 16;
    c2.beat = c2.beats = 0;
    c2.nmem = 0;
    c2.starts = 0;
    if (!c2.bpm) c2.bpm = 100;
    if (!c2.budget) c2.budget = 44;
    c2.clock = 0;
    c2.bend = 65536u;
    for (k = 0; k < C2_NDST; k++) c2.mod[k] = 0;
    c2.ext_inc = 0;
    c2.pb = 0;
    c2_mod_reset();
    c2_play_reset();
    c2_midi_reset();               /* (8 light voices, 7 of the heaviest: to be measured on the FM-1) */
}

static uint32_t cost_playing(void)
{
    uint32_t k, c = 0;
    for (k = 0; k < C2_NV; k++)
        if (c2.v[k].stage != C2_OFF)
            c += C2_COST[c2.v[k].model % C2_NMODEL];
    return c;
}

void c2_note_on(uint32_t note, uint32_t vel)
{
    uint32_t k, pick = C2_NV, oldest = 0xFFFFFFFFu, model = c2.snd.model % C2_NMODEL;
    c2_voice_t *v;
    int playing = 0;
    note &= 127u;
    for (k = 0; k < C2_NV; k++)
        playing |= c2.v[k].stage != C2_OFF;
    if (!playing && !c2.beat_hold)               /* the first note out of silence starts the beat (no player, no clock) */
        c2.beat = c2.beats = 0;
    for (k = 0; k < C2_NV && pick == C2_NV; k++) /* the same note again: its own voice */
        if (c2.v[k].stage != C2_OFF && c2.v[k].note == note)
            pick = k;
    for (k = 0; k < C2_NV && pick == C2_NV; k++) /* a free voice, if the budget has room */
        if (c2.v[k].stage == C2_OFF && cost_playing() + C2_COST[model] <= c2.budget)
            pick = k;
    if (pick == C2_NV)                           /* else the oldest (released ones first) */
        for (k = 0; k < C2_NV; k++) {
            uint32_t a = c2.v[k].age + (c2.v[k].stage == C2_REL ? 0u : 0x40000000u);
            if (c2.v[k].stage != C2_OFF && a < oldest) {
                oldest = a;
                pick = k;
            }
        }
    if (pick == C2_NV)
        return;
    v = &c2.v[pick];
    {                                            /* a voice starts from rest, bit for bit the same every time */
        uint8_t *b = (uint8_t *)v;
        for (k = 0; k < sizeof *v; k++)
            b[k] = 0;
    }
    v->stage = C2_ATK;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)(vel & 127u);
    v->model = (uint8_t)model;
    v->age = ++c2.starts;
    v->inc = v->inc0 = C2_NOTE_INC[note];
    if (c2.bend != 65536u && c2.bend)
        v->inc = (uint32_t)(((uint64_t)v->inc0 * c2.bend) >> 16);
    c2.last_note = (uint8_t)note;
    c2.last_vel = (uint8_t)(vel & 127u);
    v->rnd = 0x9E3779B9u ^ (note << 16) ^ c2.starts;
    model_start(v);
    if (c2.nmem == 4u)                           /* (HERBARIUM: the last four, oldest first) */
        for (k = 0; k < 3u; k++)
            c2.mem[k] = c2.mem[k + 1u];
    else
        c2.nmem++;
    c2.mem[c2.nmem - 1u] = (uint8_t)note;
}

void c2_note_off(uint32_t note)
{
    uint32_t k;
    for (k = 0; k < C2_NV; k++)
        if (c2.v[k].stage != C2_OFF && c2.v[k].stage != C2_REL && c2.v[k].note == (note & 127u))
            c2.v[k].stage = C2_REL;
}

void c2_block_begin(uint32_t n)
{
    const c2_sound_t *s = &c2.snd;
    uint32_t k;
    int32_t lv = s->vca[0] & 127;
    (void)n;
    for (k = 0; k < 4u; k++)                     /* the knobs, smoothed (~10 ms) */
        c2.ks[k] += ((c2_eff(s->knob[k], k) << 8) - c2.ks[k]) >> 3;
    c2.atk = (uint32_t)C2_RATE[s->adsr[0] & 127u] << 8;   /* (a straight rise over the ATTACK's time) */
    c2.dec = C2_RATE[s->adsr[1] & 127u];
    c2.rel = C2_RATE[s->adsr[3] & 127u];
    c2.sus = (int32_t)(s->adsr[2] & 127u) * ((1 << 24) / 127);
    c2.gain = (int32_t)(((lv * 4096 / 100) * (int32_t)C2_TRIM[s->model % C2_NMODEL]) >> 12);   /* LEVEL 100: unity */
    c2.curve = ((int32_t)(s->vca[1] & 127u) - 64) * 512;
    c2.velo = (int32_t)(s->vca[2] & 127u) * 258;
    c2.fold_mix = (int32_t)(s->fold[2] & 127u) * 258;
    c2.fold_g = 256 + ((c2_eff(s->fold[0], C2_DST_FOLD) * 12) >> 8);
    c2.fold_b = ((int32_t)(s->fold[1] & 127u) - 64) << 8;
    c2.cut = (uint32_t)c2_eff(s->filt[0], C2_DST_CUTOFF) << 1;
    c2.fk = 2 * 65536 - ((c2_eff(s->filt[1], C2_DST_RESO) * 1000) >> 8);   /* RESONANCE: k 2 .. ~0.06 */
    c2.morph = (int32_t)(s->filt[2] & 127u) * 516;
}

/* the filter: Simper's trapezoidal SVF; its three coefficients worked out once a block from the cutoff (the note
 * kept in by KEYTRACK) and glided a sample at a time; out LP .. BP .. HP by MORPH */
static void svf_coef(int32_t g16, int32_t k16, int32_t *a)
{
    uint32_t den = 65536u + (uint32_t)(((int64_t)g16 * (g16 + k16)) >> 16);
    int32_t a1 = (int32_t)(0xFFFFFFFFu / den);   /* (block rate: one 32-bit division) */
    a[0] = a1;
    a[1] = (int32_t)(((int64_t)g16 * a1) >> 16);
    a[2] = (int32_t)(((int64_t)g16 * a[1]) >> 16);
}

void c2_render(uint32_t mask, int32_t *l, int32_t *r, uint32_t n)
{
    int32_t o[C2_CTL];                           /* (on the stack: two cores render at once) */
    uint32_t k, i;
    const c2_sound_t *s = &c2.snd;
    for (k = 0; k < C2_NV; k++) {
        c2_voice_t *v = &c2.v[k];
        int32_t fa[3], fs[3], pan, vg, kt;
        uint32_t ci;
        if (!(mask >> k & 1u) || v->stage == C2_OFF)
            continue;
        v->inc = c2.bend == 65536u ? v->inc0 : (uint32_t)(((uint64_t)v->inc0 * c2.bend) >> 16);   /* (the bend) */
        model_render(v, o, n);
        kt = ((int32_t)v->note - 60) * (int32_t)(s->filt[3] & 127u) * 4;   /* KEYTRACK: the cutoff follows the note */
        ci = (uint32_t)c2_clamp((int32_t)c2.cut + kt, 0, 255 << 8) >> 8;
        svf_coef((int32_t)C2_SVF_G[ci], c2.fk, fa);
        if (!v->fa[0])
            for (i = 0; i < 3u; i++) v->fa[i] = fa[i];
        for (i = 0; i < 3u; i++)
            fs[i] = (fa[i] - v->fa[i]) >> 5;
        vg = 32767 - ((c2.velo * (127 - (int32_t)v->vel)) >> 7);   /* VELOCITY: how much it matters */
        vg = (int32_t)(((int64_t)vg * c2.gain) >> 12);
        pan = 16384 + ((((int32_t)v->note - 60) * (int32_t)(s->vca[3] & 127u)) << 1);   /* SPREAD: by the note */
        pan = c2_clamp(pan, 2048, 30719);
        for (i = 0; i < n; i++) {
            int32_t x = o[i], e, a;
            /* BRON's soft edge: every model a little rounded at the top (~12 kHz) */
            v->edge += ((x - v->edge) * 26000) >> 15;
            x = v->edge;
            /* VORM: the fold (MIX 0: none) */
            if (c2.fold_mix) {
                uint32_t ph = (uint32_t)((int32_t)(((int64_t)x * c2.fold_g) >> 8) + c2.fold_b) << 15;
                x += (int32_t)(((int64_t)(c2_sin(ph) - x) * c2.fold_mix) >> 15);
            }
            /* the filter */
            {
                int32_t v3, v1, v2, lp, bp, hp, y;
                v->fa[0] += fs[0]; v->fa[1] += fs[1]; v->fa[2] += fs[2];
                v3 = x - v->f2;
                v1 = (int32_t)(((int64_t)v->fa[0] * v->f1 + (int64_t)v->fa[1] * v3) >> 16);
                v2 = v->f2 + (int32_t)(((int64_t)v->fa[1] * v->f1 + (int64_t)v->fa[2] * v3) >> 16);
                v->f1 = c2_clamp(2 * v1 - v->f1, -(1 << 21), 1 << 21);   /* (not +-2^22: -2^22 is a ROM address to build.py) */
                v->f2 = c2_clamp(2 * v2 - v->f2, -(1 << 21), 1 << 21);
                lp = v2;
                bp = v1;
                hp = x - (int32_t)(((int64_t)c2.fk * v1) >> 16) - v2;
                y = c2.morph < 32768 ? lp + (int32_t)(((int64_t)(bp - lp) * c2.morph) >> 15)
                                     : bp + (int32_t)(((int64_t)(hp - bp) * (c2.morph - 32768)) >> 15);
                x = y;
            }
            /* the envelope */
            switch (v->stage) {
            case C2_ATK:
                v->env += (int32_t)c2.atk;
                if (v->env >= 1 << 24) { v->env = 1 << 24; v->stage = C2_DEC; }
                break;
            case C2_DEC:
                v->env -= (int32_t)(((int64_t)(v->env - c2.sus) * c2.dec) >> 16) + 1;
                if (v->env <= c2.sus) { v->env = c2.sus; v->stage = C2_SUS; }
                break;
            case C2_SUS:
                v->env += (c2.sus - v->env) >> 10;
                break;
            default:
                v->env -= (int32_t)(((int64_t)v->env * c2.rel) >> 16) + 1;
                if (v->env < 64) { v->env = 0; v->stage = C2_OFF; }
                break;
            }
            /* the VCA: the envelope through its CURVE (linear .. squared .. root-ish), the velocity, the level */
            e = v->env >> 9;
            {
                int32_t e2 = (e * e) >> 15;
                e += c2.curve >= 0 ? (int32_t)(((int64_t)(e2 - e) * c2.curve) >> 15)
                                   : (int32_t)(((int64_t)(e - e2) * -c2.curve) >> 15);
            }
            a = (int32_t)(((int64_t)x * ((e * vg) >> 15)) >> 15);
            l[i] += (int32_t)(((int64_t)a * (32767 - pan)) >> 15);
            r[i] += (int32_t)(((int64_t)a * pan) >> 15);
        }
        for (i = 0; i < 3u; i++)
            v->fa[i] = fa[i];
    }
}

void c2_block_end(uint32_t n)
{
    uint32_t was = c2.beat, inc = c2.ext_inc ? c2.ext_inc : c2.bpm * 1623u;   /* (2^32 / (60 x 44118): a beat at 1 BPM) */
    c2.clock += n;
    c2.beat += inc * n;
    c2.beats += c2.beat < was;
}
