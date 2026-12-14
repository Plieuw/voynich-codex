/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: MIDI in, a byte at a time from each source (USB, TRS, BLE): running status; notes to the player; the
 * controllers as Yamaha XG has them where CODEX 2 has the thing; pitch bend +-2; program change to the presets; the
 * clock (24 a beat) takes the tempo and the beat's phase, START the bar's beginning, and when it stops for half a
 * second the tempo is the instrument's own again. Core 0 (the firmware drains its rings there, before the player) */

void (*c2_program)(uint32_t n);

typedef struct { uint8_t st, d[2], nd; } mparse_t;
typedef struct {
    mparse_t p[4];
    uint8_t rx;                                  /* the channel listened to: 0 all, 1..16 */
    uint8_t mw;                                  /* CC 1, the wheel: vibrato from LFO 1 */
    uint32_t ticks, tick_at, beat_at;            /* the clock: ticks this beat, the last tick's time, the beat's start */
} c2_midi_t;
static c2_midi_t mi;

void c2_midi_channel(uint32_t ch) { mi.rx = (uint8_t)(ch > 16u ? 0u : ch); }
uint32_t c2_midi_wheel(void) { return mi.mw; }

static void cc(uint32_t n, uint32_t v)
{
    c2_sound_t *s = &c2.snd;
    v &= 127u;
    switch (n) {
    case 1: mi.mw = (uint8_t)v; break;           /* MODULATION: vibrato */
    case 7: c2.mix.volume = (uint8_t)v; break;   /* VOLUME */
    case 11: c2.mix.expr = (uint8_t)v; break;    /* EXPRESSION */
    case 64: c2_play_sustain(v >= 64u); break;   /* SUSTAIN */
    case 71: s->filt[1] = (uint8_t)v; break;     /* HARMONIC CONTENT: resonance */
    case 72: s->adsr[3] = (uint8_t)v; break;     /* RELEASE */
    case 73: s->adsr[0] = (uint8_t)v; break;     /* ATTACK */
    case 74: s->filt[0] = (uint8_t)v; break;     /* BRIGHTNESS: cutoff */
    case 75: s->adsr[1] = (uint8_t)v; break;     /* DECAY */
    case 91: c2.mix.rk[0] = (uint8_t)v; break;   /* REVERB SEND: the room's MIX */
    case 93: c2.mix.fxk[0] = (uint8_t)v; break;  /* CHORUS SEND: the FX's MIX */
    case 16: case 17: case 18: case 19: s->knob[n - 16u] = (uint8_t)v; break;   /* the model's four knobs */
    case 20: case 21: case 22: case 23: c2.mix.fxk[n - 20u] = (uint8_t)v; break; /* the FX's */
    case 120: case 123: {                        /* ALL SOUND OFF, ALL NOTES OFF */
        uint32_t k;
        for (k = 0; k < 128u; k++) c2_play_key(k, 0, 0);
        break;
    }
    default: break;
    }
}

static void realtime(uint8_t b)
{
    switch (b) {
    case 0xF8: {                                 /* CLOCK: 24 a beat */
        uint32_t now = c2.clock;
        if (!mi.ticks && !c2.ext_inc && !mi.beat_at) mi.beat_at = now;
        mi.tick_at = now;
        if (++mi.ticks >= 24u) {                 /* a beat: its length gives the tempo, its start the phase */
            uint32_t len = now - mi.beat_at;
            mi.ticks = 0;
            if (mi.beat_at && len > 4000u && len < 132000u) {   /* (20 .. 660 BPM: believed) */
                c2.ext_inc = 0xFFFFFFFFu / len;
                c2.bpm = (uint32_t)c2_clamp((int32_t)((60u * 44118u + len / 2u) / len), 20, 300);
                if (c2.beat > 0x80000000u) c2.beats++;   /* (late: the beat counted here, not at its wrap) */
                c2.beat = 0;
            }
            mi.beat_at = now;
        }
        break;
    }
    case 0xFA:                                   /* START: the bar again */
        c2.beat = c2.beats = 0;
        mi.ticks = 0;
        mi.beat_at = c2.clock;
        c2_play_restart();
        break;
    case 0xFC:                                   /* STOP: the tempo the instrument's own again */
        c2.ext_inc = 0;
        mi.ticks = 0;
        mi.beat_at = 0;
        break;
    default: break;
    }
}

void c2_midi_byte(uint32_t src, uint8_t b)
{
    mparse_t *p = &mi.p[src & 3u];
    uint32_t need;
    if (b >= 0xF8u) { realtime(b); return; }
    if (b & 0x80u) {
        p->st = b < 0xF0u ? b : 0u;              /* (system common: not ours; it ends running status) */
        p->nd = 0;
        return;
    }
    if (!p->st) return;
    p->d[p->nd++] = b;
    need = (p->st & 0xF0u) == 0xC0u || (p->st & 0xF0u) == 0xD0u ? 1u : 2u;
    if (p->nd < need) return;
    p->nd = 0;
    if (mi.rx && (p->st & 15u) + 1u != mi.rx) return;
    switch (p->st & 0xF0u) {
    case 0x90: c2_play_key(p->d[0], p->d[1], p->d[1] != 0u); break;
    case 0x80: c2_play_key(p->d[0], 0, 0); break;
    case 0xB0: cc(p->d[0], p->d[1]); break;
    case 0xE0: c2.pb = (int16_t)((((int32_t)p->d[1] << 7 | p->d[0]) - 8192) >> 4); break;   /* (Q8 semitones, +-2) */
    case 0xC0: if (c2_program) c2_program(p->d[0]); break;
    default: break;
    }
}

void c2_midi_block(void)                         /* once a block: a clock silent for half a second has stopped */
{
    if (c2.ext_inc && c2.clock - mi.tick_at > 22059u) {
        c2.ext_inc = 0;
        mi.ticks = 0;
        mi.beat_at = 0;
    }
}

void c2_midi_reset(void)
{
    uint8_t *b = (uint8_t *)&mi;
    uint32_t i;
    for (i = 0; i < sizeof mi; i++) b[i] = 0;
}
