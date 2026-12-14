/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the player, first in every block on core 0. Keys come in through c2_play_key (the keyboard, MIDI): with
 * the player OFF they go to the voices (the sustain pedal holding their ends); with ARP or SEQ on they are the
 * player's notes. Both step on the beat: RATE 1, 2, 3, 4, 6 or 8 steps a beat.
 *   ARP: the notes held in an ORDER (UP DOWN UP-DOWN PLAYED RANDOM CHORD) over a RANGE of 1..4 octaves, each held
 *        for GATE (10 .. 100 % of a step).
 *   SEQ: a Euclidean rhythm (STEPS 1..16, DENSITY its pulses) walking the notes held in a FORM (eight of them), the
 *        first pulse accented.
 *   LOOP (PLAY): the notes held stay; it starts on the next beat, counted from there; the first key after all were
 *        let go begins a new set; PLAY again stops it. */

typedef struct {
    uint8_t held[16], hvel[16], nheld;           /* the keys down, in the order played */
    uint8_t set[16], svel[16], nset;             /* the LOOP's notes */
    uint8_t loop;                                /* 0 off, 1 waiting for its beat, 2 running */
    uint8_t fresh;                               /* LOOP: all keys were let go, the next one starts a new set */
    uint8_t sustain, sus[16], nsus;              /* the pedal and the notes it holds (no player) */
    uint32_t org;                                /* LOOP: the beat it counts from */
    uint32_t last, count;                        /* the last step played; steps since the notes began */
    uint8_t offn[16];                            /* the notes playing and when each ends (c2.clock) */
    uint32_t offt[16];
    uint8_t noff;
    uint32_t rnd;
} c2_play_t;
static c2_play_t pl;

static void play_off_all(void)
{
    uint32_t k;
    for (k = 0; k < pl.noff; k++)
        c2_note_off(pl.offn[k]);
    pl.noff = 0;
}
static void play_start(uint32_t note, uint32_t vel, uint32_t len)   /* a note of the player's, ending after len samples */
{
    uint32_t k;
    for (k = 0; k < pl.noff; k++)                /* (the same note again: its old end forgotten) */
        if (pl.offn[k] == note) {
            pl.offn[k] = pl.offn[--pl.noff];
            pl.offt[k] = pl.offt[pl.noff];
            break;
        }
    c2_note_on(note, vel);
    if (pl.noff < 16u) {
        pl.offn[pl.noff] = (uint8_t)note;
        pl.offt[pl.noff++] = c2.clock + len;
    }
}

void c2_play_key(uint32_t note, uint32_t vel, int on)
{
    uint32_t k, mode = c2.snd.play[0] % C2_NPLAY;
    note &= 127u;
    if (on) {
        for (k = 0; k < pl.nheld && pl.held[k] != note; k++)
            ;
        if (k == pl.nheld && pl.nheld < 16u) {
            if (!pl.nheld) pl.count = 0;
            pl.held[pl.nheld] = (uint8_t)note;
            pl.hvel[pl.nheld++] = (uint8_t)vel;
        }
        if (pl.loop) {                           /* LOOP: a new set after all keys went up, else added to it */
            if (pl.fresh) { pl.nset = 0; pl.fresh = 0; }
            for (k = 0; k < pl.nset && pl.set[k] != note; k++)
                ;
            if (k == pl.nset && pl.nset < 16u) { pl.set[pl.nset] = (uint8_t)note; pl.svel[pl.nset++] = (uint8_t)vel; }
        }
        if (mode == C2_PLAY_OFF) {
            for (k = 0; k < pl.nsus; k++)        /* (played again under the pedal: no longer only held by it) */
                if (pl.sus[k] == note) { pl.sus[k] = pl.sus[--pl.nsus]; break; }
            c2_note_on(note, vel);
        }
    } else {
        for (k = 0; k < pl.nheld; k++)
            if (pl.held[k] == note) {
                for (; k + 1u < pl.nheld; k++) { pl.held[k] = pl.held[k + 1u]; pl.hvel[k] = pl.hvel[k + 1u]; }
                pl.nheld--;
                break;
            }
        if (!pl.nheld && pl.loop) pl.fresh = 1;
        if (mode == C2_PLAY_OFF) {
            if (pl.sustain) { if (pl.nsus < 16u) pl.sus[pl.nsus++] = (uint8_t)note; }
            else c2_note_off(note);
        }
    }
}

void c2_play_sustain(int down)
{
    uint32_t k;
    pl.sustain = (uint8_t)(down != 0);
    if (!down) {
        for (k = 0; k < pl.nsus; k++) {
            uint32_t j, held = 0;
            for (j = 0; j < pl.nheld; j++) held |= pl.held[j] == pl.sus[k];
            if (!held) c2_note_off(pl.sus[k]);
        }
        pl.nsus = 0;
    }
}

void c2_play_loop(void)
{
    uint32_t k;
    if (pl.loop) {                               /* PLAY again: it stops */
        pl.loop = 0;
        play_off_all();
        return;
    }
    if ((c2.snd.play[0] % C2_NPLAY) == C2_PLAY_OFF)
        return;
    pl.nset = 0;
    for (k = 0; k < pl.nheld; k++) { pl.set[k] = pl.held[k]; pl.svel[k] = pl.hvel[k]; }
    pl.nset = pl.nheld;
    if (!pl.nset) { pl.set[0] = 60; pl.set[1] = 67; pl.svel[0] = pl.svel[1] = 100; pl.nset = 2; }   /* (none: C and G) */
    pl.fresh = !pl.nheld;
    pl.org = c2.beats + 1u;                      /* from the next beat */
    pl.loop = 1;
    pl.count = 0;
}
void c2_play_restart(void)                       /* MIDI START: the LOOP counts from the bar's start */
{
    pl.org = 0;
    pl.last = 0xFFFFFFFFu;
    pl.count = 0;
}
uint32_t c2_play_looping(void) { return pl.loop; }

static void sorted(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t i, j;
    for (i = 0; i < n; i++) out[i] = in[i];
    for (i = 1; i < n; i++)
        for (j = i; j > 0u && out[j - 1u] > out[j]; j--) { uint8_t t = out[j]; out[j] = out[j - 1u]; out[j - 1u] = t; }
}

void c2_play_block(uint32_t n)
{
    static const uint8_t DIV[6] = {1, 2, 3, 4, 6, 8};
    const uint8_t *p = c2.snd.play;
    uint32_t mode = p[0] % C2_NPLAY, div = DIV[((uint32_t)p[1] & 127u) * 6u >> 7], idx, k, nn, step_len;
    const uint8_t *notes, *vels;
    uint64_t pos = ((uint64_t)c2.beats << 32) | c2.beat;
    uint8_t list[64];
    c2.beat_hold = (uint8_t)(mode != C2_PLAY_OFF || c2.ext_inc);
    for (k = 0; k < pl.noff;) {                  /* the ends due in this block */
        if ((int32_t)(pl.offt[k] - (c2.clock + n)) <= 0) {
            c2_note_off(pl.offn[k]);
            pl.offn[k] = pl.offn[--pl.noff];
            pl.offt[k] = pl.offt[pl.noff];
        } else
            k++;
    }
    if (mode == C2_PLAY_OFF) {
        if (pl.loop) { pl.loop = 0; play_off_all(); }
        return;
    }
    if (!pl.rnd) pl.rnd = 0xC0DE2u;
    notes = pl.loop ? pl.set : pl.held;
    vels = pl.loop ? pl.svel : pl.hvel;
    nn = pl.loop ? pl.nset : pl.nheld;
    idx = (uint32_t)((pos * div) >> 32);
    if (idx == pl.last)
        return;
    pl.last = idx;
    if (pl.loop == 1u) {                         /* LOOP: nothing before its beat */
        if (c2.beats < pl.org) return;
        pl.loop = 2;
        pl.count = 0;
    }
    if (!nn)
        return;
    step_len = (0xFFFFFFFFu / (c2.ext_inc ? c2.ext_inc : c2.bpm * 1623u)) / div;   /* (block rate, at a step) */
    if (mode == C2_PLAY_ARP) {
        uint32_t order = ((uint32_t)p[2] & 127u) * 6u >> 7, range = 1u + (((uint32_t)p[3] & 127u) >> 5), len, o, i;
        uint32_t gate = (step_len * (26u + ((uint32_t)p[4] & 127u) * 2u)) >> 8;   /* GATE: 10 .. 100 % */
        uint8_t srt[16];
        if (order == 3u) for (i = 0; i < nn; i++) srt[i] = notes[i];   /* PLAYED: as they came */
        else sorted(notes, nn, srt);
        len = 0;
        for (o = 0; o < range; o++)
            for (i = 0; i < nn; i++) list[len++] = (uint8_t)c2_clamp(srt[i] + 12 * (int32_t)o, 0, 127);
        if (order == 5u) {                       /* CHORD: all of them at once */
            for (i = 0; i < len && i < 4u; i++) play_start(list[i], vels[i % nn], gate);
        } else {
            uint32_t c = pl.count, at;
            switch (order) {
            case 1: at = len - 1u - c % len; break;                       /* DOWN */
            case 2:                                                       /* UP-DOWN */
                at = len > 1u ? c % (2u * len - 2u) : 0u;
                if (at >= len) at = 2u * len - 2u - at;
                break;
            case 4: at = (c2_lcg(&pl.rnd) >> 16) % len; break;            /* RANDOM */
            default: at = c % len; break;                                 /* UP, PLAYED */
            }
            play_start(list[at], vels[at % nn], gate);
        }
    } else {                                     /* SEQ: a Euclidean rhythm walking the notes in a FORM */
        static const int8_t FORM[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {7, 6, 5, 4, 3, 2, 1, 0}, {0, 1, 2, 3, 4, 3, 2, 1},
                                          {0, 2, 4, 6, 1, 3, 5, 7}, {0, 1, 0, 2, 0, 3, 0, 4}, {0, 2, 1, 3, 2, 4, 3, 5},
                                          {0, 4, 2, 5, 1, 6, 3, 7}, {0, 2, 1, 3, 0, 4, 2, 1}};
        uint32_t steps = 1u + (((uint32_t)p[3] & 127u) >> 3), pulses = 1u + (((uint32_t)p[4] & 127u) * steps >> 7);
        uint32_t s = pl.count % steps, form = ((uint32_t)p[2] & 127u) >> 4;
        if ((s * pulses) % steps < pulses) {     /* a pulse (Bresenham's spread of pulses over the steps) */
            uint32_t pulse = s * pulses / steps, d = (uint32_t)FORM[form][pulse & 7u], vel;
            uint8_t srt[16];
            int32_t note;
            sorted(notes, nn, srt);
            note = srt[d % nn] + 12 * (int32_t)(d / nn % 2u);
            vel = s == 0u ? 127u : (uint32_t)vels[d % nn] * 7u >> 3;
            play_start((uint32_t)c2_clamp(note, 0, 127), vel, step_len * 3u >> 2);
        }
    }
    pl.count++;
}

void c2_play_reset(void)
{
    uint8_t *b = (uint8_t *)&pl;
    uint32_t i;
    for (i = 0; i < sizeof pl; i++) b[i] = 0;
    pl.last = 0xFFFFFFFFu;
    pl.rnd = 0xC0DE2u;
}
