/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL basis: the shared event layer (the design document, section 6: "one shared event structure, so that one
 * key can drive several subsystems at once"). Every note from the keys and from MIDI goes through ev_dispatch;
 * nothing else talks to the synth. An event carries the zones its key drives (the key's DNA, from the character's
 * layout: key_dna_load); the synth gives the note a value in each of them (synth.c). MIDI notes drive all zones.
 *
 * Note bookkeeping lives here too, once for all sources: a note held by several sources (two keys at different
 * octaves, a key and MIDI) sounds once and ends when the last one lets go, so no subsystem ever sees a doubled note
 * on or a lost note off (section 6, "no double note-on / note-off").
 *
 * Audio ISR only (keys.c's keys_block calls it once a block): no locking needed. */

enum { EV_NOTE_ON, EV_NOTE_OFF, EV_ALL_OFF };
enum { SRC_KEY, SRC_USB, SRC_TRS, SRC_BLE, SRC_NET, SRC_ECHO };   /* NET: a SYNAPTIC peer; ECHO: ours, later */

typedef struct {
    uint8_t type, src;
    uint8_t note, vel;           /* MIDI note 0..127, velocity 1..127 */
    uint8_t key;                 /* the physical key 0..NKEYS-1 (SRC_KEY), else 0xFF */
    uint8_t zones;               /* ZONE_* this event drives (the key's DNA; MIDI: PITCH) */
} lm_ev_t;

/* key DNA: per physical key, which zones it drives (the character's layout) */
static uint8_t key_dna[NKEYS];
static uint8_t key_dna_char = 0xFFu;             /* the character key_dna was made for */

static void key_dna_load(uint32_t ch)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++) {
        if (CHARACTERS[ch].layout == LAYOUT_SPLIT)   /* F3..E4 tone, F4..C5 movement and place, C#5..G5 rhythm */
            key_dna[k] = (uint8_t)(k < 12u ? ZONE_PITCH | ZONE_TIMBRE :
                                   k < 20u ? ZONE_PITCH | ZONE_MOTION | ZONE_SPACE : ZONE_PITCH | ZONE_RHYTHM);
        else
            key_dna[k] = ZONE_ALL;
    }
    key_dna_char = (uint8_t)ch;
}

static uint8_t src_on[3][16];                    /* USB, TRS, BLE MIDI: the notes each holds (a repeated note on
                                                  * from one source sounds again but holds once; a note off it does
                                                  * not hold is ignored: no stuck and no early-ended notes) */
static uint8_t ev_held[128];                     /* sources holding each note */

static void ev_init(void)
{
    uint32_t k;
    key_dna_load(sys.character < NCHAR ? sys.character : 0u);
    for (k = 0; k < 128u; k++)
        ev_held[k] = 0;
    for (k = 0; k < 48u; k++)
        src_on[k / 16u][k % 16u] = 0;
}

static void net_tap(const lm_ev_t *e);          /* (below: what SYNAPTIC sends of it) */

static void ev_dispatch(const lm_ev_t *e)
{
    uint8_t *on = e->src >= SRC_USB && e->src <= SRC_BLE ? src_on[e->src - SRC_USB] : 0;
    uint32_t bit = 1u << (e->note & 7u), at = e->note >> 3;
    sys.ev_count++;
    net_tap(e);
    switch (e->type) {
    case EV_NOTE_ON:
        if (!(e->zones & ZONE_PITCH))
            return;
        if (on && (on[at] & bit)) {              /* (already held by this source: sounds again, holds once) */
            synth_note_on(e->note, e->vel, e->zones);
            break;
        }
        if (on)
            on[at] |= (uint8_t)bit;
        if (ev_held[e->note] < 255u)
            ev_held[e->note]++;
        synth_note_on(e->note, e->vel, e->zones);   /* (again while held: the synth takes its own voice over) */
        break;
    case EV_NOTE_OFF:
        if (on) {
            if (!(on[at] & bit))
                return;
            on[at] &= (uint8_t)~bit;
        }
        if (!(e->zones & ZONE_PITCH) || !ev_held[e->note])
            return;
        if (--ev_held[e->note] == 0u)
            synth_note_off(e->note);
        break;
    case EV_ALL_OFF: {
        uint32_t k;
        for (k = 0; k < 128u; k++)
            ev_held[k] = 0;
        for (k = 0; k < 48u; k++)
            src_on[k / 16u][k % 16u] = 0;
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
    if (key_dna_char != sys.character && sys.character < NCHAR)
        key_dna_load(sys.character);             /* (the character changed: its layout) */
    e.zones = key < NKEYS ? key_dna[key] : ZONE_ALL;
    ev_dispatch(&e);
}

/* ------------------------------------------------------------ SYNAPTIC --- */
/* What crosses between the audio side and the network side (synnet.c, main loop): two bounded single-producer
 * single-consumer rings of note events, and the notes each peer holds here, so a peer that goes away leaves no note
 * sounding (work document §6.2). A full ring drops new note ons, never a note off (§8: note off first).
 *
 *   net_out   audio -> main: the local notes (keys, USB, TRS, plain BLE), for the peers that get them
 *   net_in    main -> audio: a peer's notes, to play (now, or later: ECHO, CALL & RESPONSE)
 */
#define NETQ 64u
#define NET_PEERS 8u                             /* (synaptic.c SN_PEERS) */
typedef struct {
    uint8_t type, note, vel, zones;
    uint8_t peer;                                /* net_in: the peer it is from (0xFF: none); net_out: to (0xFF: all) */
    uint8_t answer;                              /* net_in: when it plays, send it to the peer too (a response) */
    uint16_t delay_ms;                           /* net_in: play it this much later */
} net_ev_t;
static net_ev_t net_out_q[NETQ], net_in_q[NETQ];
static volatile uint32_t no_w, no_r, ni_w, ni_r;
static uint32_t net_out_drop, net_in_drop;
static uint8_t net_held[NET_PEERS][16];          /* (audio side) the notes each peer holds here */

static int net_push(net_ev_t *q, volatile uint32_t *w, volatile uint32_t *r, const net_ev_t *e)
{
    uint32_t used = *w - *r;
    if (used >= NETQ || (e->type == EV_NOTE_ON && used >= NETQ * 3u / 4u))   /* (room kept for note offs) */
        return -1;
    q[*w % NETQ] = *e;
    RING_PUBLISH();
    (*w)++;
    return 0;
}

static void net_tap(const lm_ev_t *e)            /* audio ISR: a local note, for the network side */
{
    net_ev_t n;
    if (e->src == SRC_NET || e->src == SRC_ECHO || e->type == EV_ALL_OFF)
        return;                                  /* (never a peer's note back to the peers: no loop) */
    n.type = e->type;
    n.note = e->note;
    n.vel = e->vel;
    n.zones = e->zones;
    n.peer = 0xFFu;
    n.answer = 0;
    n.delay_ms = 0;
    if (net_push(net_out_q, &no_w, &no_r, &n))
        net_out_drop++;
}

/* later notes (ECHO, CALL & RESPONSE): a bounded list in audio samples */
#define LATER_N 32u
static struct { uint32_t due; net_ev_t e; uint8_t used; } later[LATER_N];
static uint32_t net_clock;                       /* samples since power-on (keys_block) */

static void net_play(const net_ev_t *e)          /* audio: a peer's note now */
{
    uint32_t p = e->peer < NET_PEERS ? e->peer : 0xFFu;
    if (e->type == EV_NOTE_ON) {
        if (p != 0xFFu) {
            if (net_held[p][e->note >> 3] >> (e->note & 7u) & 1u)
                return;                          /* (it holds it already: a repeated on) */
            net_held[p][e->note >> 3] |= (uint8_t)(1u << (e->note & 7u));
        }
    } else if (e->type == EV_NOTE_OFF && p != 0xFFu) {
        if (!(net_held[p][e->note >> 3] >> (e->note & 7u) & 1u))
            return;                              /* (a note off for a note it does not hold) */
        net_held[p][e->note >> 3] &= (uint8_t)~(1u << (e->note & 7u));
    }
    {
        lm_ev_t v;
        v.type = e->type;
        v.src = p == 0xFFu ? SRC_ECHO : SRC_NET;
        v.note = e->note & 127u;
        v.vel = e->vel & 127u;
        v.key = 0xFFu;
        v.zones = e->zones ? e->zones : ZONE_ALL;
        ev_dispatch(&v);
    }
    if (e->answer) {                             /* (a response: the peer hears it too) */
        net_ev_t a = *e;
        a.answer = 0;
        if (net_push(net_out_q, &no_w, &no_r, &a))
            net_out_drop++;
    }
}

static void net_release_peer(uint32_t p)        /* audio: a peer went away: its notes end */
{
    uint32_t k;
    if (p >= NET_PEERS)
        return;
    for (k = 0; k < 128u; k++)
        if (net_held[p][k >> 3] >> (k & 7u) & 1u) {
            net_ev_t off = {EV_NOTE_OFF, (uint8_t)k, 0, 0, (uint8_t)p, 0, 0};
            net_play(&off);
        }
    for (k = 0; k < LATER_N; k++)                /* (and what it set up for later) */
        if (later[k].used && later[k].e.peer == p)
            later[k].used = 0;
}

static void net_block(uint32_t n)                /* audio ISR, once a block: the peers' notes */
{
    uint32_t k, budget = 16u;
    net_clock += n;
    while (ni_r != ni_w && budget--) {
        net_ev_t e = net_in_q[ni_r % NETQ];
        RING_PUBLISH();
        ni_r++;
        if (e.type == EV_ALL_OFF) {
            net_release_peer(e.peer);
            continue;
        }
        if (e.delay_ms) {
            uint32_t slot;
            for (slot = 0; slot < LATER_N && later[slot].used; slot++)
                ;
            if (slot == LATER_N) {
                net_in_drop++;
                continue;
            }
            later[slot].due = net_clock + (uint32_t)e.delay_ms * (FS / 1000u);
            later[slot].e = e;
            later[slot].e.delay_ms = 0;
            later[slot].used = 1;
            continue;
        }
        net_play(&e);
    }
    for (k = 0; k < LATER_N; k++)                /* (the ones due) */
        if (later[k].used && (int32_t)(net_clock - later[k].due) >= 0) {
            later[k].used = 0;
            net_play(&later[k].e);
        }
}
