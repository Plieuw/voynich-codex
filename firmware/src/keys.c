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
/* LOOP (v0.5.0, the user, 14 Dec: "the sequencer and the arp start in a loop, at a logical interval between pressing
 * PLAY and the BPM"): PLAY (outside the NETWORK page) latches the player. It starts on the next beat of the tempo,
 * its phrase from step 1 there (pl_org_beat: positions count from that beat), and runs on without a key held: the
 * last chord played stays (a new chord, played after all keys were up, takes its place); none yet: the C of the
 * keyboard's octave. PLAY again stops it at once. pl_phys: the keys really held */
static uint8_t pl_loop, pl_phys;
static uint32_t pl_org_beat;
static uint8_t pl_on = KB_SILENT, pl_twice;      /* the note the player sounds now (the last of a chord); a ratchet's
                                                  * second hit done */
static uint8_t pl_onv[4], pl_onn;                /* every note it sounds now (a chord: CUBE DANCE, TONNETZ) */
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
    uint32_t k;
    for (k = 0; k < pl_onn; k++)
        ev_note(EV_NOTE_OFF, SRC_GEN, pl_onv[k], 0, 0xFFu);
    pl_onn = 0;
    pl_on = KB_SILENT;
}
static int pl_sounding(uint32_t note)
{
    uint32_t k;
    for (k = 0; k < pl_onn; k++)
        if (pl_onv[k] == note)
            return 1;
    return 0;
}
static void pl_sound(uint32_t note, uint32_t vel)   /* one more note sounding (up to four) */
{
    uint32_t k;
    note = (uint32_t)clamp((int32_t)note, 0, 127);
    for (k = 0; k < pl_onn; k++)
        if (pl_onv[k] == note)
            return;
    if (pl_onn >= 4u)
        return;
    ev_note(EV_NOTE_ON, SRC_GEN, note, vel, 0xFFu);
    pl_onv[pl_onn++] = (uint8_t)note;
    pl_on = (uint8_t)note;
}

/* ---------------------------------------- the harmonic walkers (v0.2.9) --- */
/* Two more SEQ engines (ALGORITHM on the SEQ page) and one more ARP engine (ALGORITHM on the ARP page).
 *   CUBE DANCE (Douthett & Steinbach 1998): the 24 major and minor triads and the four augmented ones, each joined
 *       to those one voice a semitone away. The walk keeps three real voices and moves one by a semitone a step, so
 *       it glides through the hexatonic cycles and across the augmented triads (the four hubs). The keys held pull
 *       it: of the neighbours, those holding the last note played are taken first (as Serge's touch keys steer a
 *       sequence). STEPS: the loop; WANDER: how often a step of the loop is walked anew (0: a fixed loop).
 *   TONNETZ: the neo-Riemannian P, L, R (and the compound S, N, H) as a word, one letter a step, over STEPS steps,
 *       then back to where it began: a loop through the lattice. A key played whose note is not in the chord moves
 *       the start to the triad on it (major; minor when the key lies a minor third over the root sounding).
 *   VOICE (both): CHORD, CHORD + BASS, the MOVING voice alone (the line the voice leading draws), BROKEN (strummed
 *       over the step).
 *   DUAL (the ARP): harmonic dualism and negative harmony (Riemann; Levy): every note n has a mirror 2t + 7 - n
 *       round the axis between the tonic t and its fifth, so major turns minor and the overtone chord its undertone
 *       chord. MODE: MIRROR (each note, then its mirror), DUALISM (the chord up, its mirror chord down), SHADOW (the
 *       mirror alone), TURN (chord and mirror in turn, the axis a fifth on each time round). AXIS: up to 10 the
 *       lowest note held is the tonic, past it one of the twelve. Audio ISR, before the block renders: repeatable. */
/* (SEQ_* and ARP_*: sys.h, the presets set them too) */
static const char *const SEQ_ALGO_NAME[NSEQ] = {"CODEX SEQUENCE", "CUBE DANCE", "TONNETZ"};
static const char *const ARP_ALGO_NAME[NARP] = {"CIRCLE ARP", "DUAL ARP"};
static const char *const SEQ_KNOB[NSEQ][4] = {{"STEPS", "RATE", "ACCENT", "FORM / EVOLVE"}, {"STEPS", "RATE", "VOICE", "WANDER"},
                                              {"STEPS", "RATE", "VOICE", "WORD"}};
static const char *const ARP_KNOB[NARP][4] = {{"MODE", "RATE", "RANGE", "GATE"}, {"MODE", "RATE", "AXIS", "GATE"}};
static const char *const TZ_WORD_NAME[8] = {"PL", "PR", "LR", "PLR", "P L R", "S", "N", "H"};
static const char *const TZ_WORD[8] = {"PL", "PR", "LR", "PLR", "PLRLRP", "SS", "N", "H"};   /* (letters a step) */
static uint8_t hc_v[3];                          /* the walker's three voices (MIDI notes) */
static uint8_t hc_loop[16][3], hc_have[16];      /* the loop: a chord a step */
static uint8_t hc_ok, hc_key = 0xFFu, hc_moved = 0xFFu, hc_strum;   /* a chord yet; the last key seen; the voice that
                                                  * moved last (0..2); how much of a BROKEN chord has sounded */
static uint8_t hc_start[3];                      /* TONNETZ: where the loop begins */
static uint32_t hc_step;                         /* TONNETZ: the letters taken */

static int32_t hc_kind(const uint8_t *v)         /* the triad the voices make: root * 4 + 0 major / 1 minor / 2 aug, -1 */
{
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        uint32_t r = v[k] % 12u, a = v[(k + 1u) % 3u] % 12u, b = v[(k + 2u) % 3u] % 12u, i1 = (a + 12u - r) % 12u,
                 i2 = (b + 12u - r) % 12u;
        if (i1 > i2) { uint32_t t = i1; i1 = i2; i2 = t; }
        if (i1 == 4u && i2 == 7u) return (int32_t)(r * 4u);
        if (i1 == 3u && i2 == 7u) return (int32_t)(r * 4u + 1u);
        if (i1 == 4u && i2 == 8u) return (int32_t)((r % 4u) * 4u + 2u);   /* (four augmented triads: by r mod 4) */
    }
    return -1;
}
static void hc_sort(uint8_t *v)
{
    uint8_t t;
    if (v[0] > v[1]) { t = v[0]; v[0] = v[1]; v[1] = t; }
    if (v[1] > v[2]) { t = v[1]; v[1] = v[2]; v[2] = t; }
    if (v[0] > v[1]) { t = v[0]; v[0] = v[1]; v[1] = t; }
}
static void hc_triad(uint8_t *v, int32_t root, int32_t minor)   /* a triad on a note, close position round it */
{
    root = clamp(root, 36, 84);
    v[0] = (uint8_t)root;
    v[1] = (uint8_t)(root + (minor ? 3 : 4));
    v[2] = (uint8_t)(root + 7);
}
static void cube_step(void)                      /* CUBE DANCE: one voice a semitone, to a triad; the keys pull */
{
    uint8_t cand[6][3], mv[6];
    uint32_t n = 0, k, d, pull = pl_n ? pl_held[pl_n - 1u] % 12u : 12u, best = 0, nb = 0;
    for (k = 0; k < 3u; k++)
        for (d = 0; d < 2u; d++) {
            uint8_t w[3] = {hc_v[0], hc_v[1], hc_v[2]};
            int32_t x = (int32_t)w[k] + (d ? 1 : -1);
            if (x < 24 || x > 108)
                continue;
            w[k] = (uint8_t)x;
            if (hc_kind(w) < 0)
                continue;
            cand[n][0] = w[0]; cand[n][1] = w[1]; cand[n][2] = w[2]; mv[n] = (uint8_t)k;
            n++;
        }
    if (!n)
        return;
    {
        uint8_t pick[6];
        for (k = 0; k < n; k++)                  /* those holding the key's note first */
            if (pull < 12u && (cand[k][0] % 12u == pull || cand[k][1] % 12u == pull || cand[k][2] % 12u == pull))
                pick[nb++] = (uint8_t)k;
        if (!nb || (lcg(&pl_rnd) >> 26) == 0u)  /* (a stray step now and then, so it never sits still) */
            for (nb = 0; nb < n; nb++)
                pick[nb] = (uint8_t)nb;
        best = pick[(lcg(&pl_rnd) >> 16) % nb];
    }
    hc_v[0] = cand[best][0]; hc_v[1] = cand[best][1]; hc_v[2] = cand[best][2];
    hc_moved = mv[best];
}
static void tz_apply(uint32_t letter)             /* TONNETZ: P L R S N H on the voices; the fewest moves */
{
    int32_t kind = hc_kind(hc_v), r, minor, tr, tm, k, j;
    uint8_t want[3], old[3] = {hc_v[0], hc_v[1], hc_v[2]};
    if (kind < 0 || (kind & 3) == 2) {           /* (augmented or none: back onto a major triad) */
        hc_triad(hc_v, hc_v[0], 0);
        return;
    }
    r = kind >> 2; minor = kind & 1;
    switch (letter) {
    case 'P': tr = r; tm = !minor; break;
    case 'L': tr = minor ? r + 8 : r + 4; tm = !minor; break;
    case 'R': tr = minor ? r + 3 : r + 9; tm = !minor; break;
    case 'S': tr = minor ? r - 1 : r + 1; tm = !minor; break;    /* SLIDE: the third stays */
    case 'N': tr = minor ? r + 7 : r + 5; tm = !minor; break;    /* NEBENVERWANDT (RLP): to the minor subdominant */
    default:  tr = minor ? r - 4 : r + 4; tm = !minor; break;    /* H: the hexatonic pole (LPL) */
    }
    tr = (tr % 12 + 12) % 12;
    want[0] = (uint8_t)tr; want[1] = (uint8_t)((tr + (tm ? 3 : 4)) % 12); want[2] = (uint8_t)((tr + 7) % 12);
    for (k = 0; k < 3; k++) {                    /* each voice whose note is not in the new triad: to the nearest that is
                                                  * and is not already sounding */
        int32_t pc = hc_v[k] % 12, in = 0, bd = 99, bx = hc_v[k];
        for (j = 0; j < 3; j++)
            in |= pc == want[j];
        if (in)
            continue;
        for (j = 0; j < 3; j++) {
            int32_t taken = 0, x, m, dd;
            for (m = 0; m < 3; m++)
                taken |= m != k && hc_v[m] % 12 == want[j];
            if (taken)
                continue;
            dd = ((int32_t)want[j] - pc + 18) % 12 - 6;   /* (-6 .. 5) */
            x = hc_v[k] + dd;
            if ((dd < 0 ? -dd : dd) < bd) { bd = dd < 0 ? -dd : dd; bx = x; }
        }
        hc_v[k] = (uint8_t)clamp(bx, 24, 108);
    }
    hc_sort(hc_v);
    for (k = 0; k < 3; k++)
        if (hc_v[k] != old[k])
            hc_moved = (uint8_t)k;
}
static void hc_play(uint32_t vel, uint32_t first)   /* the chord of the step, as VOICE says */
{
    uint32_t voice = (sys.seq[2] & 127u) * 4u / 128u;
    if (voice == 3u) {                           /* BROKEN: the first now, the others over the step (hc_strum) */
        if (first) { pl_sound(hc_v[0], vel); hc_strum = 1; }
        return;
    }
    if (voice == 2u) {                           /* the MOVING voice alone */
        pl_sound(hc_v[hc_moved < 3u ? hc_moved : 2u], vel);
        return;
    }
    pl_sound(hc_v[0], vel * 7u / 8u);
    pl_sound(hc_v[1], vel * 7u / 8u);
    pl_sound(hc_v[2], vel * 7u / 8u);
    if (voice == 1u) {                           /* CHORD + BASS: the root an octave under */
        int32_t kind = hc_kind(hc_v), rpc = kind >= 0 && (kind & 3) != 2 ? kind >> 2 : hc_v[0] % 12,
                b = (int32_t)hc_v[0] - (((int32_t)hc_v[0] % 12 - rpc + 12) % 12) - 12;
        pl_sound((uint32_t)(b < 24 ? b + 12 : b), vel);
    }
}
static void hc_new_step(uint32_t k, uint32_t vel)   /* a SEQ step on CUBE DANCE or TONNETZ */
{
    uint32_t key = pl_n ? pl_held[pl_n - 1u] : 0xFFu;
    if (!hc_ok) {                                /* the first key: the triad on it */
        hc_triad(hc_v, (int32_t)key, 0);
        hc_start[0] = hc_v[0]; hc_start[1] = hc_v[1]; hc_start[2] = hc_v[2];
        memset(hc_have, 0, sizeof hc_have);
        hc_ok = 1; hc_key = (uint8_t)key; hc_step = 0; hc_moved = 0xFFu;
    } else if (sys.seq_algo == SEQ_TONNETZ) {
        if (key != hc_key) {                     /* a key played: where the loop begins (if it is not in the chord) */
            uint32_t pc = key % 12u, in = pc == hc_v[0] % 12u || pc == hc_v[1] % 12u || pc == hc_v[2] % 12u;
            if (!in) {
                int32_t kind = hc_kind(hc_v), minor = kind >= 0 && (kind & 3) != 2 && (pc + 12u - (uint32_t)(kind >> 2)) % 12u == 3u;
                hc_triad(hc_start, (int32_t)key, minor);
                hc_step = 0;
                memset(hc_have, 0, sizeof hc_have);
            }
            hc_key = (uint8_t)key;
        }
        if (k == 0u) {                           /* the loop: back to where it began */
            hc_v[0] = hc_start[0]; hc_v[1] = hc_start[1]; hc_v[2] = hc_start[2];
            hc_step = 0; hc_moved = 0xFFu;
        } else {
            const char *w = TZ_WORD[(sys.seq[3] & 127u) * 8u / 128u];
            uint32_t wl = 0;
            while (w[wl]) wl++;
            tz_apply((uint32_t)(uint8_t)w[hc_step % wl]);
            hc_step++;
        }
        hc_loop[k][0] = hc_v[0]; hc_loop[k][1] = hc_v[1]; hc_loop[k][2] = hc_v[2];   /* (the drawing's path) */
        hc_have[k] = 1;
    } else {                                     /* CUBE DANCE */
        hc_key = (uint8_t)key;
        if (hc_have[k] && (lcg(&pl_rnd) >> 25) >= (sys.seq[3] & 127u)) {   /* the loop as it was */
            uint32_t j;
            hc_moved = 0xFFu;
            for (j = 0; j < 3u; j++) {
                if (hc_loop[k][j] != hc_v[j]) hc_moved = (uint8_t)j;
                hc_v[j] = hc_loop[k][j];
            }
        } else {                                 /* WANDER: walked anew */
            cube_step();
            hc_loop[k][0] = hc_v[0]; hc_loop[k][1] = hc_v[1]; hc_loop[k][2] = hc_v[2];
            hc_have[k] = 1;
        }
    }
    hc_play(vel, 1u);
}
static int32_t dual_note(uint32_t i)             /* DUAL: the i-th note, -1: none */
{
    uint8_t s[PL_MAX];
    uint32_t n = pl_n, k, j, mode = (sys.arp[0] & 127u) < 16u ? 0u : ((sys.arp[0] & 127u) - 16u) * 4u / 112u, ax = sys.arp[2] & 127u, round, x;
    int32_t t, tpc, note;
    if (!n)
        return -1;
    for (k = 0; k < n; k++)
        s[k] = pl_held[k];
    for (k = 1; k < n; k++)
        for (j = k; j > 0 && s[j - 1u] > s[j]; j--) { uint8_t tt = s[j]; s[j] = s[j - 1u]; s[j - 1u] = tt; }
    tpc = ax <= 10u ? (int32_t)(s[0] % 12u) : (int32_t)((ax - 11u) * 12u / 117u);
    round = i / (2u * n);
    if (mode == 3u)                              /* TURN: the axis a fifth on every other round */
        tpc = (tpc + 7 * (int32_t)((round / 2u) % 12u)) % 12;
    t = (int32_t)s[0] - (((int32_t)s[0] - tpc) % 12 + 12) % 12;   /* the tonic at or under the lowest note */
    switch (mode) {
    case 0:                                      /* MIRROR: n, its mirror, the next ... */
        x = i % (2u * n);
        note = s[x / 2u];
        if (x & 1u) note = 2 * t + 7 - note;
        break;
    case 1:                                      /* DUALISM: the chord up, its mirror chord down */
        x = i % (2u * n);
        note = x < n ? s[x] : 2 * t + 7 - s[x - n];
        break;
    case 2:                                      /* SHADOW: the mirror chord alone, up */
        x = i % n;
        note = 2 * t + 7 - s[n - 1u - x];
        break;
    default:                                     /* TURN: the chord, then its mirror, round by round */
        x = i % (2u * n);
        note = x < n ? s[x] : 2 * t + 7 - s[n - 1u - (x - n)];
        break;
    }
    return clamp(note, 0, 127);
}
static void pl_take(uint32_t on, uint32_t note, uint32_t vel)   /* a note played while a player is on */
{
    uint32_t k, j;
    if (pl_loop) {                               /* (LOOP: the chord stays when the keys go up) */
        if (on) {
            if (!pl_phys)
                pl_n = 0;                        /* (a new chord after all were up: it takes the old one's place) */
            pl_phys = (uint8_t)(pl_phys + 1u);
        } else {
            if (pl_phys)
                pl_phys--;
            return;
        }
    }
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
        if (!on && ev_held[note & 127u] && !pl_sounding(note & 127u))   /* (sounding from before the player came on) */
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
static int32_t pl_arp_note(uint32_t i)          /* the ARP's engine: CIRCLE (and its new modes) or DUAL */
{
    return sys.arp_algo == ARP_DUAL ? dual_note(i) : arp_note(i);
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
/* (v0.3.7: the scan runs in the audio interrupt, up to 128 positions of a dozen divisions each, at every bar of
 * SEQ + ARP; the same inputs give the same answer, so the last four are kept: the scan runs only when a knob, the
 * pattern (EVOLVE) or the place in the full cycle is new) */
static struct { uint32_t key, seen; } pl_seen_cache[4];
static uint8_t pl_seen_next;
static uint32_t player_logic_seen(uint32_t start_pos, uint32_t len, uint32_t seq_steps,
                                  uint32_t arp_steps, uint32_t form)
{
    uint32_t p, period, seen = 0, master = seq_steps > arp_steps ? seq_steps : arp_steps;
    uint32_t bars = form == 3u ? len * 2u / player_gcd(len, 2u) : 2u, key = 2166136261u, k;
    key = (key ^ (start_pos % (master * len * bars * arp_steps))) * 16777619u;   /* (where in the whole cycle) */
    key = (key ^ (len | seq_steps << 5 | arp_steps << 9 | form << 13 | (sys.seq[2] & 127u) << 16)) * 16777619u;
    for (k = 1; k < 6u; k++)
        key = (key ^ sys.matrix_logic[k]) * 16777619u;
    for (k = 0; k < 16u; k++)
        key = (key ^ (uint8_t)seq_int[k] ^ (uint32_t)seq_acc[k] << 8) * 16777619u;
    key |= 1u;                                   /* (0: an empty entry) */
    for (k = 0; k < 4u; k++)
        if (pl_seen_cache[k].key == key)
            return pl_seen_cache[k].seen;
    period = player_logic_period(len, seq_steps, arp_steps);
    for (p = 0; p < period; p++)
        seen |= 1u << player_logic_state(start_pos + p, len, seq_steps, arp_steps, form, 0);
    pl_seen_cache[pl_seen_next].key = key;
    pl_seen_cache[pl_seen_next].seen = seen;
    pl_seen_next = (uint8_t)((pl_seen_next + 1u) & 3u);
    return seen;
}

static int keys_loop_toggle(void)              /* PLAY: LOOP on (from the next beat) / off. 1 on, 0 off, -1 no player */
{
    if (!pl_active())
        return -1;
    if (pl_loop) {
        pl_loop = 0;
        pl_off();
        if (!pl_phys)
            pl_n = 0;
        pl_last = 0xFFFFFFFFu;
        return 0;
    }
    pl_org_beat = beat_count + 1u;
    pl_loop = 1;
    pl_phys = 0;
    pl_last = 0xFFFFFFFFu;
    return 1;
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
        pl_loop = 0;
        sys.player_seq_mod = sys.player_arp_mod = sys.player_logic_mod = 0;
        pl_off();
        pl_n = 0;
        pl_i = 0;
        pl_last = 0xFFFFFFFFu;
        hc_ok = 0;
        hc_strum = 0;
        pl_logic_bar = 0xFFFFFFFFu;
        return;
    }
    if (!combo) { pl_logic_bar = 0xFFFFFFFFu; sys.player_logic_mod = 0; }
    pos = beat_count * steps + (uint32_t)(((uint64_t)synth_beat * steps) >> 32);
    if (pl_loop) {                               /* (LOOP: nothing before its first beat; from there step 1) */
        if (beat_count < pl_org_beat) {
            pl_off();
            pl_last = 0xFFFFFFFFu;
            return;
        }
        pos -= pl_org_beat * steps;
        if (!pl_n) {                             /* (nothing played yet: the keyboard's C) */
            pl_held[0] = (uint8_t)clamp(KEY_BASE_NOTE + 7 + 12 * sys.octave, 0, 127);
            pl_vel[0] = 100;
            pl_n = 1;
        }
    }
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
        if (seq && sys.seq_algo != SEQ_CODEX) {   /* CUBE DANCE, TONNETZ */
            uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u;
            if (pl_n)
                hc_new_step(pos % len, (uint32_t)vel);
            else
                hc_ok = 0;                       /* (nothing held: it waits, and starts again on the next key) */
            return;
        }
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
                int32_t base = pl_arp_note(pl_i);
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
            note = pl_arp_note(pl_i);
            if (pl_n) pl_i++;
            else pl_i = 0;
        }
        if (note >= 0)
            pl_sound((uint32_t)note, (uint32_t)vel);
        return;
    }
    if (seq && sys.seq_algo != SEQ_CODEX) {      /* the chord walkers: BROKEN strums on; gate 3/4 */
        if (hc_strum && hc_strum < 3u && frac >= (uint32_t)hc_strum * 0x40000000u) {
            pl_sound(hc_v[hc_strum], pl_n ? pl_vel[pl_n - 1u] : 100u);
            hc_strum++;
        }
        if (pl_onn && frac >= 0xC0000000u) {
            pl_off();
            hc_strum = 0;
        }
        return;
    }
    gate = seq ? 0xC0000000u : 0x20000000u + (sys.arp[3] & 127u) * (0xD0000000u / 127u);
    if (seq && !combo && pl_on != KB_SILENT && !pl_twice && frac >= 0x80000000u) {
        uint32_t len = 1u + ((sys.seq[0] & 127u) - 8u) * 15u / 119u, k = pos % len;
        if (seq_acc[k] < (sys.seq[2] & 127u) / 3u) {
            uint8_t n = pl_on;
            pl_off();
            pl_sound(n, 127u);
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

/* ------------------------------------------------ the external clock --- */
/* A MIDI clock coming in (USB, TRS or BLE, where that input is on) has the tempo over the internal one, always
 * (the user, 11 Dec; v0.3.1): 24 ticks a beat; each beat's length in samples (averaged) gives the beat's step
 * (ext_beat_inc) and the tempo shown (sys.bpm_ext); at every beat the beat's phase is set to its start, so the players,
 * HERBARIUM's eighths, BALNEA's heart and the tempo FX keep in step with the clock. START (FA) begins the bar again
 * (the players at their first step). The first input to tick owns the clock until it is silent for a second; then
 * the internal tempo (ALGORITHM on the MIDI page, or HOME + ALGORITHM) plays again. Audio ISR (before the block) */
#define CLK_TIMEOUT 44118u                       /* (a second without a tick: the clock is gone) */
static uint32_t clk_last, clk_tick_t, clk_per;   /* the last beat's start, the last tick (synth_clock); a beat, samples */
static uint8_t clk_ticks, clk_have, clk_fresh;   /* ticks into the beat; a beat measured; the next tick begins a beat */
static void clk_reset(void)
{
    sys.clk_src = 0;
    sys.bpm_ext = 0;
    ext_beat_inc = 0;
    clk_have = 0;
    clk_ticks = 0;
}
static void clk_realtime(uint32_t b, uint32_t src)
{
    if (sys.clk_src && src != sys.clk_src)
        return;                                  /* (another input owns the clock) */
    if (b != 0xF8u && b != 0xFAu)
        return;                                  /* (CONTINUE, STOP: the tempo stays until the ticks stop) */
    if (!sys.clk_src) {                          /* the first tick: this input owns the clock */
        sys.clk_src = (uint8_t)src;
        clk_have = 0;
        clk_fresh = 1;
    }
    clk_tick_t = synth_clock;
    if (b == 0xFAu) {                            /* START: the bar again; its first tick is the first beat */
        clk_fresh = 1;
        synth_beat = 0;
        beat_count = 0;
        pl_org_beat = 0;                         /* (a LOOP running starts with the bar) */
        pl_last = 0xFFFFFFFFu;
        return;
    }
    if (clk_fresh) {                             /* (this tick begins a beat: 24 more make it) */
        clk_fresh = 0;
        clk_ticks = 0;
        clk_last = synth_clock;
        return;
    }
    if (++clk_ticks < 24u)
        return;
    clk_ticks = 0;
    {
        uint32_t per = synth_clock - clk_last;
        clk_last = synth_clock;
        if (per < 60u * 44118u / 300u || per > 60u * 44118u / 30u)
            return;                              /* (30 .. 300 BPM; anything else a glitch) */
        clk_per = clk_have ? (3u * clk_per + per) / 4u : per;
        clk_have = 1;
        ext_beat_inc = 0xFFFFFFFFu / clk_per;
        sys.bpm_ext = (uint8_t)clamp((int32_t)((60u * 44118u + clk_per / 2u) / clk_per), 30, 250);
        if (synth_beat > 0x80000000u)            /* the beat: its phase at its start (late: a beat on) */
            beat_count++;
        synth_beat = 0;
    }
}

/* --------------------------------------------------------- MIDI CC (XG) --- */
/* The controllers as Yamaha's XG lays them out, as far as this instrument has them (the user, 11 Dec; v0.3.1):
 *    1 MODULATION     LFO DEPTH           7 VOLUME         VCA LEVEL
 *   64 SUSTAIN        holds the notes' offs (MIDI in; the keys have their hands)
 *   71 HARMONIC CONT. FILTER B (resonance)  74 BRIGHTNESS   FILTER A (cutoff)
 *   72 RELEASE TIME   ADSR RELEASE       73 ATTACK TIME    ADSR ATTACK      75 DECAY TIME  ADSR DECAY
 *   76 VIBRATO RATE   LFO RATE           77 VIBRATO DEPTH  LFO DEPTH        11 EXPRESSION  the output level
 *   91 REVERB SEND    REVERB DRY/WET     93 CHORUS SEND    FX MIX           94 VARIATION SEND  FOLD DRY
 *   120 ALL SOUND OFF, 123 ALL NOTES OFF; 121 RESET CONTROLLERS (the pedal up)
 *   16..19 (XG: general purpose 1..4) the folio's four knobs; 80..83 (general purpose 5..8) the SLOPE's
 *   20..23 the FX's knobs, 24 the FX hybrid (not XG's: kept from v0.1.3)
 * Not here, as the FM-1 has no such thing: bank select (PROGRAM CHANGE picks one of the 128), pan,
 * portamento, pitch bend, NRPN / RPN. A knob turned and a CC are the same value: the last one moved counts. */
static uint8_t sus_on;                           /* CC 64 down */
static uint32_t sus_off[4];                      /* the notes whose offs wait for the pedal */
static void sus_release(uint32_t s)              /* the pedal up: the offs that waited */
{
    uint32_t n;
    sus_on = 0;
    for (n = 0; n < 128u; n++)
        if (sus_off[n >> 5] & (1u << (n & 31u)))
            play_note(0, s, n, 0, 0xFFu);
    sus_off[0] = sus_off[1] = sus_off[2] = sus_off[3] = 0;
}
static void midi_cc(uint32_t cc, uint32_t v, uint32_t s)
{
    v &= 127u;
    switch (cc) {
    case 1: case 77: sys.lfo[1] = (uint8_t)v; break;
    case 7: sys.vca[0] = (uint8_t)v; break;
    case 11: sys.midi_expr = (uint8_t)v; break;   /* EXPRESSION: the output level, no note or gate side effects */
    case 64:
        if (v >= 64u) sus_on = 1;
        else if (sus_on) sus_release(s);
        break;
    case 71: sys.filt[1] = (uint8_t)v; break;
    case 72: sys.adsr[3] = (uint8_t)v; break;
    case 73: sys.adsr[0] = (uint8_t)v; break;
    case 74: sys.filt[0] = (uint8_t)v; break;
    case 75: sys.adsr[1] = (uint8_t)v; break;
    case 76: sys.lfo[0] = (uint8_t)v; break;
    case 91: sys.rev[0] = (uint8_t)v; break;
    case 93: sys.fx[0] = (uint8_t)v; break;
    case 94: sys.fold[0] = (uint8_t)v; break;
    case 120: case 123:
        sus_on = 0;
        sus_off[0] = sus_off[1] = sus_off[2] = sus_off[3] = 0;
        ev_note(EV_ALL_OFF, s, 0, 0, 0xFFu);
        break;
    case 121:
        if (sus_on) sus_release(s);
        break;
    default:
        if (cc >= 16u && cc <= 19u) sys.lvl[cc - 16u] = (uint8_t)v;
        else if (cc >= 20u && cc <= 23u) sys.fx[cc - 20u] = (uint8_t)v;
        else if (cc == 24u) sys.fx_algo = FX_ORDER[v * NFX_SHOWN / 128u];   /* (v0.5.3: the FX offered) */
        else if (cc >= 80u && cc <= 83u) sys.slope[cc - 80u] = (uint8_t)v;
        break;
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
        if (src == 4u) {                         /* the HAND controller (ui.c, v0.3.7): its CCs here, as if they came
                                                  * in, and out on USB / BLE MIDI when MIDI out is on */
            if (st == 0xB0u) {
                midi_cc(d1, d2, SRC_USB);
                if (sys.midi_usb & 2u)
                    midi_out_event(pkt);
            }
            continue;
        }
        if ((src == 2u && !sys.midi_trs) || (src == 1u && !(sys.midi_usb & 1u)))
            continue;                            /* (that input off) */
        if (((pkt >> 8) & 0xF0u) == 0xF0u) {     /* real time: the clock (v0.3.1) */
            clk_realtime((pkt >> 8) & 0xFFu, src == 2u ? 2u : src == 3u ? 3u : 1u);
            continue;
        }
        if (st < 0xF0u && rx && ((pkt >> 8) & 0x0Fu) != (rx - 1u) % 16u)
            continue;                            /* (another channel than RX) */
        if (st == 0x90u && d2) {
            sus_off[d1 >> 5] &= ~(1u << (d1 & 31u));   /* (struck again under the pedal: it plays on) */
            play_note(1, s, d1, d2, 0xFFu);
        } else if (st == 0x80u || st == 0x90u) { /* (note on with velocity 0 is a note off) */
            if (sus_on)                          /* SUSTAIN down: the off waits for the pedal */
                sus_off[d1 >> 5] |= 1u << (d1 & 31u);
            else
                play_note(0, s, d1, 0, 0xFFu);
        } else if (st == 0xC0u)                  /* program change: one of the 128 composed sounds (v0.1.8) */
            patch_apply(d1);
        else if (st == 0xB0u)
            midi_cc(d1, d2, s);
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
    pl_loop = pl_phys = 0;                       /* (v0.5.0: LOOP off) */
    pl_on = KB_SILENT;
    pl_last = 0xFFFFFFFFu;
    pl_i = 0;
    pl_walk = 0;
    for (k = 0; k < 4u; k++)
        pl_seen_cache[k].key = 0;
    pl_rnd = 0xA5A5u;
    pl_onn = 0;
    hc_ok = 0; hc_strum = 0; hc_step = 0; hc_key = 0xFFu; hc_moved = 0xFFu;
    memset(hc_have, 0, sizeof hc_have);
    clk_reset();
    sus_on = 0;
    sus_off[0] = sus_off[1] = sus_off[2] = sus_off[3] = 0;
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
    if (sys.clk_src && (synth_clock - clk_tick_t > CLK_TIMEOUT ||   /* (the clock gone, or its input turned off) */
                        (sys.clk_src == 2u && !sys.midi_trs) || (sys.clk_src == 1u && !(sys.midi_usb & 1u))))
        clk_reset();
    player_block();
}

static void pl_all_off(void)                     /* (panic, CC 120 / 123: the player lets go too) */
{
    pl_off();
    pl_n = 0;
    pl_loop = pl_phys = 0;
}
