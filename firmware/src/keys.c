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
#include "models.c"                              /* (the play models: what a key means) */

static void keys_all_off(void)
{
    model_reset();                               /* (models.c: the keys' notes, objects, branches) */
    ev_note(EV_ALL_OFF, SRC_KEY, 0, 0, 0xFFu);
}

static void keyboard_block(void)                 /* the keys, through the play model (models.c) */
{
    uint32_t cur = fm1_in.notes, ch = cur ^ kb_prev, k;
    kb_prev = cur;
    model_follow();
    if (!ch)
        return;
    for (k = 0; k < NKEYS; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                   /* down */
            if (!kb_boot_hold)
                model_down(k);
        } else
            model_up(k);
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
            ev_note(EV_NOTE_ON, s, d1, d2, 0xFFu);
        else if (st == 0x80u || st == 0x90u)     /* (note on with velocity 0 is a note off) */
            ev_note(EV_NOTE_OFF, s, d1, 0, 0xFFu);
        else if (st == 0xB0u && (d1 == 120u || d1 == 123u))
            ev_note(EV_ALL_OFF, s, 0, 0, 0xFFu);
    }
    RING_PUBLISH();
}

static void keys_init(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++) {
        kb_note[k] = KB_SILENT;
        totem_on[k] = 0;
    }
    flux_n = 0;
    flux_sounding = KB_SILENT;
    pm_was = sys.model;
    kb_prev = 0;
    ev_init();
}

static uint32_t seed_seen;
static void keys_block(void)
{
    if (sys.seed != seed_seen) {                 /* a species' seed: its generative structures start over from it */
        uint32_t j;
        seed_seen = sys.seed;
        eco_rnd = seed_seen ^ 0x1234567u;
        myc_rnd = seed_seen ^ 0x2468ACEu;
        eco_t = 0;
        for (j = 0; j < ND; j++)
            eco_drift[j] = 0;
    }
    if (keys_panic_req) {
        keys_panic_req = 0;
        keys_all_off();
    }
    keyboard_block();
    midi_in_block();
    net_block(CTL);                              /* SYNAPTIC: the peers' notes (events.c) */
}
