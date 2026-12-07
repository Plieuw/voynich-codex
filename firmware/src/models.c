/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL: the play models (the first design document: "Speelmodellen"; HOME + PRESETS). What a key press means
 * before it becomes events (events.c). MIDI notes in are not touched by them: they play as they come.
 *
 *   KEYS      a piano keyboard: the key is the note
 *   ORBIT     the circle of fifths: neighbouring keys are a fifth apart (folded into each octave), so every pair of
 *             adjacent keys is consonant; the keyboard walks harmonic space instead of the chromatic line
 *   MYCELIUM  a note grows: each press sends out branches (a third, then a fifth over it, ...) that sound a step of the
 *             beat later, softer and shorter, up to three deep: a network of events from one touch
 *   FLUX      one continuous voice: a new key glides the sounding note there (no new attack); letting go glides back
 *             to the key still held, the last one ends it
 *   TOTEM     keys are objects that stay: a press starts one, the next press of that key ends it. Low keys (F3..C#4) a
 *             drone, middle keys (D4..A#4) a rhythm cell (the note pulses even at RHYTHM 0), top keys (B4..G5) a chord
 *
 * Audio ISR only (keyboard_block). Every note started here is ended here: model_reset ends them all. */
enum { PM_KEYS, PM_ORBIT, PM_MYCELIUM, PM_FLUX, PM_TOTEM, NPM };
static const char *const PM_NAME[NPM] = {"KEYS", "ORBIT", "MYCELIUM", "FLUX", "TOTEM"};
#define ZONE_PULSE 0x80u                         /* (zones flag: the note pulses even with RHYTHM at 0: synth.c) */

static uint8_t kb_note[NKEYS];                   /* the note key k started (KB_SILENT: none) */
static uint8_t kb_ch[NKEYS];                     /* the MIDI channel its note on went out on (its off: the same) */
static uint8_t totem_on[NKEYS], totem_n[NKEYS], totem_note[NKEYS][3];
static uint8_t flux_stack[8], flux_n, flux_sounding = KB_SILENT;
static uint8_t pm_was = PM_KEYS;
static uint32_t myc_rnd = 0x2468ACEu;

static void key_out(uint32_t on, uint32_t note, uint32_t ch)   /* the keys' notes to USB (and BLE) MIDI */
{
    if (on) {
        if (sys.midi_usb & 2u)
            midi_out_event(0x09u | (0x90u | ch) << 8 | (note & 127u) << 16 | KEY_VEL << 24);
    } else
        midi_out_event(0x08u | (0x80u | ch) << 8 | (note & 127u) << 16);
}

static int32_t key_note(uint32_t k)              /* the note a key plays in the model (KEYS, ORBIT) */
{
    int32_t base = KEY_BASE_NOTE + 12 * sys.octave;
    if (sys.model == PM_ORBIT)                   /* F, C, G, D, A, E, B, F#, ... folded into the key's octave */
        return base + 12 * (int32_t)(k / 12u) + (int32_t)((k % 12u) * 7u % 12u);
    return base + (int32_t)k;
}

static void note_on_key(uint32_t note, uint32_t vel, uint32_t k, uint32_t zones_extra)
{
    lm_ev_t e;
    if (key_dna_char != sys.character && sys.character < NCHAR)
        key_dna_load(sys.character);
    e.type = EV_NOTE_ON;
    e.src = SRC_KEY;
    e.note = (uint8_t)(note & 127u);
    e.vel = (uint8_t)vel;
    e.key = (uint8_t)k;
    e.zones = (uint8_t)((k < NKEYS ? key_dna[k] : ZONE_ALL) | zones_extra);
    ev_dispatch(&e);
}

static void later_note(uint32_t note, uint32_t vel, uint32_t on_ms, uint32_t len_ms)
{
    net_ev_t on = {EV_NOTE_ON, (uint8_t)note, (uint8_t)vel, ZONE_ALL, 0xFFu, 0, 0}, off = on;
    uint32_t k, put = 0;
    off.type = EV_NOTE_OFF;
    off.vel = 0;
    for (k = 0; k < LATER_N && put < 2u; k++)    /* (two free slots, or nothing: never an on without its off) */
        put += !later[k].used;
    if (put < 2u)
        return;
    for (k = 0, put = 0; k < LATER_N && put < 2u; k++)
        if (!later[k].used) {
            later[k].used = 1;
            later[k].e = put ? off : on;
            later[k].due = net_clock + (put ? on_ms + len_ms : on_ms) * (FS / 1000u);
            put++;
        }
}

static void model_reset(void)                    /* everything the models hold ends */
{
    uint32_t k, j;
    for (k = 0; k < NKEYS; k++) {
        if (kb_note[k] != KB_SILENT) {
            ev_note(EV_NOTE_OFF, SRC_KEY, kb_note[k], 0, k);
            key_out(0, kb_note[k], kb_ch[k]);
            kb_note[k] = KB_SILENT;
        }
        if (totem_on[k]) {
            for (j = 0; j < totem_n[k]; j++) {
                ev_note(EV_NOTE_OFF, SRC_KEY, totem_note[k][j], 0, k);
                key_out(0, totem_note[k][j], sys.midi_tx & 15u);
            }
            totem_on[k] = 0;
        }
    }
    for (k = 0; k < LATER_N; k++)                /* (MYCELIUM's branches not yet grown: an on dropped, an off whose
                                                  * on already sounded played now, never left out) */
        if (later[k].used && later[k].e.peer == 0xFFu) {
            later[k].used = 0;
            if (later[k].e.type == EV_NOTE_OFF)
                net_play(&later[k].e);
        }
    if (flux_sounding != KB_SILENT) {
        ev_note(EV_NOTE_OFF, SRC_KEY, flux_sounding, 0, 0xFFu);
        key_out(0, flux_sounding, sys.midi_tx & 15u);
    }
    flux_n = 0;
    flux_sounding = KB_SILENT;
}

static void model_down(uint32_t k)
{
    int32_t n = key_note(k);
    uint32_t ch = sys.midi_tx & 15u;
    if (n < 0 || n > 127)
        return;
    switch (sys.model) {
    case PM_FLUX:
        if (flux_n < 8u)
            flux_stack[flux_n++] = (uint8_t)k;
        if (flux_sounding != KB_SILENT && ev_held[flux_sounding] == 1u && !ev_held[n] &&
            synth_glide(flux_sounding, (uint32_t)n)) {
            ev_held[flux_sounding] = 0;          /* (the one voice moves: the bookkeeping with it) */
            ev_held[n] = 1;
            key_out(0, flux_sounding, ch);
        } else {                                 /* (no glide possible: the old note ends, the new one starts) */
            if (flux_sounding != KB_SILENT) {
                ev_note(EV_NOTE_OFF, SRC_KEY, flux_sounding, 0, k);
                key_out(0, flux_sounding, ch);
            }
            note_on_key((uint32_t)n, KEY_VEL, k, 0);
        }
        flux_sounding = (uint8_t)n;
        key_out(1, (uint32_t)n, ch);
        break;
    case PM_TOTEM:
        if (totem_on[k]) {                       /* the object ends */
            uint32_t j;
            for (j = 0; j < totem_n[k]; j++) {
                ev_note(EV_NOTE_OFF, SRC_KEY, totem_note[k][j], 0, k);
                key_out(0, totem_note[k][j], ch);
            }
            totem_on[k] = 0;
            break;
        }
        totem_on[k] = 1;
        totem_n[k] = 1;
        totem_note[k][0] = (uint8_t)n;
        if (k >= 18u) {                          /* a chord: the triad on it (major; minor on the black keys) */
            uint32_t m = (uint32_t)n % 12u, minor = m == 1u || m == 3u || m == 6u || m == 8u || m == 10u;
            totem_note[k][1] = (uint8_t)clamp(n + (minor ? 3 : 4), 0, 127);
            totem_note[k][2] = (uint8_t)clamp(n + 7, 0, 127);
            totem_n[k] = 3;
        }
        {
            uint32_t j;
            for (j = 0; j < totem_n[k]; j++) {
                note_on_key(totem_note[k][j], KEY_VEL, k, k >= 9u && k < 18u ? ZONE_PULSE : 0u);
                key_out(1, totem_note[k][j], ch);
            }
        }
        break;
    default:                                     /* KEYS, ORBIT, MYCELIUM */
        kb_note[k] = (uint8_t)n;
        kb_ch[k] = (uint8_t)ch;
        note_on_key((uint32_t)n, KEY_VEL, k, 0);
        key_out(1, (uint32_t)n, ch);
        if (sys.model == PM_MYCELIUM) {          /* branches: thirds and fifths, a step of the beat apart */
            uint32_t step = 15000u / (sys.bpm ? sys.bpm : 120u), d, at = 0, v = KEY_VEL;   /* (1/16 of a beat x 4: 1/8) */
            int32_t m = n;
            for (d = 0; d < 3u; d++) {
                uint32_t r = (myc_rnd = myc_rnd * 1664525u + 1013904223u) >> 28;
                m += r < 6u ? 4 : r < 11u ? 3 : 7;      /* (a major third, a minor third, a fifth) */
                if (m > 108)
                    m -= 24;
                at += step * (1u + (r & 1u));
                v = v * 2u / 3u;
                later_note((uint32_t)m, v, at, step);
            }
        }
        break;
    }
}

static void model_up(uint32_t k)
{
    uint32_t ch = sys.midi_tx & 15u;
    if (sys.model == PM_FLUX) {
        uint32_t i, j;
        for (i = j = 0; i < flux_n; i++)         /* (out of the stack) */
            if (flux_stack[i] != k)
                flux_stack[j++] = flux_stack[i];
        flux_n = (uint8_t)j;
        if (flux_sounding == KB_SILENT)
            return;
        if (flux_n) {                            /* back to the last key still held */
            int32_t n = key_note(flux_stack[flux_n - 1u]);
            if (n >= 0 && n <= 127 && (uint32_t)n != flux_sounding && ev_held[flux_sounding] == 1u && !ev_held[n] &&
                synth_glide(flux_sounding, (uint32_t)n)) {
                key_out(0, flux_sounding, ch);
                ev_held[flux_sounding] = 0;
                ev_held[n] = 1;
                flux_sounding = (uint8_t)n;
                key_out(1, (uint32_t)n, ch);
            }
            return;
        }
        ev_note(EV_NOTE_OFF, SRC_KEY, flux_sounding, 0, k);
        key_out(0, flux_sounding, ch);
        flux_sounding = KB_SILENT;
        return;
    }
    if (sys.model == PM_TOTEM)
        return;                                  /* (objects stay until pressed again) */
    if (kb_note[k] != KB_SILENT) {
        ev_note(EV_NOTE_OFF, SRC_KEY, kb_note[k], 0, k);
        key_out(0, kb_note[k], kb_ch[k]);
        kb_note[k] = KB_SILENT;
    }
}

static void model_follow(void)                   /* the model changed: what the old one held ends */
{
    if (sys.model != pm_was) {
        model_reset();
        pm_was = sys.model;
    }
}
