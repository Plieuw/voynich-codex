/* SPDX-License-Identifier: GPL-3.0-only */
/* The screen without the hardware: firmware/src/ui.c and gfx.c (the real drawing code) into a 240 x 240 framebuffer,
 * with the synth sounding. Writes one PPM per view into the folder given (tests/run_tests.sh makes PNGs of them) and
 * checks that nothing is drawn off the screen and that the settings survive a save and a load.
 * (The LCD, input and flash shims after HAWK CHUA's tests/ui_shot.c.) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp

static uint16_t fb[240 * 240];
static int off_screen;
static void lcd_sync(void) {}
static void lcd_wake_now(void) {}
static uint8_t lcd_fresh = 1;
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    lcd_fresh = 1;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    if (x + w > 240u || y + h > 240u)
        off_screen++;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u)
                fb[(y + j) * 240u + x + i] = (uint16_t)(px[j * w + i] >> 8 | px[j * w + i] << 8);
}
#include "../firmware/src/gfx.c"

#define FELUCCA_VERSION "v0.2"
#include "../firmware/src/core.h"
static uint32_t fm1_ms_frac;
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {      /* as hal/fm1_input.h */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static struct { volatile uint32_t notes, buttons; } fm1_in;
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static int fm1_led_anim_on(void) { return 0; }
static int32_t enc_steps[7];
static int32_t fm1_enc_take(uint32_t e) { int32_t s = enc_steps[e]; enc_steps[e] = 0; return s; }
static uint32_t edges;
static uint32_t fm1_input_edges(uint32_t *released) { uint32_t p = edges; (void)released; edges = 0; return p; }
static uint8_t flash_ok = 1;
enum { OBJ_SETTINGS, OBJ_USER0, OBJ_COUNT = OBJ_USER0 + 8 };
static uint8_t flash_store[OBJ_COUNT][3840];
static int saved[OBJ_COUNT];
static uint32_t saved_len[OBJ_COUNT];
static int st_load(uint32_t obj, void *dst, uint32_t max) { if (obj >= OBJ_COUNT || !saved[obj] || saved_len[obj] > max) return -1; memcpy(dst, flash_store[obj], saved_len[obj]); return (int)saved_len[obj]; }
static int st_save(uint32_t obj, const void *src, uint32_t len) { if (obj >= OBJ_COUNT || len > 3840u) return -1; memcpy(flash_store[obj], src, len); saved[obj] = 1; saved_len[obj] = len; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec(void) { return 0xB36014u; }
static int fl_id_ok(uint32_t id) { return id == 0x856014u || id == 0xB36014u; }
static int fl_emulated(void) { return 0; }
#define FL_FAR(f) fl_jedec
#ifdef SHOT_BLE                                  /* (the BLE build's NETWORK view: a fake HOST with two devices) */
#define FELUCCA_BLE_RUNTIME 1
static uint8_t fake_mode = BLE_APP_HOST, fake_st = BLE_APP_ST_READY;
void ble_app_init(void) {}
int ble_app_set_mode(uint8_t mode) { fake_mode = mode; return 0; }
uint8_t ble_app_mode(void) { return fake_mode; }
uint8_t ble_app_status(void) { return fake_st; }
int ble_app_scan_start(void) { return 0; }
uint8_t ble_app_scan_count(void) { return 2u; }
int ble_app_scan_device(uint8_t index, char name[24], int *rssi)
{ str_cpy(name, index ? "WIDI MASTER" : "LIMINAL FM-1", 24); *rssi = -60; return 0; }
int ble_app_connect(uint8_t index) { (void)index; return 0; }
int ble_app_meter_select(uint8_t index) { (void)index; return 0; }
static uint16_t fake_hand_word;                  /* (the HAND test: one report, new every call) */
static int fake_air_on;                          /* (the AIR test: no device chosen, the air moves) */
static int32_t fake_air_q8;
static uint32_t fake_air_n;
int32_t ble_app_air(uint32_t *age_ms, uint32_t *reports)
{
    if (age_ms) *age_ms = fake_air_on ? 0u : 0xFFFFFFFFu;
    if (reports) *reports = fake_air_n;
    return fake_air_q8;
}
void ble_app_hand(int on) { (void)on; }
uint32_t ble_app_last_hang(uint32_t *ms, uint32_t *mode, uint32_t *stop)
{ if (ms) *ms = 0u; if (mode) *mode = 0u; if (stop) *stop = 0u; return 0u; }
uint32_t ble_app_meter(uint16_t *w, uint32_t max, uint32_t *age_ms)   /* (a hand coming near and going: made up) */
{
    uint32_t k;
    if (fake_air_on) {
        *age_ms = 0xFFFFFFFFu;
        return 0u;
    }
    if (fake_hand_word && max == 1u) {
        w[0] = fake_hand_word;
        *age_ms = 0u;
        return 1u;
    }
    for (k = 0; k < max && k < 96u; k++) {
        uint32_t dip = k > 30u && k < 60u ? (k < 45u ? (k - 30u) / 2u : (60u - k) / 2u) : 0u;
        w[k] = (uint16_t)((6u + (k * 7u % 3u)) << 8 | (20u + dip + (k * 13u % 4u)));
    }
    *age_ms = 40u;
    return k;
}
void ble_app_disconnect(void) {}
void ble_app_task(void) {}
#else
void ble_app_init(void) {}                       /* (main.c's stubs: a build without BLE) */
int ble_app_set_mode(uint8_t mode) { (void)mode; return -1; }
uint8_t ble_app_mode(void) { return BLE_APP_OFF; }
uint8_t ble_app_status(void) { return BLE_APP_ST_OFF; }
int ble_app_scan_start(void) { return -1; }
uint8_t ble_app_scan_count(void) { return 0u; }
int ble_app_scan_device(uint8_t index, char name[24], int *rssi) { (void)index; name[0] = 0; *rssi = 0; return -1; }
int ble_app_connect(uint8_t index) { (void)index; return -1; }
int ble_app_meter_select(uint8_t index) { (void)index; return -1; }
uint32_t ble_app_meter(uint16_t *w, uint32_t max, uint32_t *age_ms) { (void)w; (void)max; *age_ms = 0xFFFFFFFFu; return 0u; }
int32_t ble_app_air(uint32_t *age_ms, uint32_t *reports) { *age_ms = 0xFFFFFFFFu; if (reports) *reports = 0u; return 0; }
void ble_app_hand(int on) { (void)on; }
uint32_t ble_app_last_hang(uint32_t *ms, uint32_t *mode, uint32_t *stop)
{ if (ms) *ms = 0u; if (mode) *mode = 0u; if (stop) *stop = 0u; return 0u; }
void ble_app_disconnect(void) {}
void ble_app_task(void) {}
#endif
int ble_app_sysex_send(const uint8_t *b, uint32_t n) { (void)b; (void)n; return -1; }
int ble_app_sysex_take(uint8_t *b, uint32_t max) { (void)b; (void)max; return 0; }
static uint32_t fm1_ticks(void) { return 12345u; }
#include "../firmware/src/panel.c"
#include "../firmware/src/synth.c"
#include "../firmware/src/events.c"
static void midi_out_event(uint32_t pkt) { (void)pkt; }
#define MQ 64u                                   /* (keys.c: the MIDI in rings, empty here) */
static uint32_t midi_in_q[MQ];
static uint8_t midi_in_source[MQ];
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow;
#include "../firmware/src/keys.c"
static uint32_t hand_out_n;                      /* (the HAND test: CCs queued) */
static int midi_enqueue_at(uint32_t pkt, uint32_t source, uint32_t when_ms)   /* (as usb.c's: into the in ring) */
{
    (void)when_ms;
    if (mi_w - mi_r >= MQ)
        return 0;
    midi_in_q[mi_w % MQ] = pkt;
    midi_in_source[mi_w % MQ] = (uint8_t)source;
    mi_w++;
    hand_out_n++;
    return 1;
}
static struct { uint32_t max_us; } felucca_dbg = {312u};   /* (audio.c's diagnostics: the CHIP page reads the peak) */
static void fm1_delay_ms(uint32_t ms) { (void)ms; }   /* (ui.c ble_mode_safe, v0.4.1) */
static void c2_stop(void) { }                    /* (main.c, firmware only) */
static int c2_start(void) { return 0; }
#include "../firmware/src/ui.c"

static int32_t abuf_[2 * CTL];
static void run_ms(uint32_t ms)
{
    uint32_t n = ms * FS / 1000u / CTL + 1u;
    while (n--) {
        synth_render(abuf_, CTL);
        fm1_ms_frac += CTL;
        while (fm1_ms_frac >= FS / 1000u) {
            fm1_ms_frac -= FS / 1000u;
            fm1_ms++;
        }
    }
}
static void shot(const char *dir, const char *name, int draw)
{
    char path[512];
    FILE *f;
    uint32_t i;
    if (draw) {
        ui_draw();
        run_ms(150);                             /* (the network views redraw by themselves, 10 x a second) */
        ui_draw();
    }
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f)
        exit(2);
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        uint8_t p[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63u) << 2), (uint8_t)((c & 31u) << 3)};
        fwrite(p, 1, 3, f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    uint32_t ch;
    int bad = 0;
    settings_boot();
    style_apply();
    draw_splash();
    shot(dir, "00_splash", 0);
    {   /* the opening (v0.2.6): its stages */
        static const uint16_t AT[8] = {600, 1300, 2000, 3300, 4800, 5900, 6800, 8000};
        uint32_t k;
        for (k = 0; k < 8u; k++) {
            char name[32];
            splash_anim_frame(AT[k]);
            snprintf(name, sizeof name, "00_opening_%u", (unsigned)AT[k]);
            shot(dir, name, 0);
        }
    }
    ui_force = 1;
    for (ch = 0; ch < NCHAR; ch++) {
        char name[32];
        character_load(ch);
        synth_kill();
        synth_note_on(48, 100, ZONE_ALL);
        synth_note_on(60, 100, ZONE_ALL);
        synth_note_on(67, 100, ZONE_ALL);
        synth_note_on(76, 100, ZONE_ALL);
        run_ms(300);
        snprintf(name, sizeof name, "%02u_%s", ch + 1u, CHARACTERS[ch].name);
        shot(dir, name, 1);
    }
    {   /* the module pages: ADSR VCA SEQ ARP LFO, a few voices sounding, three notes held for the ARP */
        uint32_t m;
        uint8_t a0 = sys.arp[0], s0 = sys.seq[0], l1 = sys.lfo[1], v3 = sys.vca[3];
        sys.seq[0] = 90; sys.lfo[1] = 90; sys.vca[3] = 60;
        seq_reset();
        for (m = 1; m < NMOD; m++) {
            char name[32];
            ui_mod = (uint8_t)m;
            synth_kill();
            pl_n = 3; pl_held[0] = 60; pl_held[1] = 64; pl_held[2] = 79; pl_on = 64;
            sys.arp[0] = m == MOD_ARP ? 40 : 0;
            sys.fold[0] = m == MOD_FOLD ? 60 : 0;   /* (FOLD: a buchla-like fold) */
            sys.slope[0] = 50; sys.slope[1] = 80; sys.slope[2] = m == MOD_SLOPE ? 110 : 64; sys.slope[3] = 0;   /* (SLOPE: on FILTER A) */
            sys.filt_world = m == MOD_FILTER ? 1 : 0;   /* (FILTER: LIVING; ORGANISM: all three on) */
            sys.org[0] = sys.org[1] = sys.org[2] = m == MOD_ORGAN ? 90 : 0;
            sys.rev_algo = m == MOD_REVERB ? REV_CATHEDRAL : REV_VESSEL;
            sys.rev[0] = 96; sys.rev[1] = 82; sys.rev[2] = 112; sys.rev[3] = 56;
            sys.fold[1] = m == MOD_FOLD ? 50 : 30;
            synth_note_on(48, 100, ZONE_ALL);
            synth_note_on(64, 60, ZONE_ALL);
            synth_note_on(71, 127, ZONE_ALL);
            run_ms(m == MOD_ADSR ? 60 : 400);
            if (m == MOD_ADSR)
                synth_note_off(71);
            run_ms(30);
            snprintf(name, sizeof name, "3%u_%s", m, MOD_NAME[m]);
            shot(dir, name, 1);
        }
        {   /* v0.2.9: the walkers, a key held and the player running (keys_block before each block) */
            static const struct { uint8_t mod, seq_algo, arp_algo; const char *name; } W[3] = {
                {MOD_SEQ, SEQ_CUBE, 0, "39_cube_dance"}, {MOD_SEQ, SEQ_TONNETZ, 0, "39_tonnetz"}, {MOD_ARP, 0, ARP_DUAL, "39_dual_arp"}};
            uint32_t w, b;
            for (w = 0; w < 3u; w++) {
                synth_kill();
                keys_init();
                ui_mod = W[w].mod;
                sys.seq_algo = W[w].seq_algo; sys.arp_algo = W[w].arp_algo;
                sys.seq[0] = W[w].mod == MOD_SEQ ? 100 : 0; sys.seq[1] = 80; sys.seq[2] = 0; sys.seq[3] = w == 1u ? 40 : 90;
                sys.arp[0] = W[w].mod == MOD_ARP ? 60 : 0; sys.arp[2] = 0;
                pl_take(1, 60, 100);
                if (w == 2u) { pl_take(1, 64, 100); pl_take(1, 67, 100); }
                for (b = 0; b < 2600u; b++) {
                    keys_block();
                    run_ms(0);
                }
                if (w == 0u) pl_take(1, 66, 100);
                for (b = 0; b < 1200u; b++) {
                    keys_block();
                    run_ms(0);
                }
                shot(dir, W[w].name, 1);
                pl_all_off();
            }
            sys.seq_algo = 0; sys.arp_algo = 0; sys.seq[0] = 90; sys.arp[0] = 0;
        }
        {   /* the FX page: each world, a few notes through it */
            uint32_t f;
            ui_mod = MOD_FX;
            for (f = 0; f < NFX; f++) {
                char name[40];
                sys.fx_algo = (uint8_t)f;
                sys.fx[3] = 100;
                synth_kill();
                synth_note_on(57, 110, ZONE_ALL);
                synth_note_on(64, 110, ZONE_ALL);
                run_ms(500);
                snprintf(name, sizeof name, "4%u_fx_%s", f, f ? FX_WORLD_NAME[FX_WORLD[f]] : "ATLAS");
                shot(dir, name, 1);
            }
            sys.fx_algo = 0;
        }
        {   /* the second FX layer: every manuscript reverb */
            uint32_t v;
            ui_mod = MOD_REVERB;
            sys.rev[0] = 110; sys.rev[1] = 82; sys.rev[2] = 112; sys.rev[3] = 56;
            for (v = 0; v < NREV; v++) {
                char name[40];
                sys.rev_algo = (uint8_t)v;
                synth_kill();
                synth_note_on(57, 110, ZONE_ALL);
                synth_note_on(64, 110, ZONE_ALL);
                run_ms(500);
                snprintf(name, sizeof name, "6%u_reverb_%s", v, REV_NAME[v]);
                shot(dir, name, 1);
            }
            sys.rev_algo = REV_VESSEL;
        }
        {   /* the FILTER page: each world */
            uint32_t w;
            ui_mod = MOD_FILTER;
            for (w = 0; w < NFW; w++) {
                char name[40];
                sys.filt_world = (uint8_t)w;
                synth_kill();
                synth_note_on(57, 110, ZONE_ALL);
                synth_note_on(64, 110, ZONE_ALL);
                run_ms(300);
                snprintf(name, sizeof name, "5%u_filter_%u", w, w);
                shot(dir, name, 1);
            }
            sys.filt_world = 0;
            sys.org[0] = sys.org[1] = sys.org[2] = 0;
        }
        ui_mod = MOD_OSC;
        pl_n = 0; pl_on = KB_SILENT;
        sys.arp[0] = a0; sys.seq[0] = s0; sys.lfo[1] = l1; sys.vca[3] = v3;
    }
    enc_steps[panel.enc[EN_K1]] = 5;                        /* a knob turned: its status line */
    ui_input();
    shot(dir, "20_knob", 1);
    edges = btn_bit(B_GLO);                      /* the NETWORK view */
    ui_input();
    shot(dir, "21_network", 1);
    edges = btn_bit(B_GLO);                      /* the MIDI page (v0.3.1) */
    ui_input();
    shot(dir, "22_midi", 1);
    sys.bpm_ext = 128; sys.clk_src = 2;          /* (an external clock on TRS) */
    shot(dir, "22_midi_ext", 1);
    sys.bpm_ext = 0; sys.clk_src = 0;
    edges = btn_bit(B_GLO);                      /* the CHIP page (v0.3.3; on the host: the host's numbers) */
    ui_input();
    shot(dir, "23_chip", 1);
    edges = btn_bit(B_GLO);                      /* back to the folio */
    ui_input();
    edges = btn_bit(B_HOME);                     /* the HOME key, let go, opens the full-chain VOYNICH MATRIX */
    fm1_in.buttons = btn_bit(B_HOME);
    ui_input();
    fm1_in.buttons = 0;
    ui_input();
    shot(dir, "22_voynich_matrix", 1);
    edges = btn_bit(B_HOME);                     /* HOME returns to the current folio */
    fm1_in.buttons = btn_bit(B_HOME);
    ui_input();
    fm1_in.buttons = 0;
    ui_input();
    sys.octave = 2; sys.bpm = 97; sys.coupling = 33;
    sys.rev_algo = REV_ASCENSION; sys.rev[0] = 88; sys.rev[1] = 99; sys.rev[2] = 111; sys.rev[3] = 77;
    sys.matrix[0] = 7; sys.matrix[1] = 12; sys.matrix[2] = 0;
    edges = btn_bit(B_SAVE);
    ui_input();
    {
        int8_t o = sys.octave;
        uint8_t c = sys.character, l0 = sys.lvl[0], b = sys.bpm, cp = sys.coupling;
        uint8_t ra = sys.rev_algo, r0 = sys.rev[0], r1 = sys.rev[1], r2 = sys.rev[2], r3 = sys.rev[3];
        sys.octave = 0; sys.bpm = 120; sys.coupling = 0; sys.matrix[0] = 0;
        sys.rev_algo = REV_VESSEL; sys.rev[0] = sys.rev[1] = sys.rev[2] = sys.rev[3] = 0;
        settings_boot();
        bad += !(sys.octave == o && sys.character == c && sys.lvl[0] == l0 && sys.bpm == b && sys.coupling == cp &&
                 sys.rev_algo == ra && sys.rev[0] == r0 && sys.rev[1] == r1 && sys.rev[2] == r2 && sys.rev[3] == r3 &&
                 sys.matrix[0] == 7u && sys.matrix[1] == 12u && sys.matrix[2] == 0u);
        printf("settings round trip %s\n", bad ? "FAIL" : "ok");
    }
#ifdef SHOT_BLE
    {   /* the HAND controller (v0.3.7): a hand coming near and going, through two CCs into FILTER A and B */
        uint32_t k, lo_a = 127, hi_a = 0, lo_b = 127, hi_b = 0, n0;
        int ok;
        hand_auto = 0;                           /* (the power-on start is not part of this test) */
        sys.hand_on = 1; sys.hand_cc[0] = 74; sys.hand_cc[1] = 71; sys.hand_inv = 2;   /* (B the other way) */
        hand_have = 0; hand_last[0] = hand_last[1] = 0xFFu;
        n0 = hand_out_n;
        for (k = 0; k < 300u; k++) {
            uint32_t s_far = 18u, s_near = 40u;  /* (the fine part: larger, weaker: a hand in between) */
            uint32_t f = k < 60u ? s_far : k < 160u ? s_near : s_far;
            fake_hand_word = (uint16_t)(6u << 8 | (f + (k * 7u % 3u)));
            fm1_ms += 20u;
            hand_service();
            midi_in_block();
            if (k > 40u) {
                lo_a = sys.filt[0] < lo_a ? sys.filt[0] : lo_a; hi_a = sys.filt[0] > hi_a ? sys.filt[0] : hi_a;
                lo_b = sys.filt[1] < lo_b ? sys.filt[1] : lo_b; hi_b = sys.filt[1] > hi_b ? sys.filt[1] : hi_b;
            }
        }
        ok = hand_out_n - n0 > 10u && hand_out_n - n0 < 400u && lo_a <= 8u && hi_a >= 80u && hi_a <= 96u && lo_b >= 31u && lo_b <= 47u && hi_b >= 119u;   /* (v0.4.2: 3/4 depth) */
        k = sys.filt[0] + sys.filt[1];           /* (far again: A low, B high, always opposite) */
        ok &= k >= 120u && k <= 134u && sys.filt[0] < 20u;
        {   /* MODEL: the folio's own two knobs, each within its range (HAND_MAP) */
            const uint8_t *ma = HAND_MAP[sys.character % NCHAR][0], *mb = HAND_MAP[sys.character % NCHAR][1];
            uint32_t a_lo = 127, a_hi = 0, b_lo = 127, b_hi = 0;
            sys.hand_cc[0] = sys.hand_cc[1] = HAND_MODEL; sys.hand_inv = 0;
            hand_last[0] = hand_last[1] = 0xFFu;
            for (k = 0; k < 300u; k++) {
                uint32_t f = k < 60u ? 18u : k < 160u ? 40u : 18u;
                fake_hand_word = (uint16_t)(6u << 8 | (f + (k * 7u % 3u)));
                fm1_ms += 20u;
                hand_service();
                midi_in_block();
                if (k > 40u) {
                    a_lo = sys.lvl[ma[0]] < a_lo ? sys.lvl[ma[0]] : a_lo; a_hi = sys.lvl[ma[0]] > a_hi ? sys.lvl[ma[0]] : a_hi;
                    b_lo = sys.lvl[mb[0]] < b_lo ? sys.lvl[mb[0]] : b_lo; b_hi = sys.lvl[mb[0]] > b_hi ? sys.lvl[mb[0]] : b_hi;
                }
            }
            {   /* (v0.4.2: the hand reaches 3/4 of each range) */
                uint32_t ea = ma[1] + ((ma[2] - ma[1]) * 96u + 63u) / 127u, eb = mb[1] + ((mb[2] - mb[1]) * 96u + 63u) / 127u;
                ok &= a_lo <= ma[1] + 8u && a_lo >= ma[1] && a_hi + 8u >= ea && a_hi <= ea &&
                      b_lo <= mb[1] + 8u && b_lo >= mb[1] && b_hi + 8u >= eb && b_hi <= eb && ma[0] != mb[0];
            }
            ok &= sizeof HAND_MAP / sizeof HAND_MAP[0] == NCHAR;
        }
        {   /* the AIR and the page on the screen: no device, the FILTER page's two knobs within their ranges */
            uint32_t f0lo = 127, f0hi = 0, f1lo = 127, f1hi = 0;
            fake_hand_word = 0;
            fake_air_on = 1;
            sys.page = PAGE_MORPHIC; ui_matrix = 0; ui_mod = MOD_FILTER;
            hand_have = 0; hand_last[0] = hand_last[1] = 0xFFu; sys.hand_inv = 0;
            for (k = 0; k < 300u; k++) {
                fake_air_q8 = (k < 60u ? 0 : k < 160u ? 2400 : 0) + (int32_t)(k * 37u % 200u);
                fake_air_n++;
                fm1_ms += 20u;
                hand_service();
                if (k > 40u) {
                    f0lo = sys.filt[0] < f0lo ? sys.filt[0] : f0lo; f0hi = sys.filt[0] > f0hi ? sys.filt[0] : f0hi;
                    f1lo = sys.filt[1] < f1lo ? sys.filt[1] : f1lo; f1hi = sys.filt[1] > f1hi ? sys.filt[1] : f1hi;
                }
            }
            ok &= f0lo >= 10u && f0lo <= 18u && f0hi >= 65u && f0hi <= 99u && f1hi <= 91u && f1hi >= 55u && f1lo <= 8u;   /* (3/4, a floor) */
            ok &= hand_page == MOD_FILTER && sys.filt[0] <= 18u;   /* (no hand at the end: low) */
            fake_air_on = 0;
            ui_mod = MOD_OSC;
        }
        fake_hand_word = 0;
        sys.hand_on = 0;
        printf("HAND: a hand near and away moves two CCs (FILTER A, B the other way; then the model's own two knobs in range) %s\n",
               ok ? "ok" : "FAIL");
        bad += !ok;
    }
#endif
    printf("nothing off the screen %s\n", off_screen ? "FAIL" : "ok");
    bad += off_screen != 0;
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
