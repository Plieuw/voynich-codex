/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2 on the FM-1: the keys and MIDI in, the engine (firmware/codex2) on both cores, the I2S out. Replaces CODEX
 * 1's synth.c, events.c, keys.c and audio.c; the audio interrupt's frame (the half, its copy into the DMA's free half,
 * the load meter) is audio.c's, which runs.
 *
 * A block (CTL frames, audio ISR, core 0): the keys and MIDI's rings -> c2_play_key / c2_midi_byte; the player; the
 * modulation; the block's shared values; the sounding voices split between core 0 and core 1 (every other one); the
 * sum; the MASTER pot. The guard: halves late or the load over 90 %: the voices' budget down; 10 s under 50 %: up. */
#define C2_POOL_ATTR __attribute__((section(".pool")))
#include "../codex2/c2_tables.h"
#include "../codex2/c2.h"
#include "../codex2/c2_voice.c"
#include "../codex2/c2_mod.c"
#include "../codex2/c2_play.c"
#include "../codex2/c2_midi.c"
#include "../codex2/c2_sum.c"

#define KEY_VEL 100u                             /* the keys have no velocity: a fixed one */
#define KB_SILENT 0xFFu
#define C2_BUDGET_FULL 44u                       /* (c2_voice.c's: 8 light voices, 7 heavy; the guard takes it down) */
static volatile uint8_t kb_boot_hold;            /* power-on to the end of the splash (main.c): the keys silent */
static volatile uint8_t keys_panic_req;          /* main loop: let everything go at the next block */
static int16_t ui_scope[256];                    /* the sound for the screen: every fourth left sample (c2_ui.c) */
static volatile uint32_t ui_scope_w;
static uint32_t kb_prev;
static uint8_t kb_note[NKEYS];                   /* the note key k started (whatever the octave is now) */

static void key_out(uint32_t on, uint32_t note)  /* the keys' notes out on USB (and BLE) MIDI, the TX channel */
{
    uint32_t ch = sys.midi_tx & 15u;
    if (!(sys.midi_usb & 2u))
        return;
    if (on)
        midi_out_event(0x09u | (0x90u | ch) << 8 | (note & 127u) << 16 | KEY_VEL << 24);
    else
        midi_out_event(0x08u | (0x80u | ch) << 8 | (note & 127u) << 16);
}

static void keys_all_off(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        if (kb_note[k] != KB_SILENT) {
            key_out(0, kb_note[k]);
            kb_note[k] = KB_SILENT;
        }
    for (k = 0; k < 128u; k++)
        c2_play_key(k, 0, 0);
    if (c2_play_looping())
        c2_play_loop();
    c2_play_sustain(0);
}

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, chg = cur ^ kb_prev, k;
    kb_prev = cur;
    for (k = 0; k < NKEYS && chg; k++) {
        if (!(chg >> k & 1u))
            continue;
        if (cur >> k & 1u) {
            int32_t n = KEY_BASE_NOTE + 12 * sys.octave + (int32_t)k;
            if (kb_boot_hold || n < 0 || n > 127)
                continue;
            kb_note[k] = (uint8_t)n;
            c2_play_key((uint32_t)n, KEY_VEL, 1);
            key_out(1, (uint32_t)n);
            sys.last_note = (uint8_t)n;
        } else if (kb_note[k] != KB_SILENT) {
            c2_play_key(kb_note[k], 0, 0);
            key_out(0, kb_note[k]);
            kb_note[k] = KB_SILENT;
        }
    }
}

static void midi_in_block(void)                  /* the rings (usb.c: USB 1, TRS 2, BLE 3) as bytes, a source each */
{
    if (midi_in_overflow) {                      /* (a broken stream: everything let go) */
        mi_r = mi_w;
        keys_all_off();
        RING_PUBLISH();
        midi_in_overflow = 0;
        return;
    }
    while (mi_r != mi_w) {
        uint32_t pkt = midi_in_q[mi_r % MQ], src = midi_in_source[mi_r % MQ], st = (pkt >> 8) & 0xFFu;
        mi_r++;
        if ((src == 2u && !sys.midi_trs) || (src == 1u && !(sys.midi_usb & 1u)))
            continue;                            /* (that input off) */
        c2_midi_byte(src, (uint8_t)st);
        if (st >= 0xF8u)
            continue;
        if ((st & 0xF0u) == 0xC0u || (st & 0xF0u) == 0xD0u)
            c2_midi_byte(src, (uint8_t)((pkt >> 16) & 0x7Fu));
        else if (st < 0xF0u) {
            c2_midi_byte(src, (uint8_t)((pkt >> 16) & 0x7Fu));
            c2_midi_byte(src, (uint8_t)((pkt >> 24) & 0x7Fu));
        }
    }
    RING_PUBLISH();
}

static void keys_init(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        kb_note[k] = KB_SILENT;
    kb_prev = 0;
}

/* ------------------------------------------------------------------------------------- the voices --- */
static int32_t c1_l[CTL], c1_r[CTL];
static void c1_voices(uint32_t arg)              /* core 1: its voices (the mask in the low byte) */
{
    uint32_t i, n = arg >> 8;
    for (i = 0; i < n; i++)
        c1_l[i] = c1_r[i] = 0;
    c2_render(arg & 0xFFu, c1_l, c1_r, n);
}

static void synth_init(void)                     /* power-on, before the audio (the settings are in c2 already) */
{
    c2.budget = C2_BUDGET_FULL;
    c2_reset();
    c2_sum_reset();
    c2_midi_channel(sys.midi_rx);
    keys_init();
}

static void synth_render(int32_t *out, uint32_t n)
{
    int32_t l[CTL], r[CTL];
    int16_t o[2 * CTL];
    uint32_t k, i, own = 0, other = 0, turn = 0;
    if (keys_panic_req) {
        keys_panic_req = 0;
        keys_all_off();
    }
    keyboard_block();
    midi_in_block();
    c2_midi_block();
    c2_play_block(n);
    c2_mod_block(n);
    c2_block_begin(n);
    for (i = 0; i < n; i++)
        l[i] = r[i] = 0;
    for (k = 0; k < C2_NV; k++)                  /* every other sounding voice to core 1 */
        if (c2.v[k].stage != C2_OFF) {
            if (turn++ & 1u) other |= 1u << k;
            else own |= 1u << k;
        }
    sys.voices = (uint8_t)turn;
#if FELUCCA_CPU2
    if (!other || !C1_ON() || !C1_RUN(c1_voices, other | n << 8)) {
        own |= other;
        other = 0;
    }
#else
    own |= other;
    other = 0;
#endif
    c2_render(own, l, r, n);
#if FELUCCA_CPU2
    if (other) {
        if (C1_WAIT())                           /* (it stopped answering: its voices here) */
            c1_voices(other | n << 8);
        for (i = 0; i < n; i++) {
            l[i] += c1_l[i];
            r[i] += c1_r[i];
        }
    }
#endif
    c2_sum_block(l, r, o, n);
    c2_block_end(n);
    {   /* the MASTER pot (main.c: a square law, 0 .. 4096) */
        int32_t m = sys.master_q12;
        for (i = 0; i < 2u * n; i++)
            out[i] = (o[i] * m) >> 12;
        for (i = 0; i < n; i += 4u)
            ui_scope[ui_scope_w++ & 255u] = o[2u * i];
    }
}

/* ------------------------------------------------------ the audio interrupt (audio.c's frame, unchanged) --- */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define CPU_AVG (4096u / HALF_FRAMES)
#define OUT_SHIFT 7                              /* Q15 -> 24-bit, -6 dBFS ceiling */
static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));
#define DBG_MAGIC 0x44424731u
struct felucca_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage;
    uint32_t prev_stage, prev_rst;
} felucca_dbg __attribute__((section(".noinit")));
static volatile uint32_t t5_nested_ticks;
static uint32_t audio_cpu_rem;
static int32_t arender[HALF_WORDS] __attribute__((aligned(4)));

static void audio_block(int32_t *out, uint32_t n)
{
    synth_render(out, n);
#if FELUCCA_UAC
    uac_tap(out, n);
#endif
}

void fm1_alnk0_irq(void)
{
    uint8_t p;
    uint32_t t0;
    felucca_dbg.in_audio = 1;
    p = fm1_audio_pending();
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us;
        int32_t *o = &abuf[half * HALF_WORDS];
#if FELUCCA_UAC
        uac_render_start();
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL)
            audio_block(arender + 2u * b, CTL);
        if (fm1_audio_free_half() == half) {
            for (b = 0; b < HALF_WORDS; b++)
                o[b] = arender[b] * (1 << OUT_SHIFT);
            fm1_audio_fence();
        }
        fm1_audio_ack_half();
        us = (fm1_ticks() - t0 - t5_nested_ticks) / FM1_TICKS_PER_US;
        {
            uint32_t load = sys.cpu_q8 * (CPU_AVG - 1u) + (us * 256u) / (HALF_FRAMES * 1000000u / FS) + audio_cpu_rem;
            sys.cpu_q8 = load / CPU_AVG;
            audio_cpu_rem = load % CPU_AVG;
        }
        {   /* the guard: the budget down by a light voice at once, back up after ~10 s at ease */
            static uint16_t hot, cool;
            int late = fm1_audio_free_half() != half;
            if (late)
                felucca_dbg.late++;
            if (late || sys.cpu_q8 > 230u) {
                cool = 0;
                if (++hot >= 3u) {
                    hot = 0;
                    if (c2.budget > 12u)
                        c2.budget -= 4u;
                }
            } else {
                hot = 0;
                if (c2.budget < C2_BUDGET_FULL && sys.cpu_q8 < 128u && ++cool >= 3450u) {
                    cool = 0;
                    c2.budget += 4u;
                }
            }
        }
        felucca_dbg.halves++;
        felucca_dbg.last_us = us;
        if (us > felucca_dbg.max_us)
            felucca_dbg.max_us = us;
        felucca_dbg.cpu_q8 = sys.cpu_q8;
    }
    felucca_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}
