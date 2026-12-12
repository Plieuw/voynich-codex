/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL basis: the keyboard and MIDI in, once per audio block (audio ISR: lowest latency, no locking needed).
 *
 * Keys: the 27 note keys (fm1_in.notes, debounced by the TIMER5 scan in hal/fm1_input.h) at the octave OCT- / OCT+
 * set, as events (events.c), and out on USB MIDI (TX channel). A key remembers the note it started, so changing the
 * octave while a key is down never leaves a note hanging.
 * MIDI in (USB and TRS rings of usb.c / midi_uart.c): note on / off on the RX channel (0: any) as events;
 * CC 120 / 123 release everything.
 *
 *   keys_block()     audio ISR, before the block renders
 *   keys_panic_req   main loop: set to release everything at the next block */
#define KB_SILENT 0xFFu
#define KEY_VEL 100u                             /* the keys have no velocity: a fixed one */

static volatile uint8_t kb_boot_hold;            /* set from power-on to the end of the splash (main.c): keys silent */
static volatile uint8_t keys_panic_req;
static uint32_t kb_prev;                         /* fm1_in.notes at the last block */
static uint8_t kb_note[NKEYS];                   /* the note key k started (KB_SILENT: none) */
static uint8_t kb_ch[NKEYS];                     /* the MIDI channel its note on went out on (its off: the same) */

static void key_out(uint32_t on, uint32_t note, uint32_t ch)   /* the keys' notes to USB (and BLE) MIDI */
{
    if (on) {
        if (sys.midi_usb & 2u)
            midi_out_event(0x09u | (0x90u | ch) << 8 | (note & 127u) << 16 | KEY_VEL << 24);
    } else
        midi_out_event(0x08u | (0x80u | ch) << 8 | (note & 127u) << 16);
}

static void pl_all_off(void);
static void keys_all_off(void)
{
    pl_all_off();
    uint32_t k;
    for (k = 0; k < NKEYS; k++)                  /* (the keys' notes end, with their note offs out) */
        if (kb_note[k] != KB_SILENT) {
            ev_note(EV_NOTE_OFF, SRC_KEY, kb_note[k], 0, k);
            key_out(0, kb_note[k], kb_ch[k]);
            kb_note[k] = KB_SILENT;
        }
    ev_note(EV_ALL_OFF, SRC_KEY, 0, 0, 0xFFu);
}

/* ------------------------------------------------- the ARP and the SEQ --- */
/* VOYNICH CODEX's players (the ARP and SEQ pages). While either is on, incoming keys/MIDI are held here and the
 * generated notes pass through events.c (SRC_GEN). Alone, SEQ supplies intervals/rests and ARP supplies traversal.
 * Together, they form one phrase engine: SEQ steps/accent + ARP pitch orbit + one of 46 four-input logic profiles.
 * The logic inputs are SEQ hit, ARP clock, accent and alternating phrase bar; silent truth functions are excluded
 * and a selected function's inverse is used when the current pattern would otherwise produce no notes. */
#define PL_MAX 16u
static uint8_t pl_held[PL_MAX], pl_vel[PL_MAX], pl_n;   /* the notes held, in the order played */
static uint8_t pl_on = KB_SILENT, pl_twice;      /* the note the player sounds now; a ratchet's second hit done */
static uint32_t pl_last = 0xFFFFFFFFu, pl_i, pl_rnd = 0xA5A5u;
static uint32_t pl_walk;                         /* bounded random-walk state for the ARP's eighth traversal */
static int8_t seq_int[16];                       /* the SEQ's pattern: an interval a step (-128: a rest) */
static uint8_t seq_acc[16];                      /* its marks: 0..127 (under ACCENT: loud; under ACCENT / 3: twice) */
static const int8_t SEQ_INT[16] = {0, 7, 12, 3, 5, 0, 10, 7, -5, 12, 15, 5, 0, -2, 7, 19};
static void seq_reset(void)
{
    uint32_t k;
    for (k = 0; k < 16u; k++) {                  /* (the glyphs: always the same page to begin with) */
        uint32_t h = (k + 1u) * 2654435761u;
        h ^= h >> 15;
        seq_int[k] = (h >> 4 & 15u) == 9u ? -128 : SEQ_INT[(k * 5u + (h & 3u)) & 15u];
        seq_acc[k] = (uint8_t)(h >> 9 & 127u);
    }
}
static int pl_active(void) { return sys.seq[0] >= 8u || sys.arp[0] != 0u; }
static void pl_off(void)
{
    if (pl_on != KB_SILENT) {
        ev_note(EV_NOTE_OFF, SRC_GEN, pl_on, 0, 0xFFu);
        pl_on = KB_SILENT;
    }
}
static void pl_take(uint32_t on, uint32_t note, uint32_t vel)   /* a note played while a player is on */
{
    uint32_t k, j;
    for (k = 0; k < pl_n && pl_held[k] != note; k++) {}
    if (on) {
        if (k == pl_n && pl_n < PL_MAX) {
            pl_held[pl_n] = (uint8_t)note;
            pl_vel[pl_n++] = (uint8_t)vel;
        }
        ev_seed(note, vel);
    } else if (k < pl_n) {
        for (j = k; j + 1u < pl_n; j++) {
            pl_held[j] = pl_held[j + 1u];
            pl_vel[j] = pl_vel[j + 1u];
        }
        pl_n--;
    }
}
static void play_note(uint32_t on, uint32_t src, uint32_t note, uint32_t vel, uint32_t key)   /* keys and MIDI in */
{
    if (pl_active()) {
        pl_take(on, note, vel);
        if (!on && ev_held[note & 127u] && pl_on != (note & 127u))   /* (sounding from before the player came on) */
            ev_note(EV_NOTE_OFF, src, note, 0u, key);
    } else
        ev_note(on ? EV_NOTE_ON : EV_NOTE_OFF, src, note, on ? vel : 0u, key);
}
static int32_t arp_note(uint32_t i)              /* the ARP's i-th note, -1: none */
{
    uint8_t s[PL_MAX];
    static const uint8_t fifth_rank[12] = {0, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10, 5};
    uint32_t av = sys.arp[0] & 127u;
    uint32_t n = pl_n, k, j, root = 127u, root_rank, range = 1u + (sys.arp[2] & 127u) * 3u / 127u, L;
    uint32_t mode = av < 16u ? 5u + (av - 1u) * 4u / 15u : (av - 16u) * 5u / 112u, x;
    if (!n)
        return -1;
    for (k = 0; k < n; k++) {                    /* (round the circle: by pitch) */
        s[k] = pl_held[k];
        if (s[k] < root) root = s[k];
    }
    root_rank = fifth_rank[root % 12u];
    for (k = 1; k < n; k++)
        for (j = k; j > 0 && (mode == 8u ?
             ((fifth_rank[s[j - 1u] % 12u] + 12u - root_rank) % 12u >
              (fifth_rank[s[j] % 12u] + 12u - root_rank) % 12u ||
              ((fifth_rank[s[j - 1u] % 12u] + 12u - root_rank) % 12u ==
               (fifth_rank[s[j] % 12u] + 12u - root_rank) % 12u && s[j - 1u] > s[j])) :
             s[j - 1u] > s[j]); j--) {
            uint8_t t = s[j];
            s[j] = s[j - 1u];
            s[j - 1u] = t;
        }
    L = n * range;
    switch (mode) {
    case 0: x = i % L; break;                                    /* UP */
    case 1: x = L - 1u - i % L; break;                           /* DOWN */
    case 2: x = L > 1u ? i % (2u * L - 2u) : 0u;                 /* ALT */
        if (x >= L)
            x = 2u * L - 2u - x;
        break;
    case 3: x = (i % L + i / L) % L; break;                      /* SPIRAL: each round one further on */
    case 4: x = (lcg(&pl_rnd) >> 16) % L; break;                /* RANDOM: a new orbit each step */
    case 5: { uint32_t z = i % (2u * L); x = (z & 1u) ? L - 1u - (z >> 1) : z >> 1; break; } /* IN / OUT */
    case 6: x = ((i % range) * n + (i / range) % n) % L; break; /* OCTAVE FAN: each note blooms through its octaves */
    case 8: x = (i % L + i / L) % L; break;                  /* CIRCULUS QUINTARUM: fifths, then spiral */
    default: {                                                /* DRIFT: bounded walk, no sorting or extra buffer */
        int32_t d = (int32_t)((lcg(&pl_rnd) >> 30) & 3u) - 1;
        int32_t w = (int32_t)pl_walk + d;
        if (w < 0) w = 0;
        if (w >= (int32_t)L) w = (int32_t)L - 1;
        pl_walk = (uint32_t)w;
        x = pl_walk;
        break;
    }
    }
    return clamp((int32_t)s[x % n] + 12 * (int32_t)(x / n), 0, 127);
}
/* 46 useful four-input logic profiles: 23 distinct truth tables and their inversions.
 * Inputs: A=sequencer hit, B=arpeggiator clock, C=accent, D=alternate phrase bar.
 * The constant-zero function is deliberately absent. If a selected function is silent for the
 * actual repeating input pattern, its inverse is selected instead. */
static const uint16_t PLAYER_LOGIC[46] = {
    0xAAAAu, 0xCCCCu, 0xF0F0u, 0xFF00u, 0x8888u, 0xEEEEu, 0x6666u, 0x2222u,
    0x4444u, 0xF8F8u, 0xE0E0u, 0xF6F6u, 0x7878u, 0xA8A8u, 0xEAEAu, 0x6060u,
    0x9696u, 0xF888u, 0xEEE0u, 0x6996u, 0xFE00u, 0x8080u, 0xFFFEu,
    0x5555u, 0x3333u, 0x0F0Fu, 0x00FFu, 0x7777u, 0x1111u, 0x9999u, 0xDDDDu,
    0xBBBBu, 0x0707u, 0x1F1Fu, 0x0909u, 0x8787u, 0x5757u, 0x1515u, 0x9F9Fu,
    0x6969u, 0x0777u, 0x111Fu, 0x9669u, 0x01FFu, 0x7F7Fu, 0x0001u
};
static uint16_t pl_logic_mask;
static uint32_t pl_logic_bar = 0xFFFFFFFFu, pl_logic_profile = 0xFFFFFFFFu;
static uint32_t player_gcd(uint32_t a, uint32_t b)
{
    while (b) { uint32_t t = a % b; a = b; b = t; }
    return a ? a : 1u;
}
static uint32_t player_seq_position(uint32_t p, uint32_t len, uint32_t seq_steps,
                                      uint32_t master, uint32_t form)
{
    uint32_t bars = form == 3u ? len * 2u / player_gcd(len, 2u) : 2u;
    uint32_t cycle = len * bars;
    return (((p / master) % cycle) * seq_steps + (p % master) * seq_steps / master) % cycle;
}
static uint32_t player_logic_state(uint32_t p, uint32_t len, uint32_t seq_steps,
                                   uint32_t arp_steps, uint32_t form, uint32_t *idx_out)
{
    uint32_t master = seq_steps > arp_steps ? seq_steps : arp_steps;
    uint32_t phase = p % master;
    uint32_t seq_tick = ((phase * seq_steps) % master) < seq_steps;
    uint32_t arp_tick = ((phase * arp_steps) % master) < arp_steps;
    uint32_t seq_pos = player_seq_position(p, len, seq_steps, master, form);
    uint32_t k = seq_pos % len, bar = seq_pos / len, idx = k;
    uint32_t hits = 1u + (sys.seq[2] & 127u) * (len - 1u) / 127u;
    uint32_t euclid = form == 2u ? ((k * hits) % len < hits) : 1u;
    if (form == 1u && (bar & 1u)) idx = len - 1u - k;
    else if (form == 2u) idx = (k * 5u) % len;
    else if (form == 3u) idx = (k * 5u + bar) % len;
    if (idx_out) *idx_out = idx;
    {
        uint32_t raw[8], out = 0, bit;
        raw[0] = seq_tick && euclid && seq_int[idx] != -128;
        raw[1] = arp_tick;
        raw[2] = seq_acc[idx] < (sys.seq[2] & 127u);
        raw[3] = bar & 1u;
        raw[4] = seq_acc[idx] >= 64u;
        raw[5] = ((p % arp_steps) * 2u) >= arp_steps;
        raw[6] = euclid;
        raw[7] = (k & 1u) == 0u;
        for (bit = 0; bit < 4u; bit++) {
            uint32_t v = raw[sys.matrix_logic[2u + bit] & 7u];
            if (sys.matrix_logic[1] & (1u << bit)) v ^= 1u;
            out |= v << bit;
        }
        return out;
    }
}
static uint32_t player_logic_period(uint32_t len, uint32_t seq_steps, uint32_t arp_steps)
{
    uint32_t master = seq_steps > arp_steps ? seq_steps : arp_steps;
    uint32_t seq_period = len * master / player_gcd(master, seq_steps);
    uint32_t arp_period = master / player_gcd(master, arp_steps);
    return seq_period / player_gcd(seq_period, arp_period) * arp_period;
}
static uint32_t player_logic_mask_for(uint32_t profile, uint32_t seen)
{
    uint16_t mask = PLAYER_LOGIC[profile % 46u];
    if (!(mask & seen))
        mask = (uint16_t)~mask;                 /* no silent profile: use its distinct inversion */
    return mask;
}
static uint32_t player_logic_output(uint32_t mask, uint32_t state)
{
    return (mask >> (state & 15u)) & 1u;
}
static uint32_t player_logic_seen(uint32_t start_pos, uint32_t len, uint32_t seq_steps,
                                  uint32_t arp_steps, uint32_t form)
{
    uint32_t p, period = player_logic_period(len, seq_steps, arp_steps), seen = 0;
    for (p = 0; p < period; p++)
        seen |= 1u << player_logic_state(start_pos + p, len, seq_steps, arp_steps, form, 0);
    return seen;
}

static void player_block(void)
{
    uint32_t seq = sys.seq[0] >= 8u, arp = sys.arp[0] != 0u, combo = seq && arp;
    uint32_t seq_steps = RHYTHM_STEPS[(sys.seq[1] & 127u) * 6u / 128u];
    uint32_t arp_steps = RHYTHM_STEPS[(sys.arp[1] & 127u) * 6u / 128u];
    uint32_t rate = combo ? (sys.seq[1] > sys.arp[1] ? sys.seq[1] : sys.arp[1]) :
                    seq ? sys.seq[1] & 127u : sys.arp[1] & 127u;
    uint32_t steps = RHYTHM_STEPS[(rate & 127u) * 6u / 128u], pos, frac, gate;
    if (!pl_active()) {
        sys.player_seq_mod = sys.player_arp_mod = sys.player_logic_mod = 0;
        pl_off();
        pl_n = 0;
        pl_i = 0;
        pl_last = 0xFFFFFFFFu;
        pl_logic_bar = 0xFFFFFFFFu;
        return;
    }
    if (!combo) { pl_logic_bar = 0xFFFFFFFFu; sys.player_logic_mod = 0; }
    pos = beat_count * steps + (uint32_t)(((uint64_t)synth_beat * steps) >> 32);
    frac = synth_beat * steps;
    /* Publish the phrase as two independent bipolar control signals. These are control-rate values,
     * not extra note events: SEQ follows the active recipe step/accent, ARP follows its own clock phase. */
    if (seq) {
        uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u;
        uint32_t form = (sys.seq[3] & 127u) >> 5, seq_pos = pos, k, bar, idx, hits, euclid;
        if (combo) seq_pos = player_seq_position(pos, len, seq_steps,
                                                 seq_steps > arp_steps ? seq_steps : arp_steps, form);
        k = seq_pos % len; bar = seq_pos / len; idx = k;
        if (form == 1u && (bar & 1u)) idx = len - 1u - k;
        else if (form == 2u) idx = (k * 5u) % len;
        else if (form == 3u) idx = (k * 5u + bar) % len;
        hits = 1u + (sys.seq[2] & 127u) * (len - 1u) / 127u;
        euclid = form == 2u ? ((k * hits) % len < hits) : 1u;
        sys.player_seq_mod = seq_int[idx] == -128 || !euclid ? -32767 :
            (int16_t)clamp((int32_t)seq_int[idx] * 1536 + ((int32_t)seq_acc[idx] - 64) * 256,
                           -32767, 32767);
    } else sys.player_seq_mod = 0;
    if (arp) {
        uint32_t phase = pos % arp_steps;
        uint32_t half = arp_steps / 2u;
        sys.player_arp_mod = phase < half ?
            (int16_t)(-32767 + (int32_t)(phase * 65534u / (half ? half : 1u))) :
            (int16_t)(32767 - (int32_t)((phase - half) * 65534u / (arp_steps - half ? arp_steps - half : 1u)));
    } else sys.player_arp_mod = 0;
    if (pos != pl_last) {
        int32_t note = -1, vel = pl_n ? pl_vel[pl_n - 1u] : 100;
        pl_last = pos;
        pl_off();
        pl_twice = 0;
        pl_walk = pl_n ? (pl_walk % (pl_n * (1u + (sys.arp[2] & 127u) * 3u / 127u))) : 0u;
        if (combo && !pl_n) pl_i = 0;
        if (combo && pl_n) {
            uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u;
            uint32_t form = (sys.seq[3] & 127u) >> 5, evolve = (sys.seq[3] & 31u) * 4u;
            uint32_t master = seq_steps > arp_steps ? seq_steps : arp_steps;
            uint32_t seq_pos = player_seq_position(pos, len, seq_steps, master, form), k = seq_pos % len, bar = seq_pos / len;
            uint32_t idx, state, profile = sys.matrix_logic[0] % 46u;
            uint32_t hits = 1u + (sys.seq[2] & 127u) * (len - 1u) / 127u;
            uint32_t phase = pos % master;
            uint32_t seq_tick = ((phase * seq_steps) % master) < seq_steps;
            uint32_t arp_tick = ((phase * arp_steps) % master) < arp_steps;
            uint32_t euclid = form == 2u ? ((k * hits) % len < hits) : 1u;
            if (form == 1u && (bar & 1u)) idx = len - 1u - k;
            else if (form == 2u) idx = (k * 5u) % len;
            else if (form == 3u) idx = (k * 5u + bar) % len;
            else idx = k;
            if (seq_tick && k == 0u && evolve && (lcg(&pl_rnd) >> 25) < evolve) {
                uint32_t rr = lcg(&pl_rnd), m = (rr >> 8) % len;
                seq_int[m] = (rr >> 20 & 15u) == 9u ? -128 : SEQ_INT[(rr >> 24) & 15u];
                seq_acc[m] = (uint8_t)(rr >> 13 & 127u);
            }
            if (seq_tick && k == 0u) {
                uint32_t seen = player_logic_seen(pos, len, seq_steps, arp_steps, form);
                pl_logic_mask = (uint16_t)player_logic_mask_for(profile, seen);
                pl_logic_bar = bar;
                pl_logic_profile = profile;
            }
            if (pl_logic_bar != bar || pl_logic_profile != profile) {
                uint32_t seen = player_logic_seen(pos, len, seq_steps, arp_steps, form);
                pl_logic_mask = (uint16_t)player_logic_mask_for(profile, seen);
                pl_logic_bar = bar;
                pl_logic_profile = profile;
            }
            state = player_logic_state(pos, len, seq_steps, arp_steps, form, &idx);
            sys.player_logic_mod = (player_logic_output(pl_logic_mask, state) ^ ((sys.matrix_logic[1] >> 4) & 1u)) ? 32767 : -32767;
            if (player_logic_output(pl_logic_mask, state) ^ ((sys.matrix_logic[1] >> 4) & 1u)) {
                int32_t base = arp_note(pl_i);
                if (base >= 0) {
                    int32_t interval = seq_tick && euclid && seq_int[idx] != -128 ? seq_int[idx] : 0;
                    if (form == 1u && (bar & 1u)) interval = -interval;
                    note = clamp(base + interval, 0, 127);
                    vel = (seq_acc[idx] < (sys.seq[2] & 127u) && seq_tick) ? 127 :
                          (pl_n ? pl_vel[pl_n - 1u] : 100);
                    pl_i++;
                }
            }
        } else if (seq) {
            uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u;
            uint32_t form = (sys.seq[3] & 127u) >> 5, evolve = ((sys.seq[3] & 31u) * 4u);
            uint32_t bar = pos / len, k = pos % len, idx = k, hit;
            if (form == 1u && (bar & 1u)) idx = len - 1u - k;
            else if (form == 2u) idx = (k * 5u) % len;
            else if (form == 3u) idx = (k * 5u + bar) % len;
            if (k == 0u && evolve && (lcg(&pl_rnd) >> 25) < evolve) {
                uint32_t rr = lcg(&pl_rnd), m = (rr >> 8) % len;
                seq_int[m] = (rr >> 20 & 15u) == 9u ? -128 : SEQ_INT[(rr >> 24) & 15u];
                seq_acc[m] = (uint8_t)(rr >> 13 & 127u);
            }
            hit = form == 2u ? ((k * (1u + (sys.seq[2] & 127u) * (len - 1u) / 127u)) % len <
                                (1u + (sys.seq[2] & 127u) * (len - 1u) / 127u)) : 1u;
            if (hit && pl_n && seq_int[idx] != -128) {
                int32_t interval = seq_int[idx];
                if (form == 1u && (bar & 1u)) interval = -interval;
                note = clamp((int32_t)pl_held[pl_n - 1u] + interval, 0, 127);
                vel = seq_acc[idx] < (sys.seq[2] & 127u) ? 127 : 80;
            }
        } else {
            note = arp_note(pl_i);
            if (pl_n) pl_i++;
            else pl_i = 0;
        }
        if (note >= 0) {
            ev_note(EV_NOTE_ON, SRC_GEN, (uint32_t)note, (uint32_t)vel, 0xFFu);
            pl_on = (uint8_t)note;
        }
        return;
    }
    gate = seq ? 0xC0000000u : 0x20000000u + (sys.arp[3] & 127u) * (0xD0000000u / 127u);
    if (seq && !combo && pl_on != KB_SILENT && !pl_twice && frac >= 0x80000000u) {
        uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u, k = pos % len;
        if (seq_acc[k] < (sys.seq[2] & 127u) / 3u) {
            uint8_t n = pl_on;
            pl_off();
            ev_note(EV_NOTE_ON, SRC_GEN, n, 127u, 0xFFu);
            pl_on = n;
        }
        pl_twice = 1;
    }
    if (pl_on != KB_SILENT && frac >= gate && (!seq || pl_twice))
        pl_off();
}
static void keyboard_block(void)                 /* the keys: a plain keyboard, the key is the note */
{
    uint32_t cur = fm1_in.notes, chg = cur ^ kb_prev, k, tx = sys.midi_tx & 15u;
    kb_prev = cur;
    if (!chg)
        return;
    for (k = 0; k < NKEYS; k++) {
        if (!((chg >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                   /* down */
            int32_t n = KEY_BASE_NOTE + 12 * sys.octave + (int32_t)k;
            if (kb_boot_hold || n < 0 || n > 127)
                continue;
            kb_note[k] = (uint8_t)n;
            kb_ch[k] = (uint8_t)tx;
            play_note(1, SRC_KEY, (uint32_t)n, KEY_VEL, k);
            key_out(1, (uint32_t)n, tx);
        } else if (kb_note[k] != KB_SILENT) {    /* up: the note it started (whatever the octave is now) */
            play_note(0, SRC_KEY, kb_note[k], 0, k);
            key_out(0, kb_note[k], kb_ch[k]);
            kb_note[k] = KB_SILENT;
        }
    }
}

static void midi_in_block(void)
{
    if (midi_in_overflow) {                      /* the ring overflowed: a note-off may be lost, release all */
        mi_r = mi_w;
        keys_all_off();
        RING_PUBLISH();
        midi_in_overflow = 0;
        return;
    }
    while (mi_r != mi_w) {
        uint32_t pkt = midi_in_q[mi_r % MQ], st = (pkt >> 8) & 0xF0u, src = midi_in_source[mi_r % MQ];
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, rx = sys.midi_rx;
        uint32_t s = src == 2u ? SRC_TRS : src == 3u ? SRC_BLE : SRC_USB;
        mi_r++;
        if ((src == 2u && !sys.midi_trs) || (src == 1u && !(sys.midi_usb & 1u)))
            continue;                            /* (that input off) */
        if (st < 0xF0u && rx && ((pkt >> 8) & 0x0Fu) != (rx - 1u) % 16u)
            continue;                            /* (another channel than RX) */
        if (st == 0x90u && d2)
            play_note(1, s, d1, d2, 0xFFu);
        else if (st == 0x80u || st == 0x90u)     /* (note on with velocity 0 is a note off) */
            play_note(0, s, d1, 0, 0xFFu);
        else if (st == 0xC0u)                    /* program change: one of the 128 composed sounds (v0.1.8) */
            patch_apply(d1);
        else if (st == 0xB0u && (d1 == 120u || d1 == 123u))
            ev_note(EV_ALL_OFF, s, 0, 0, 0xFFu);
        else if (st == 0xB0u && d1 == 74u)                /* standard Brightness: the folio's TIMBRE dimension */
            sys.lvl[0] = (uint8_t)d2;
        else if (st == 0xB0u && d1 == 11u)                /* standard Expression: independent output-level control */
            sys.midi_expr = (uint8_t)d2;
        else if (st == 0xB0u && d1 >= 16u && d1 <= 24u) {   /* CC 16..19 the folio's knobs, 20..23 the FX's, 24 the
                                                  * FX hybrid (VOYNICH CODEX: modulation from outside) */
            if (d1 < 20u)
                sys.lvl[d1 - 16u] = (uint8_t)d2;
            else if (d1 < 24u)
                sys.fx[d1 - 20u] = (uint8_t)d2;
            else
                sys.fx_algo = (uint8_t)(d2 * NFX / 128u);
        }
    }
    RING_PUBLISH();
}

static void keys_init(void)
{
    uint32_t k;
    sys.player_seq_mod = sys.player_arp_mod = sys.player_logic_mod = 0;
    for (k = 0; k < NKEYS; k++)
        kb_note[k] = KB_SILENT;
    kb_prev = 0;
    pl_n = 0;
    pl_on = KB_SILENT;
    pl_last = 0xFFFFFFFFu;
    pl_i = 0;
    pl_walk = 0;
    pl_rnd = 0xA5A5u;
    seq_reset();
    ev_init();
}

static void keys_block(void)
{
    if (keys_panic_req) {
        keys_panic_req = 0;
        keys_all_off();
    }
    keyboard_block();
    midi_in_block();
    player_block();
}

static void pl_all_off(void)                     /* (panic, CC 120 / 123: the player lets go too) */
{
    pl_off();
    pl_n = 0;
}
