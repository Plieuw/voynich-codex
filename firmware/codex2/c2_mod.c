/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the modulation, once a block on core 0 before the voices. Seven sources (two LFOs, the SLOPE, the last
 * note's velocity and pitch, the beat's ramp, a random step on the beat) into eight lanes, each to one of fourteen
 * destinations with an AMOUNT (64 none, 0 a whole knob down, 127 a whole knob up). The engine reads the sums through
 * c2_eff(); every destination is smoothed or glided where it is used, so a lane never clicks.
 * The LFOs and the SLOPE's CYCLE run on the beat: a phase that catches the beat up without jumping. */

const char *const C2_SRC_NAME[C2_NSRC] = {"NONE", "LFO 1", "LFO 2", "SLOPE", "VELOCITY", "PITCH", "BEAT", "RANDOM"};
const char *const C2_DST_NAME[C2_NDST] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "CUTOFF", "RESONANCE", "FOLD",
                                          "FX 1", "FX 2", "FX MIX", "ROOM", "DRIVE", "PITCH", "VOLUME"};

/* RATE in twelve steps: 16 8 4 2 1 beats a cycle, then 2 3 4 6 8 12 16 cycles a beat (as cycles per 192 beats) */
static const uint16_t LFO_M192[12] = {12, 24, 48, 96, 192, 384, 576, 768, 1152, 1536, 2304, 3072};
static uint32_t beat_m192(uint32_t m)            /* the beat's position as a phase of a cycle of 192 / m beats */
{
    uint32_t r = (c2.beats % 192u) * m % 192u;   /* (block rate) */
    return r * 22369621u + r / 3u + (uint32_t)(((uint64_t)c2.beat * (m * 10923u)) >> 21);
}
typedef struct {
    uint32_t ph[2];                              /* the LFOs' phases */
    int32_t sh[2], shp[2];                       /* their random steps (now, before) */
    uint32_t rnd;
    int32_t slope;                               /* Q15 */
    uint8_t up;
    uint32_t seen, grid;
    int8_t gj;
    int32_t rand;                                /* RANDOM: a new value each beat */
    uint32_t vib;                                /* the wheel's vibrato (~5.5 Hz) */
    uint32_t rand_beat;
} c2_mod_t;
static c2_mod_t md;

static int32_t lfo_shape(uint32_t k, uint32_t ph, uint32_t shape)   /* Q15, -32767 .. 32767 */
{
    int32_t f;
    switch (shape * 6u >> 7) {
    case 0: return c2_sin(ph);                                       /* SINE */
    case 1: f = (int32_t)(ph >> 15) - 65536;                         /* TRIANGLE */
            return c2_clamp((f < 0 ? -f : f) - 32768, -32767, 32767);
    case 2: return 32767 - (int32_t)(ph >> 16);                      /* RAMP DOWN */
    case 3: return ph < 0x80000000u ? 32767 : -32767;                /* SQUARE */
    case 4: return md.sh[k];                                         /* STEPS (a new value each cycle) */
    default:                                                         /* DRIFT (between the steps, smoothly) */
             return md.shp[k] + (int32_t)(((int64_t)(md.sh[k] - md.shp[k]) * ((32767 - c2_cos(ph >> 1)) >> 1)) >> 15);
    }
}

void c2_mod_block(uint32_t n)
{
    const c2_sound_t *s = &c2.snd;
    uint32_t k, gate = 0, trig = c2.starts != md.seen;
    int32_t sum[C2_NDST];
    md.seen = c2.starts;
    if (!md.rnd) md.rnd = 0x1234567u;
    for (k = 0; k < 2u; k++) {                   /* the LFOs: a phase that runs at the RATE and catches the beat up */
        uint32_t m = LFO_M192[((uint32_t)s->lfo[k][0] & 127u) * 12u >> 7];
        uint32_t base = (uint32_t)(((uint64_t)(c2.ext_inc ? c2.ext_inc : c2.bpm * 1623u) * (m * 10923u)) >> 21);
        uint32_t end = md.ph[k] + base * n, was = md.ph[k];
        int32_t corr = (int32_t)(beat_m192(m) + base * n - end) >> 6, lim = (int32_t)(base * n >> 2);
        md.ph[k] = end + (uint32_t)c2_clamp(corr, -lim, lim);
        if (md.ph[k] < was && was - md.ph[k] > 0x80000000u) {   /* (a cycle round: a new step) */
            md.shp[k] = md.sh[k];
            md.sh[k] = c2_noise(&md.rnd);
        }
        c2.src[C2_SRC_LFO1 + k] = lfo_shape(k, md.ph[k], s->lfo[k][1] & 127u);
    }
    for (k = 0; k < C2_NV; k++)
        gate |= c2.v[k].stage == C2_ATK || c2.v[k].stage == C2_DEC || c2.v[k].stage == C2_SUS;
    {   /* the SLOPE: rises and falls (RISE, FALL ~1 ms .. ~10 s): while a key is held, from every note, on the beat's
         * grid (the shortest of 1/4 .. 16 beats its rise and fall fit), or after the last note's pitch */
        int32_t up = (int32_t)((uint32_t)C2_RATE[s->slope[1] & 127u] * n >> 1) + 1;
        int32_t dn = (int32_t)((uint32_t)C2_RATE[s->slope[2] & 127u] * n >> 1) + 1;
        int32_t target;
        switch (s->slope[0] % C2_NSLOPE) {
        case C2_SLOPE_GATE: target = gate ? 32767 : 0; break;
        case C2_SLOPE_TRIG:
            if (trig) md.up = 1;
            if (md.up && md.slope >= 32767) md.up = 0;
            target = md.up ? 32767 : 0;
            break;
        case C2_SLOPE_CYCLE: {
            uint32_t len = 32767u / (uint32_t)up * n + 32767u / (uint32_t)dn * n, beat = 0xFFFFFFFFu / (c2.bpm * 1623u), idx;
            int32_t j = -2;
            while (j < 4 && (j < 0 ? beat >> (uint32_t)-j : beat << (uint32_t)j) < len) j++;
            idx = j < 0 ? c2.beat >> (32u + (uint32_t)j) : c2.beats >> (uint32_t)j;
            if (idx != md.grid || j != md.gj) {
                if (idx != md.grid) md.up = 1;
                md.grid = idx;
                md.gj = (int8_t)j;
            }
            if (md.up && md.slope >= 32767) md.up = 0;
            target = md.up ? 32767 : 0;
            break;
        }
        default: target = c2_clamp(((int32_t)c2.last_note - 36) * 682, 0, 32767);   /* FOLLOW: C2 .. C6 */
            break;
        }
        md.slope = md.slope < target ? (md.slope + up > target ? target : md.slope + up)
                                     : (md.slope - dn < target ? target : md.slope - dn);
        c2.src[C2_SRC_SLOPE] = md.slope;
    }
    c2.src[C2_SRC_VELOCITY] = (int32_t)c2.last_vel * 258;
    c2.src[C2_SRC_PITCH] = c2_clamp(((int32_t)c2.last_note - 36) * 682, 0, 32767);
    c2.src[C2_SRC_BEAT] = (int32_t)(c2.beat >> 17);                  /* a ramp each beat, 0 .. 32767 */
    if (c2.beats != md.rand_beat) {
        md.rand_beat = c2.beats;
        md.rand = c2_noise(&md.rnd);
    }
    c2.src[C2_SRC_RANDOM] = md.rand;
    c2.src[C2_SRC_NONE] = 0;
    for (k = 0; k < C2_NDST; k++)
        sum[k] = 0;
    for (k = 0; k < C2_NLANE; k++) {             /* each lane: its source x (AMOUNT - 64), a whole knob at either end */
        uint32_t src = s->lane[k][0] % C2_NSRC, dst = s->lane[k][1] % C2_NDST;
        int32_t amt = (int32_t)(s->lane[k][2] & 127u) - 64;
        if (amt && src)
            sum[dst] += (c2.src[src] * amt) >> 6;
    }
    md.vib += 535400u * n;                       /* MIDI CC 1: a vibrato of up to ~0.4 semitone (~5.5 Hz) */
    if (c2_midi_wheel())
        sum[C2_DST_PITCH] += (c2_sin(md.vib) * (int32_t)c2_midi_wheel()) >> 12;
    for (k = 0; k < C2_NDST; k++)
        c2.mod[k] = (int16_t)c2_clamp(sum[k], -(127 << 8), 127 << 8);
    {   /* the pitch: MIDI bend and the PITCH lane (a knob's worth: +-12 semitones), as a factor */
        int32_t st = c2.pb + c2.mod[C2_DST_PITCH] / 10;   /* (Q8 semitones; 127 << 8 / 10: ~12.7) */
        int32_t si = st >> 8, f = st & 255;
        if (!st)
            c2.bend = 65536u;
        else {
            uint32_t a, b, num, rcp;
            si = c2_clamp(si, -24, 23);
            a = C2_NOTE_INC[60 + si];
            b = C2_NOTE_INC[61 + si];
            num = a + (uint32_t)(((int32_t)(b - a) * f) >> 8);
            rcp = 0xFFFFFFFFu / (C2_NOTE_INC[60] >> 8);
            c2.bend = (uint32_t)(((uint64_t)num * rcp) >> 24);
        }
    }
}

void c2_mod_reset(void)
{
    uint8_t *b = (uint8_t *)&md;
    uint32_t i;
    for (i = 0; i < sizeof md; i++) b[i] = 0;
    md.rnd = 0x1234567u;
}
