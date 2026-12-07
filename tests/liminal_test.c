/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the LIMINAL basis app: the keyboard and MIDI in (keys.c), the event layer (events.c) and the synth
 * (synth.c), the same sources as the firmware. The second core is played by this program: off, run at once, or a
 * real second thread (under ThreadSanitizer: run_tests.sh). Writes build/host/liminal.wav when given a path. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define memset felucca_memset              /* (libc.c's own, beside the host's) */
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct { volatile uint32_t notes, buttons; } fm1_in;

#include "../firmware/src/core.h"

/* the MIDI rings of usb.c */
#define MQ 64u
static uint32_t midi_in_q[MQ];
static uint8_t midi_in_source[MQ];             /* 1 USB, 2 TRS */
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow;
static uint32_t out_log[256], out_n;
static void midi_out_event(uint32_t pkt) { if (out_n < 256u) out_log[out_n++] = pkt; }
static void midi_in(uint32_t src, uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_source[mi_w % MQ] = (uint8_t)src;
    mi_w++;
}

/* the second core: 0 off, 1 run at once, 2 a real thread, 3 it stops answering (core 0 takes its voices back) */
#include <pthread.h>
static int c1_mode;
static void (*c1_fn)(uint32_t);
static uint32_t c1_arg, c1_jobs;
static pthread_t c1_thread;
static void *c1_thread_main(void *p) { (void)p; c1_fn(c1_arg); return 0; }
static int c1_run(void (*fn)(uint32_t), uint32_t arg)
{
    c1_fn = fn;
    c1_arg = arg;
    c1_jobs++;
    if (c1_mode == 1)
        fn(arg);
    else if (c1_mode == 2)
        pthread_create(&c1_thread, 0, c1_thread_main, 0);
    return 1;
}
static int c1_wait(void)
{
    if (c1_mode == 2)
        pthread_join(c1_thread, 0);
    return c1_mode == 3 ? -1 : 0;
}
#define C1_ON() (c1_mode != 0)
#define C1_RUN(fn, arg) c1_run(fn, arg)
#define C1_WAIT() c1_wait()
#include "../firmware/src/synth.c"
#include "../firmware/src/events.c"
#include "../firmware/src/keys.c"

/* SYNAPTIC against a fake peer: its own router (synaptic.c) on the other end of the BLE link */
static uint8_t ble_ready = 1;
uint8_t ble_app_status(void) { return ble_ready ? BLE_APP_ST_READY : BLE_APP_ST_OFF; }
#include "../firmware/src/synaptic.c"
static sn_node_t fake;                           /* the peer */
static uint8_t inbox[16][SN_FRAME_MAX];
static uint32_t inbox_n[16], ib_w, ib_r;
static int fake_got[SN_NTYPES], fake_notes[128];
static int fake_tx(void *ctx, uint32_t link, const uint8_t *b, uint32_t n)
{
    (void)ctx; (void)link;
    if (!ble_ready || ib_w - ib_r >= 16u) return -1;
    memcpy(inbox[ib_w % 16u], b, n);
    inbox_n[ib_w % 16u] = n;
    ib_w++;
    return 0;
}
static void fake_deliver(void *ctx, const sn_frame_t *f, uint32_t peer)
{
    (void)ctx; (void)peer;
    fake_got[f->type]++;
    if (f->type == SN_NOTE_ON) fake_notes[f->p[0]]++;
}
int ble_app_sysex_send(const uint8_t *b, uint32_t n) { if (!ble_ready) return -1; sn_rx(&fake, 0, b, n, fm1_ms); return 0; }
int ble_app_sysex_take(uint8_t *b, uint32_t max)
{
    uint32_t n;
    if (ib_r == ib_w) return 0;
    n = inbox_n[ib_r % 16u];
    memcpy(b, inbox[ib_r % 16u], n < max ? n : max);
    ib_r++;
    return (int)n;
}
#include "../firmware/src/synnet.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("%-66s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t buf[2 * CTL];
static int32_t peak;
static FILE *wav;
static void block(void)                      /* audio.c's audio_block, minus the USB tap */
{
    uint32_t i;
    keys_block();
    synth_render(buf, CTL);
    for (i = 0; i < 2u * CTL; i++) {
        int32_t a = buf[i] < 0 ? -buf[i] : buf[i];
        if (a > peak)
            peak = a;
    }
    if (wav)
        for (i = 0; i < CTL; i++) {
            int16_t s[2] = {(int16_t)buf[2 * i], (int16_t)buf[2 * i + 1]};
            fwrite(s, 2, 2, wav);
        }
}
static uint32_t ms_frac;
static void run_ms(uint32_t ms)
{
    uint32_t n = ms * FS / 1000u / CTL + 1u;
    while (n--) {
        block();
        ms_frac += CTL;                          /* (the clock with the audio; the network side every ms) */
        while (ms_frac >= FS / 1000u) {
            ms_frac -= FS / 1000u;
            fm1_ms++;
            if (syn.send)
                syn_service();
            if (fake.send)
                sn_tick(&fake, fm1_ms);
        }
    }
}
static uint32_t sounding(void) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += voice[i].stage != ST_OFF; return n; }
static uint32_t held(void) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += voice[i].stage == ST_ATK || voice[i].stage == ST_SUS; return n; }
static uint32_t key_of_c4(void) { return 60u - KEY_BASE_NOTE; }
static void reset(void)
{
    synth_kill();
    keys_init();
    fm1_in.notes = 0;
    mi_r = mi_w = 0;
    out_n = 0;
    sys.octave = 0;
    run_ms(5);
}

/* one second of a held note: upward zero crossings */
static uint32_t measure_hz(uint32_t note)
{
    uint32_t frames = 0, cross = 0, i;
    int32_t prev = 0;
    reset();
    synth_note_on(note, 127, ZONE_ALL);
    while (frames < (uint32_t)FS) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++, frames++) {
            if (prev < 0 && buf[2 * i] >= 0)
                cross++;
            prev = buf[2 * i];
        }
    }
    synth_kill();
    return cross;
}

/* a fixed passage, its output hashed: the same on one core, two, a thread, and a core that stops */
static uint64_t passage(int mode, uint32_t ch, uint32_t md)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    c1_mode = mode;
    reset();
    sys.character = (uint8_t)ch;
    sys.mode = (uint8_t)md;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    memset(eco_drift, 0, sizeof eco_drift);
    eco_rnd = 0x1234567u;
    eco_t = 0;
    synth_beat = 0;
    beat_nudge = 0;
    beat_req_seen = beat_req_n;
    for (b = 0; b < 3000u; b++) {
        if (b == 1200u)
            sys.lvl[0] = 110;                    /* (a knob turned while notes sound) */
        if (b % 40u == 0u)
            fm1_in.notes ^= 1u << ((b / 40u * 7u) % NKEYS);
        if (b == 900u)
            midi_in(1, 0x90, 60, 90);
        if (b == 1500u)
            midi_in(2, 0x80, 60, 0);
        keys_block();
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
    }
    fm1_in.notes = 0;
    c1_mode = 0;
    sys.character = 0;
    sys.mode = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    return h;
}

/* RHYTHM: pulses a second (rising edges of the level over a window) */
static uint32_t pulses_per_s(void)
{
    uint32_t b, i, edges = 0, on = 0;
    for (b = 0; b < (uint32_t)FS / CTL; b++) {
        int32_t pk = 0;
        synth_render(buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            pk = buf[i] > pk ? buf[i] : -buf[i] > pk ? -buf[i] : pk;
        if (!on && pk > 2000) { on = 1; edges++; }
        else if (on && pk < 300) on = 0;
    }
    return edges;
}

static void morphic_tests(void)
{
    uint32_t k;
    int32_t lpk, rpk;
    voice_t *v;
    reset();
    sys.character = 3;                           /* PULSE: RHYTHM 70 -> 1/16 at 120 BPM = 8 a second */
    sys.mode = MODE_MATRIX;
    sys.lvl[0] = 30; sys.lvl[1] = 0; sys.lvl[2] = 70; sys.lvl[3] = 64;
    sys.coupling = 0;
    synth_note_on(60, 100, ZONE_ALL);
    k = pulses_per_s();
    check("RHYTHM 70 at 120 BPM: 8 pulses a second (+-1)", k >= 7u && k <= 9u);
    sys.bpm = 60;
    synth_kill();
    synth_note_on(60, 100, ZONE_ALL);
    k = pulses_per_s();
    check("the same at 60 BPM: 4 a second (+-1)", k >= 3u && k <= 5u);
    sys.bpm = 120;
    synth_kill();

    sys.character = 0;                           /* SPACE: 0 all left, 127 all right */
    for (k = 0; k < 2u; k++) {
        uint32_t b, i;
        sys.lvl[3] = k ? 127 : 0;
        synth_kill();
        synth_note_on(60, 127, ZONE_ALL);
        lpk = rpk = 0;
        for (b = 0; b < 200u; b++) {
            synth_render(buf, CTL);
            for (i = 0; i < CTL; i++) {
                if (abs(buf[2 * i]) > lpk) lpk = abs(buf[2 * i]);
                if (abs(buf[2 * i + 1]) > rpk) rpk = abs(buf[2 * i + 1]);
            }
        }
        check(k ? "SPACE 127: on the right only" : "SPACE 0: on the left only",
              k ? rpk > 1000 && lpk < 200 : lpk > 1000 && rpk < 200);
    }
    sys.lvl[3] = 64;
    synth_kill();

    sys.mode = MODE_MATRIX;                      /* MATRIX keeps a note's values; MORPH follows the knob */
    sys.lvl[0] = 20;
    synth_note_on(60, 100, ZONE_ALL);
    sys.lvl[0] = 100;
    run_ms(100);
    v = &voice[0];
    check("MATRIX: a sounding note keeps its TIMBRE when the knob turns", v->dim[D_TIMBRE] == 20);
    sys.mode = MODE_MORPH;
    run_ms(100);
    check("MORPH: it glides to the knob's TIMBRE", v->dim[D_TIMBRE] == 100);
    sys.mode = MODE_MATRIX;
    sys.lvl[0] = 0;
    synth_kill();

    sys.character = 2;                           /* ORGANISM: PITCH -> TIMBRE: a higher note brighter */
    sys.coupling = 127;
    sys.lvl[0] = 50;
    synth_note_on(40, 100, ZONE_ALL);
    synth_note_on(84, 100, ZONE_ALL);
    check("coupling PITCH -> TIMBRE: C6 brighter than E2", voice[1].dim[D_TIMBRE] > voice[0].dim[D_TIMBRE] + 20);
    sys.coupling = 0;
    synth_kill();
    synth_note_on(40, 100, ZONE_ALL);
    synth_note_on(84, 100, ZONE_ALL);
    check("coupling 0: the same TIMBRE for both", voice[1].dim[D_TIMBRE] == voice[0].dim[D_TIMBRE]);
    synth_kill();
    sys.coupling = 100;

    sys.character = 1;                           /* MATRIX's split layout: the keys' DNA */
    keys_init();
    check("split layout: F3 drives TIMBRE, not RHYTHM",
          (key_dna[0] & ZONE_TIMBRE) && !(key_dna[0] & ZONE_RHYTHM));
    check("split layout: G5 drives RHYTHM, not TIMBRE",
          (key_dna[26] & ZONE_RHYTHM) && !(key_dna[26] & ZONE_TIMBRE));
    fm1_in.notes = 1u << 26;
    run_ms(5);
    check("a G5 key: its note pulses (RHYTHM set), its TIMBRE neutral", voice[0].dim[D_RHYTHM] > 0 && voice[0].dim[D_TIMBRE] == 0);
    fm1_in.notes = 0;
    run_ms(5);
    synth_kill();

    sys.character = 6;                           /* RESONANCE, ECOSYSTEM: a new note pulls the others' timbre */
    sys.mode = MODE_ECO;
    for (k = 0; k < 4u; k++)
        sys.lvl[k] = CHARACTERS[6].lvl[k];
    synth_note_on(48, 100, ZONE_ALL);
    run_ms(20);
    sys.lvl[0] = 120;
    synth_note_on(72, 100, ZONE_ALL);
    check("ECOSYSTEM: the new note pulls the sounding one's TIMBRE", voice[0].nudge[D_TIMBRE] > 0);
    {
        int32_t lo = 0, hi = 0;
        for (k = 0; k < 2000u; k++) {
            synth_render(buf, CTL);
            for (uint32_t j = 1; j < ND; j++) {
                if (eco_drift[j] < lo) lo = eco_drift[j];
                if (eco_drift[j] > hi) hi = eco_drift[j];
            }
        }
        check("ECOSYSTEM: the levels drift, within +-24", (lo < 0 || hi > 0) && lo >= -24 && hi <= 24);
    }
    synth_kill();
    sys.character = 0;
    sys.mode = MODE_MATRIX;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    keys_init();
}

static void press(uint32_t k) { fm1_in.notes |= 1u << k; run_ms(5); }
static void lift(uint32_t k) { fm1_in.notes &= ~(1u << k); run_ms(5); }
static void model_tests(void)
{
    uint32_t k;
    reset();
    sys.model = PM_ORBIT;                        /* ORBIT: neighbouring keys a fifth apart */
    run_ms(2);
    press(0); k = sys.last_note; lift(0);
    press(1);
    check("ORBIT: key 0 is F3, key 1 a fifth up (C4)", k == 53u && sys.last_note == 60u);
    lift(1);
    press(2);
    check("... key 2 G3 (folded into the octave)", sys.last_note == 55u);
    lift(2);
    run_ms(500);
    check("... nothing left sounding", held() == 0u);

    sys.model = PM_MYCELIUM;                     /* MYCELIUM: one press, branches later */
    run_ms(2);
    press(7);
    k = sys.ev_count;
    run_ms(1200);
    check("MYCELIUM: one press grows three branches (six more events)", sys.ev_count - k == 6u);
    lift(7);
    run_ms(800);
    check("... and they all end", held() == 0u);

    sys.model = PM_FLUX;                         /* FLUX: one voice, gliding */
    run_ms(2);
    press(7);
    press(12);
    check("FLUX: a second key glides the one voice there (no new note)", held() == 1u && sys.last_note == 65u &&
          voice[0].glide == NOTE_INC[65]);
    run_ms(100);
    check("... the pitch arrives", voice[0].inc == NOTE_INC[65]);
    lift(12);
    check("... letting go glides back to the key still held", held() == 1u && voice[0].note == 60u);
    lift(7);
    check("... the last one ends it", held() == 0u && ev_held[60] == 0u && ev_held[65] == 0u);

    sys.model = PM_TOTEM;                        /* TOTEM: objects that stay */
    run_ms(2);
    press(2); lift(2);
    check("TOTEM: a low key's drone stays after the key is let go", held() == 1u);
    press(12); lift(12);
    {
        uint32_t j, ok = 0;
        for (j = 0; j < NVOICE; j++)
            ok |= voice[j].note == 65u && voice[j].stage != ST_OFF && voice[j].dim[D_RHYTHM] >= 48;
        check("... a middle key's rhythm cell pulses at RHYTHM 0", held() == 2u && ok);
    }
    press(20); lift(20);
    check("... a top key's chord (three notes)", held() == 5u);
    press(2); lift(2);
    check("... pressed again: the drone ends", held() == 4u);
    sys.model = PM_KEYS;
    run_ms(5);
    check("another model: every object ends", held() == 0u);

    sys.character = 3;                           /* the CPU guard: fewer voices allowed, the oldest let go */
    synth_kill();
    for (k = 0; k < 8u; k++)
        midi_in(1, 0x90, 50 + k, 100);
    run_ms(5);
    synth_max = 5;
    run_ms(5);
    check("CPU guard at 5: the three oldest let go", held() == 5u);
    midi_in(1, 0x90, 70, 100);
    run_ms(5);
    check("... a new note takes an old one's voice, still 5", held() == 5u && sys.last_note == 70u);
    synth_max = NVOICE;
    midi_in(1, 0xB0, 123, 0);
    run_ms(1000);
    sys.character = 0;
    reset();
}

static void fake_play(uint32_t type, uint32_t note, uint32_t vel)
{
    uint8_t p[3] = {(uint8_t)note, (uint8_t)vel, ZONE_ALL};
    sn_send(&fake, type, syn.id, p, 3, fm1_ms);
}
static void synaptic_tests(void)
{
    peer_cfg_t *c;
    int k;
    reset();
    syn_init(0x0123);
    sn_init(&fake, 0x0456, 1);
    fake.send = fake_tx;
    fake.deliver = fake_deliver;
    fake.link_up[0] = 1;
    fake.hello[0] = 4; fake.nhello = 1;          /* (it plays DREAM) */
    run_ms(1500);
    k = sn_peer_find(&syn, fake.id);
    check("DUET: the two nodes find each other over the BLE link", k >= 0 && sn_peer_find(&fake, syn.id) >= 0);
    check("... and this one knows what the peer plays (HELLO: DREAM)", k >= 0 && syn.peer[k].caps[0] == 4);
    c = syn_cfg((uint32_t)k);

    memset(fake_got, 0, sizeof fake_got);
    fm1_in.notes = 1u << key_of_c4();
    run_ms(10);
    fm1_in.notes = 0;
    run_ms(10);
    check("a key here: the peer gets its note on and its note off", fake_got[SN_NOTE_ON] == 1 && fake_got[SN_NOTE_OFF] == 1);

    fake_play(SN_NOTE_ON, 72, 100);
    run_ms(10);
    check("the peer's note sounds here (PLAY)", held() == 1u && sys.last_note == 72u);
    memset(fake_got, 0, sizeof fake_got);
    run_ms(10);
    check("... and is never sent back to it (no loop)", fake_got[SN_NOTE_ON] == 0);
    fake_play(SN_NOTE_OFF, 72, 0);
    run_ms(10);
    check("its note off ends it", held() == 0u);

    fake_play(SN_NOTE_ON, 74, 100);
    run_ms(10);
    fake.send = 0;                               /* the peer goes silent (no HELLO, nothing) */
    run_ms(4000);
    check("the peer gone (no HELLO for 3.5 s): forgotten, its note released", sn_peers(&syn) == 0u && held() == 0u);
    fake.send = fake_tx;
    run_ms(1500);
    k = sn_peer_find(&syn, fake.id);
    c = syn_cfg((uint32_t)k);
    check("it comes back: found again", k >= 0);

    c->mode = IM_ECHO;
    synth_kill();
    fake_play(SN_NOTE_ON, 60, 100);
    run_ms(20);
    check("ECHO: the peer's note sounds at once", sys.last_note == 60u);
    run_ms(600);                                 /* (a beat at 120 BPM: 500 ms) */
    check("... and again a beat later, a fifth up", sys.last_note == 67u && held() == 2u);
    fake_play(SN_NOTE_OFF, 60, 0);
    run_ms(600);
    check("... both end when it lets go", held() == 0u);

    c->mode = IM_CALL;
    synth_kill();
    memset(fake_got, 0, sizeof fake_got);
    memset(fake_notes, 0, sizeof fake_notes);
    fake_play(SN_NOTE_ON, 60, 100); run_ms(150); fake_play(SN_NOTE_OFF, 60, 0); run_ms(50);
    fake_play(SN_NOTE_ON, 64, 100); run_ms(150); fake_play(SN_NOTE_OFF, 64, 0); run_ms(50);
    fake_play(SN_NOTE_ON, 67, 100); run_ms(150); fake_play(SN_NOTE_OFF, 67, 0);
    run_ms(300);
    check("CALL: the phrase is heard, not played as it comes", held() == 0u && !fake_got[SN_NOTE_ON]);
    run_ms(1200);
    check("... then answered, mirrored round its first note (C E G -> C G# F)",
          fake_notes[60] == 1 && fake_notes[56] == 1 && fake_notes[53] == 1);
    run_ms(500);
    check("... the answer ends (no note left sounding)", held() == 0u);

    c->mode = IM_MUTATION;
    c->influence = 127;
    sys.lvl[0] = 10;
    {
        uint8_t p[6] = {2, 1, 110, 0, 0, 64};
        sn_send(&fake, SN_LEVELS, syn.id, p, 6, fm1_ms);
        run_ms(5);
        check("MUTATION: the peer's TIMBRE pulls ours towards it", sys.lvl[0] > 10u && sys.lvl[0] < 110u);
        c->mode = IM_GRAFT;
        sys.character = 0;
        sn_send(&fake, SN_LEVELS, syn.id, p, 6, fm1_ms);
        run_ms(5);
        check("GRAFT: its character worn here (ORGANISM)", sys.character == 2u && sys.lvl[0] == 110u);
        c->mode = IM_PLAY;
        run_ms(5);
        check("... and ours back when GRAFT is off", sys.character == 0u && sys.lvl[0] != 110u);
    }

    c->mode = IM_FUSION;                         /* FUSION: into the harmony held here */
    synth_kill();
    midi_in(1, 0x90, 60, 100);                   /* (C and G held here) */
    midi_in(1, 0x90, 67, 100);
    run_ms(5);
    fake_play(SN_NOTE_ON, 63, 100);              /* (the peer plays D#: nearest held pitch class C or G -> ...) */
    run_ms(10);
    check("FUSION: the peer's D#4 joins the C-G held here (moves to C)", sys.last_note == 60u || sys.last_note == 67u);
    fake_play(SN_NOTE_OFF, 63, 0);
    run_ms(10);
    midi_in(1, 0xB0, 123, 0);
    run_ms(10);
    check("... and its note off ends the note it was moved to", held() == 0u);

    c->mode = IM_COLLECTIVE;                     /* COLLECTIVE: this node has the higher ID? the lower leads */
    {
        uint8_t p[3] = {50, 0, 0};               /* (100 BPM, at the beat) */
        sys.bpm = 120;
        sn_send(&fake, SN_BEAT, syn.id, p, 3, fm1_ms);
        run_ms(5);
        check("COLLECTIVE: a peer with a higher ID does not lead this one", sys.bpm == 120u);
        fake.id = 0x0050;                        /* (now the peer's ID is the lowest) */
        run_ms(1500);
        k = sn_peer_find(&syn, fake.id);
        c = syn_cfg((uint32_t)k);
        c->mode = IM_COLLECTIVE;
        {
            uint32_t ph = (synth_beat + 0x40000000u) >> 18;   /* (a quarter beat ahead of ours) */
            uint8_t q[3] = {50, (uint8_t)(ph >> 7), (uint8_t)(ph & 127u)};
            uint32_t before = synth_beat;
            sn_send(&fake, SN_BEAT, syn.id, q, 3, fm1_ms);
            run_ms(5);
            (void)before;
            check("... the lowest ID leads: its tempo taken (100 BPM)", sys.bpm == 100u && syn_led == 1u);
            run_ms(2500);                        /* (an eighth faster than the beat: a quarter beat in ~2 beats) */
            check("... and its beat: the phase correction taken in", beat_nudge == 0 && beat_req_seen == beat_req_n);
        }
        sys.bpm = 120;
        c->mode = IM_PLAY;
    }

    c->recv = SEND_NONE;
    synth_kill();
    fake_play(SN_NOTE_ON, 80, 100);
    run_ms(10);
    check("RECEIVE NONE: the peer's notes are not taken", held() == 0u);
    c->recv = SEND_ALL;
    c->send = SEND_NONE;
    memset(fake_got, 0, sizeof fake_got);
    fm1_in.notes = 1u;
    run_ms(10);
    fm1_in.notes = 0;
    run_ms(10);
    check("SEND NONE: this node's notes stay here", !fake_got[SN_NOTE_ON]);
    c->send = SEND_ALL;

    {   /* a full ring: note ons dropped, note offs still go in */
        net_ev_t on = {EV_NOTE_ON, 50, 100, ZONE_ALL, 0, 0, 0}, off = on;
        uint32_t i, w0;
        off.type = EV_NOTE_OFF;
        for (i = 0; i < NETQ; i++)
            (void)net_push(net_in_q, &ni_w, &ni_r, &on);
        w0 = ni_w;
        check("a full ring: no more note ons, but a note off still goes in",
              net_push(net_in_q, &ni_w, &ni_r, &on) != 0 && net_push(net_in_q, &ni_w, &ni_r, &off) == 0 && ni_w == w0 + 1u);
        run_ms(50);
    }
    keys_panic_req = 1;
    run_ms(5);
    fake.send = 0;
    syn.send = 0;
    synth_kill();
}

/* VOYNICH CODEX: the folios' oscillators. A held C4 per folio: sounding, within range, and doing what its page says */
static uint32_t folio_xings;                     /* (upward zero crossings in the last window) */
static uint32_t folio_peak;                      /* (the largest sample in the last window) */
static int64_t folio_window(uint32_t blocks)     /* first-difference energy x 1000 / energy: how bright */
{
    int64_t d = 0, e = 0;
    int32_t prev = 0;
    uint32_t b, i;
    folio_xings = 0;
    folio_peak = 0;
    for (b = 0; b < blocks; b++) {
        synth_render(buf, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t x = buf[2 * i] + buf[2 * i + 1];
            folio_peak = (uint32_t)(x < 0 ? -x : x) > folio_peak ? (uint32_t)(x < 0 ? -x : x) : folio_peak;
            if (prev < 0 && x >= 0)
                folio_xings++;
            d += x - prev < 0 ? prev - x : x - prev;
            e += x < 0 ? -x : x;
            prev = x;
        }
    }
    return e ? d * 1000 / e : -1;
}
static void folio_start(uint32_t ch, uint32_t timbre, uint32_t motion)
{
    uint32_t b;
    reset();
    sys.character = (uint8_t)ch;
    sys.mode = MODE_MATRIX;
    for (b = 0; b < 4u; b++)
        sys.lvl[b] = CHARACTERS[ch].lvl[b];
    sys.lvl[0] = (uint8_t)timbre;
    sys.lvl[1] = (uint8_t)motion;
    sys.coupling = 0;
    synth_note_on(60, 127, ZONE_ALL);
}
static void folio_body(uint32_t ch, uint32_t size, uint32_t thick, uint32_t mer, uint32_t tens)
{
    folio_start(ch, size, thick);
    synth_kill();
    sys.lvl[2] = (uint8_t)mer;
    sys.lvl[3] = (uint8_t)tens;
    synth_note_on(60, 127, ZONE_ALL);
}
static void folio_end(void)
{
    synth_kill();
    sys.character = 0;
    sys.mode = 0;
    sys.lvl[0] = sys.lvl[1] = sys.lvl[2] = 0;
    sys.lvl[3] = 64;
    sys.coupling = 100;
}
static void folio_tests(void)
{
    uint32_t ch, folios = 0, t, ok;
    uint8_t cp = sys.coupling;
    int64_t a, b2;
    for (ch = 0; ch < NCHAR; ch++)
        folios += CHARACTERS[ch].osc != OSC_PM;
    check("VOYNICH CODEX: four folios, the first plays when nothing is saved",
          folios == 4u && CHARACTERS[CHAR_BOOT].osc == OSC_HERBARIUM);
    ok = 1;
    for (ch = 0; ch < NCHAR; ch++) {             /* every folio: a held C4 sounds, never at the rail */
        if (CHARACTERS[ch].osc == OSC_PM)
            continue;
        for (t = 0; t < 128u; t += 127u) {
            peak = 0;
            folio_start(ch, t, 127);
            a = folio_window(3000);
            {
                uint32_t pk = folio_peak;
                if (folio_xings < 30u || pk < 500u || a < 0) {
                    printf("  (%s TIMBRE %u: %u crossings, peak %u)\n", CHARACTERS[ch].name, t, folio_xings, pk);
                    ok = 0;
                }
            }
            folio_end();
        }
    }
    check("every folio, TIMBRE 0 and 127: a held note sounds for 2 s", ok);
    {   /* HERBARIUM: the sequence grows from what is played and steps on the tempo */
        uint8_t bpm = sys.bpm;
        uint32_t seen[4] = {0}, nd = 0, j, e;
        folio_start(CHAR_BOOT, 100, 0);
        check("HERBARIUM: nothing played yet: the harmonic series (spacing 1)", blk.herb_spacing == 4096);
        synth_kill();
        sys.bpm = 120;
        midi_in(1, 0x90, 48, 127); midi_in(1, 0x90, 55, 90); midi_in(1, 0x90, 60, 60); midi_in(1, 0x90, 64, 30);
        run_ms(2);
        check("HERBARIUM: four notes played: the sequence holds them", herb_n == 4u);
        for (e = 0; e < 16u; e++) {              /* 16 eighths at 120 BPM: 4 s */
            run_ms(250);
            for (j = 0; j < nd && seen[j] != (uint32_t)blk.herb_spacing; j++) {}
            if (j == nd && nd < 4u)
                seen[nd++] = (uint32_t)blk.herb_spacing;
        }
        check("HERBARIUM: it steps through the four intervals (C, G, C, E over C3)", nd == 4u);
        {   /* the step in eighths: count the changes of spacing over 2 s at 120 BPM (8 eighths) */
            uint32_t ch2 = 0, b; int32_t last = blk.herb_spacing;
            for (b = 0; b < 2u * FS / CTL; b++) {
                block();
                ch2 += blk.herb_spacing != last;
                last = blk.herb_spacing;
            }
            check("HERBARIUM: a step every eighth of the tempo (6..8 changes in 2 s)", ch2 >= 6u && ch2 <= 8u);
        }
        midi_in(1, 0x80, 48, 0); midi_in(1, 0x80, 55, 0); midi_in(1, 0x80, 60, 0); midi_in(1, 0x80, 64, 0);
        run_ms(5);
        sys.bpm = bpm;
        folio_end();
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_ASTRA; ch++) {}
    {   /* ASTRA: from entropy to harmony. The self-similarity a note period apart (A4: 100.3 samples) */
        static int32_t mono[8192];
        int64_t corr[3];
        uint32_t e, k, i, xs;
        static const uint32_t ENT[3] = {0, 64, 127};
        for (e = 0; e < 3u; e++) {
            int64_t num = 0, den = 0;
            folio_start(ch, ENT[e], 0);
            synth_kill();
            synth_note_on(69, 127, ZONE_ALL);
            folio_window(300);
            for (k = 0; k < 8192u / CTL; k++) {
                synth_render(buf, CTL);
                for (i = 0; i < CTL; i++)
                    mono[k * CTL + i] = buf[2 * i] + buf[2 * i + 1];
            }
            for (i = 0; i + 100u < 8192u; i++) {
                num += (int64_t)mono[i] * mono[i + 100u];
                den += (int64_t)mono[i] * mono[i];
            }
            corr[e] = den ? num * 1000 / den : 0;
            if (e == 0u) {
                for (i = 1, xs = 0; i < 8192u; i++)
                    xs += mono[i - 1] < 0 && mono[i] >= 0;
                check("ASTRA: ENTROPY 0 is the note (A4: ~82 periods in 8192 samples)", xs >= 80u && xs <= 84u);
            }
            folio_end();
        }
        check("ASTRA: ENTROPY 0 a clean wave (a period apart alike), 127 noise", corr[0] > 900 && corr[2] < 300);
        check("ASTRA: the descent is gradual (64 between the two)", corr[1] < corr[0] && corr[1] > corr[2]);
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_ROSETTA; ch++) {}
    {   /* ROSETTA: the string. Each mode's strength from the block's amplitudes (the knobs' effect, exactly) */
        osc_t o;
        voice_t vv;
        uint32_t ci, st, n, okn = 1, ok_odd = 1, ok_even = 1, ok3 = 1;
        int32_t pn, err = 0;
        memset(&vv, 0, sizeof vv);
        sys.character = (uint8_t)ch;
        synth_settle();
        vv.inc = NOTE_INC[48];
        vv.note = 48;
        for (n = 0; n < STR_MODES; n++)
            vv.mdec[n] = 32767;
        vv.dim[D_TIMBRE] = 127 * 11 / 22 + 1;    /* POSITION 12/24: the middle */
        vv.dim[D_MOTION] = 64;
        ci = vv.inc; st = 0;
        osc_setup(&vv, &o, &ci, &pn, &st);
        check("ROSETTA: POSITION reads k/24 (the middle: 12/24)", rosetta_pos(vv.dim[D_TIMBRE]) == 12u);
        for (n = 1; n < STR_MODES; n += 2)       /* harmonics 2, 4, 6 ...: a node in the middle */
            okn &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: struck in the middle, the even harmonics are silent", okn && o.mamp[0] > 4000);
        vv.dim[D_TIMBRE] = 127 * 7 / 22 + 1;     /* 8/24 = 1/3: every third harmonic silent */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 2; n < STR_MODES; n += 3)
            ok3 &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: struck at 8/24 (a third), every third harmonic is silent", rosetta_pos(vv.dim[D_TIMBRE]) == 8u && ok3);
        vv.dim[D_TIMBRE] = 23; vv.dim[D_MOTION] = 127;   /* the mirror, same way: odd harmonics only */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 1; n < STR_MODES; n += 2)
            ok_odd &= o.mamp[n] > -40 && o.mamp[n] < 40;
        vv.dim[D_MOTION] = 0;                    /* the opposite way: even harmonics only */
        osc_setup(&vv, &o, &ci, &pn, &st);
        for (n = 0; n < STR_MODES; n += 2)
            ok_even &= o.mamp[n] > -40 && o.mamp[n] < 40;
        check("ROSETTA: MIRROR 127 leaves the odd harmonics, 0 the even ones", ok_odd && ok_even && o.mamp[1] > 1000);
        {   /* the recursion against the table: all 24 harmonics of a low note, a whole period */
            uint32_t ph;
            for (ph = 0; ph < 0xFF000000u; ph += 0x00800000u) {
                int32_t s1 = sine_at(ph), c2 = sine_at(ph + 0x40000000u), sp = 0, sn = s1, t;
                for (n = 0; n < STR_MODES; n++) {
                    int32_t d = sn - sine_at(ph * (n + 1u));
                    err = d < 0 ? (-d > err ? -d : err) : (d > err ? d : err);
                    t = ((c2 * sn + 8192) >> 14) - sp;
                    sp = sn;
                    sn = clamp(t, -32767, 32767);
                }
            }
            check("ROSETTA: the modes' recursion stays within 5 % of the true harmonics", err < 1640);
        }
    }
    {   /* the string rings and dies away; PLUCK strikes it again on the tempo */
        int64_t e1, e2, e3;
        uint8_t bpm = sys.bpm;
        sys.bpm = 120;
        folio_start(ch, 23, 64);
        folio_window(100);
        e1 = 0; folio_window(400); e1 = folio_peak;
        folio_window(2400);
        e2 = 0; folio_window(400); e2 = folio_peak;
        check("ROSETTA: a struck string dies away (2 s later quieter)", e2 < e1 / 2);
        synth_kill();
        sys.lvl[2] = 127;                        /* PLUCK at its fastest */
        synth_note_on(60, 127, ZONE_ALL);
        folio_window(2500);
        e3 = 0; folio_window(400); e3 = folio_peak;
        check("ROSETTA: PLUCK strikes it again on the tempo (2 s later as strong)", e3 > e1 * 3 / 4);
        sys.bpm = bpm;
        folio_end();
    }
    for (ch = 0; ch < NCHAR && CHARACTERS[ch].osc != OSC_BALNEA; ch++) {}
    {   /* BALNEA: the body */
        osc_t o;
        voice_t vv;
        uint32_t ph, beats, edges = 0, on = 0, bb, i;
        int32_t err = 0, terr = 0;
        uint8_t bpm = sys.bpm;
        memset(&vv, 0, sizeof vv);
        sys.character = (uint8_t)ch;
        synth_settle();
        vv.inc = NOTE_INC[60];
        vv.dim[D_TIMBRE] = 64; vv.dim[D_RHYTHM] = 0; vv.dim[D_SPACE] = 0;
        {
            uint32_t ci = vv.inc, st; int32_t pn;
            vv.dim[D_MOTION] = 127;              /* THICK 127: a sine */
            osc_setup(&vv, &o, &ci, &pn, &st);
            for (i = 0, ph = 0; i < 256u; i++, ph += 0x01000000u) {
                int32_t d = body_wave(ph, &o) - sine_at(ph - 0x40000000u);   /* (the triangle starts at its low) */
                err = d < 0 ? -d > err ? -d : err : d > err ? d : err;
            }
            vv.dim[D_MOTION] = 64;               /* THICK 64: the triangle, straight */
            osc_setup(&vv, &o, &ci, &pn, &st);
            for (i = 0, ph = 0; i < 256u; i++, ph += 0x01000000u) {
                int32_t u = (int32_t)(ph >> 16), tri = u < 32768 ? -32767 + u * 2 : 32767 - (u - 32768) * 2, d;
                d = body_wave(ph, &o) - tri;
                terr = d < 0 ? -d > terr ? -d : terr : d > terr ? d : terr;
            }
        }
        check("BALNEA: THICK 127 is a sine, 64 a triangle (the morph's ends, within 1 %)", err < 330 && terr < 330);
        sys.bpm = 120;                           /* the heart: lub-dub on every beat */
        synth_kill();
        synth_beat = 0;
        for (bb = 0; bb < 2u * FS / CTL; bb++) {
            synth_render(buf, CTL);
            if (!on && blk.heart > 16000) { on = 1; edges++; }
            else if (on && blk.heart < 2000) on = 0;
        }
        beats = beat_count;
        check("BALNEA: the heart beats lub-dub on the tempo (120 BPM: 4 beats, 8 pulses in 2 s)", edges == 8u && beats >= 3u && beats <= 4u);
        sys.bpm = bpm;
        folio_body(ch, 64, 127, 0, 0);           /* THICK 127 (sine) against THICK 0 (saw): the saw brighter */
        folio_window(200);
        a = folio_window(800);
        folio_end();
        folio_body(ch, 64, 0, 0, 0);
        folio_window(200);
        b2 = folio_window(800);
        folio_end();
        check("BALNEA: thinner is brighter (THICK 0 against 127)", b2 > a + 10);
        {   /* MERIDIAN 127: the sound travels left and right over four beats; 0: it stays */
            int64_t lr[2][2];
            uint32_t mm;
            for (mm = 0; mm < 2u; mm++) {
                int64_t lo = 1LL << 40, hi = -(1LL << 40);
                folio_body(ch, 64, 64, mm ? 127u : 0u, 40);
                for (bb = 0; bb < 16u; bb++) {   /* 16 windows of 1/8 s over two seconds */
                    int64_t l = 0, r = 0, q;
                    for (i = 0; i < FS / 8u / CTL; i++) {
                        uint32_t j;
                        synth_render(buf, CTL);
                        for (j = 0; j < CTL; j++) {
                            l += buf[2 * j] < 0 ? -buf[2 * j] : buf[2 * j];
                            r += buf[2 * j + 1] < 0 ? -buf[2 * j + 1] : buf[2 * j + 1];
                        }
                    }
                    q = (r - l) * 1000 / (l + r + 1);
                    lo = q < lo ? q : lo;
                    hi = q > hi ? q : hi;
                }
                lr[mm][0] = lo;
                lr[mm][1] = hi;
                folio_end();
            }
            check("BALNEA: MERIDIAN moves the sound through the body (left/right), 0 keeps it",
                  lr[1][1] - lr[1][0] > 300 && lr[0][1] - lr[0][0] < 30);
        }
        folio_body(ch, 127, 64, 127, 127);       /* the largest body, tensed: bounded */
        synth_note_on(36, 127, ZONE_ALL); synth_note_on(84, 127, ZONE_ALL);
        folio_window(2000);
        {
            uint32_t k, j, in = 1;
            for (k = 0; k < NVOICE; k++)
                for (j = 0; j < BODY_AP; j++)
                    in &= voice[k].apy[j] > -BODY_AP_MAX && voice[k].apy[j] < BODY_AP_MAX;
            check("BALNEA: all at full (size, tension, meridian, three notes): the all-passes stay bounded", in);
        }
        folio_end();
    }
    sys.coupling = cp;
}

int main(int argc, char **argv)
{
    uint32_t k, hz;
    if (argc > 1)
        wav = fopen(argv[1], "wb");
    if (wav) {                                   /* (a WAV header for 2 x 16 bit; sizes left open) */
        static const uint8_t H[44] = {'R','I','F','F',0xFF,0xFF,0xFF,0x7F,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,
                                      0x5C,0xAC,0,0,0x70,0xB1,2,0,4,0,16,0,'d','a','t','a',0xFF,0xFF,0xFF,0x7F};
        fwrite(H, 1, 44, wav);
    }
    sys.master_q12 = 4096;
    c1_mode = 1;

    reset();
    fm1_in.notes = 1u << key_of_c4();
    run_ms(10);
    check("a key plays a voice", held() == 1u && sys.last_note == 60u);
    check("its note on goes out on USB MIDI (ch 1, vel 100)", out_n == 1u && out_log[0] == (0x09u | 0x90u << 8 | 60u << 16 | 100u << 24));
    fm1_in.notes = 0;
    run_ms(10);
    check("letting go releases it, its note off goes out", held() == 0u && out_n == 2u && ((out_log[1] >> 8) & 0xF0u) == 0x80u);
    run_ms(1000);
    check("the release ends", sounding() == 0u);

    reset();
    sys.octave = 2;
    fm1_in.notes = 1u << key_of_c4();
    run_ms(5);
    sys.octave = -1;                             /* (changed while held) */
    fm1_in.notes = 0;
    run_ms(5);
    check("OCT +2: C6; the octave changed under the key leaves nothing hanging", sys.last_note == 84u && held() == 0u);

    reset();
    midi_in(1, 0x90, 64, 80);
    run_ms(2);
    check("USB MIDI note on plays", held() == 1u && sys.last_note == 64u && sys.last_vel == 80u);
    midi_in(2, 0x90, 64, 0);
    run_ms(2);
    check("TRS note on with velocity 0 is a note off", held() == 0u);
    midi_in(3, 0x90, 67, 90);
    run_ms(2);
    check("BLE MIDI (source 3) note on plays", held() == 1u && sys.last_note == 67u);
    midi_in(3, 0x80, 67, 0);
    run_ms(2);
    check("its note off ends it", held() == 0u);

    reset();
    fm1_in.notes = 1u << key_of_c4();            /* the key and MIDI on the same note: one voice, held till the last */
    midi_in(1, 0x90, 60, 100);
    run_ms(3);
    check("a key and MIDI on one note: one voice", held() == 1u);
    fm1_in.notes = 0;
    run_ms(3);
    check("the key let go, MIDI still holds it", held() == 1u);
    midi_in(1, 0x80, 60, 0);
    run_ms(3);
    check("MIDI's off ends it", held() == 0u);
    midi_in(1, 0x80, 60, 0);
    run_ms(3);
    check("a stray note off does nothing", held() == 0u && ev_held[60] == 0u);

    reset();
    for (k = 0; k < 12u; k++)
        midi_in(1, 0x90, 48 + k, 100);
    run_ms(3);
    check("12 notes on 8 voices: 8 sound, the newest", held() == NVOICE && sys.last_note == 59u);
    midi_in(1, 0xB0, 123, 0);
    run_ms(3);
    check("CC 123 releases everything", held() == 0u);

    reset();
    for (k = 0; k < 12u; k++)
        midi_in(1, 0x90, 48 + k, 127);
    run_ms(2);
    keys_panic_req = 1;
    run_ms(3);
    check("keys_panic_req releases everything", held() == 0u);

    reset();
    sys.midi_rx = 3;
    midi_in(1, 0x90, 60, 100);
    midi_in(1, 0x92, 62, 100);
    run_ms(3);
    check("RX channel 3: channel 1 ignored, channel 3 plays", held() == 1u && sys.last_note == 62u);
    sys.midi_rx = 0;

    reset();
    kb_boot_hold = 1;
    fm1_in.notes = 1u;
    run_ms(3);
    check("keys silent under the splash", held() == 0u && out_n == 0u);
    kb_boot_hold = 0;
    fm1_in.notes = 0;

    for (k = 0; k < 2u; k++) {
        hz = measure_hz(k ? 81u : 69u);
        check(k ? "A5 sounds at 880 Hz (+-1)" : "A4 sounds at 440 Hz (+-1)", abs((int)hz - (k ? 880 : 440)) <= 1);
    }

    reset();
    peak = 0;
    for (k = 0; k < NVOICE; k++)
        midi_in(1, 0x90, 40 + 5 * k, 127);
    run_ms(500);
    check("8 voices at full level stay in range", peak <= 32767);
    midi_in(1, 0xB0, 123, 0);
    run_ms(1000);

    {
        uint32_t ch, md, same = 1, same_thr = 1, same_gone = 1, inrange = 1;
        for (ch = 0; ch < NCHAR; ch++)
            for (md = 0; md < NMODES; md++) {
                uint64_t one, two, thr, gone;
                peak = 0;
                one = passage(0, ch, md);
                inrange &= peak <= 32767;
                two = passage(1, ch, md);
                thr = passage(2, ch, md);
                gone = passage(3, ch, md);
                if (one != two || one != thr || one != gone)
                    printf("  (%s %s differs)\n", CHARACTERS[ch].name, MODE_NAME[md]);
                same &= one == two;
                same_thr &= one == thr;
                same_gone &= one == gone;
            }
        check("every character x mode: two cores bit for bit one core's", same);
        check("every character x mode: core 1 as a real thread, the same", same_thr);
        check("every character x mode: core 1 stops answering, the same", same_gone);
        check("every character x mode: in range", inrange);
    }
    morphic_tests();
    model_tests();
    synaptic_tests();
    folio_tests();
    c1_jobs = 0;
    c1_mode = 1;
    reset();
    midi_in(1, 0x90, 60, 100);
    midi_in(1, 0x90, 64, 100);
    run_ms(10);
    check("two voices sounding: core 1 gets a job each block", c1_jobs > 0u && c1_blocks > 0u);
    synth_kill();

    if (wav)
        fclose(wav);
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
