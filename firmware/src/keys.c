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

static void keys_all_off(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)                  /* (the keys' notes end, with their note offs out) */
        if (kb_note[k] != KB_SILENT) {
            ev_note(EV_NOTE_OFF, SRC_KEY, kb_note[k], 0, k);
            key_out(0, kb_note[k], kb_ch[k]);
            kb_note[k] = KB_SILENT;
        }
    ev_note(EV_ALL_OFF, SRC_KEY, 0, 0, 0xFFu);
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
            ev_note(EV_NOTE_ON, SRC_KEY, (uint32_t)n, KEY_VEL, k);
            key_out(1, (uint32_t)n, tx);
        } else if (kb_note[k] != KB_SILENT) {    /* up: the note it started (whatever the octave is now) */
            ev_note(EV_NOTE_OFF, SRC_KEY, kb_note[k], 0, k);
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
    for (k = 0; k < NKEYS; k++)
        kb_note[k] = KB_SILENT;
    kb_prev = 0;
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
}
