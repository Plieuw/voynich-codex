/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL basis: the shared event layer (the design document, section 6: "one shared event structure, so that one
 * key can drive several subsystems at once"). Every note from the keys and from MIDI goes through ev_dispatch;
 * nothing else talks to the synth. Every note drives all five zones (ZONE_ALL); the synth gives it a value in each
 * (synth.c).
 *
 * Note bookkeeping lives here too, once for all sources: a note held by several sources (two keys at different
 * octaves, a key and MIDI) sounds once and ends when the last one lets go, so no subsystem ever sees a doubled note
 * on or a lost note off (section 6, "no double note-on / note-off").
 *
 * Audio ISR only (keys.c's keys_block calls it once a block): no locking needed. */

enum { EV_NOTE_ON, EV_NOTE_OFF, EV_ALL_OFF };
enum { SRC_KEY, SRC_USB, SRC_TRS, SRC_BLE, SRC_GEN };   /* GEN: the ARP's and SEQ's notes (keys.c) */

typedef struct {
    uint8_t type, src;
    uint8_t note, vel;           /* MIDI note 0..127, velocity 1..127 */
    uint8_t key;                 /* the physical key 0..NKEYS-1 (SRC_KEY), else 0xFF */
    uint8_t zones;               /* ZONE_* this event drives (all of them) */
} lm_ev_t;

static uint8_t ev_held[128];                     /* sources holding each note */

static void ev_init(void)
{
    uint32_t k;
    for (k = 0; k < 128u; k++)
        ev_held[k] = 0;
}

static void ev_dispatch(const lm_ev_t *e)
{
    sys.ev_count++;
    switch (e->type) {
    case EV_NOTE_ON:
        if (!(e->zones & ZONE_PITCH))
            return;
        if (ev_held[e->note] < 255u)
            ev_held[e->note]++;
        if (e->src != SRC_GEN)
            synth_seed(e->note, e->vel);         /* (VOYNICH CODEX: what is played seeds HERBARIUM's sequence) */
        synth_note_on(e->note, e->vel, e->zones);   /* (again while held: the synth takes its own voice over) */
        break;
    case EV_NOTE_OFF:
        if (!(e->zones & ZONE_PITCH) || !ev_held[e->note])
            return;
        if (--ev_held[e->note] == 0u)
            synth_note_off(e->note);
        break;
    case EV_ALL_OFF: {
        uint32_t k;
        for (k = 0; k < 128u; k++)
            ev_held[k] = 0;
        synth_all_off();
        break;
    }
    }
}

static void ev_note(uint32_t type, uint32_t src, uint32_t note, uint32_t vel, uint32_t key)
{
    lm_ev_t e;
    e.type = (uint8_t)type;
    e.src = (uint8_t)src;
    e.note = (uint8_t)(note & 127u);
    e.vel = (uint8_t)(vel & 127u);
    e.key = (uint8_t)key;
    e.zones = ZONE_ALL;
    ev_dispatch(&e);
}

static void ev_seed(uint32_t note, uint32_t vel)  /* a note the ARP / SEQ took: it still seeds HERBARIUM's sequence */
{
    synth_seed(note & 127u, vel & 127u);
}
