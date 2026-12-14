/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2's screen without the hardware: firmware/src/c2_ui.c and gfx.c (the real drawing code) into a 240 x 240
 * framebuffer, with the engine (firmware/codex2) sounding. Writes one PPM per view into the folder given (tests/run_tests.sh makes PNGs of them) and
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

#define FELUCCA_VERSION "v2.0"
#define FELUCCA_CPU2 0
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
#include "../firmware/codex2/c2_unit.c"
static int16_t ui_scope[256];
static volatile uint32_t ui_scope_w;
static struct { uint32_t max_us; } felucca_dbg = {312u};
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void core2_stop(void) { }
static int core2_start(void) { return 0; }
#include "../firmware/src/c2_ui.c"

static void run_ms(uint32_t ms)                  /* the engine plays (as c2_audio.c's synth_render, one core) */
{
    uint32_t b, i, nb = ms * 44u / CTL + 1u;
    for (b = 0; b < nb; b++) {
        int32_t l[CTL], r[CTL];
        int16_t o[2 * CTL];
        for (i = 0; i < CTL; i++) l[i] = r[i] = 0;
        c2_midi_block(); c2_play_block(CTL); c2_mod_block(CTL); c2_block_begin(CTL);
        c2_render(0xFFu, l, r, CTL);
        c2_sum_block(l, r, o, CTL);
        c2_block_end(CTL);
        for (i = 0; i < CTL; i += 4u) ui_scope[ui_scope_w++ & 255u] = o[2u * i];
        fm1_ms_frac += CTL;
        while (fm1_ms_frac >= FS / 1000u) { fm1_ms_frac -= FS / 1000u; fm1_ms++; }
    }
}
static void shot(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    uint32_t i;
    ui_force = 1;
    ui_draw();
    run_ms(60);
    ui_draw();
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) exit(2);
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        uint8_t p[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63u) << 2), (uint8_t)((c & 31u) << 3)};
        fwrite(p, 1, 3, f);
    }
    fclose(f);
}
static int fails;
static void check(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static void press(uint32_t label) { edges |= btn_bit(label); ui_input(); }
static void turn(uint32_t role, int32_t d) { enc_steps[panel.enc[role]] += d * panel.dir[role]; ui_input(); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char name[64];
    uint32_t m, p;
    settings_boot();
    c2.budget = 44;
    c2_reset();
    c2_sum_reset();
    style_apply();
    {   uint32_t ms;
        for (ms = 0; ms < SPLASH_MS; ms += 700u) { splash_anim_frame(ms); }
        snprintf(name, sizeof name, "00_splash");
        { char path[512]; FILE *f; uint32_t i; snprintf(path, sizeof path, "%s/%s.ppm", dir, name); f = fopen(path, "wb");
          fprintf(f, "P6 240 240 255\n");
          for (i = 0; i < 240u * 240u; i++) { uint16_t c = fb[i]; uint8_t q[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63u) << 2), (uint8_t)((c & 31u) << 3)}; fwrite(q, 1, 3, f); }
          fclose(f); }
    }
    c2_play_key(57, 100, 1); c2_play_key(64, 100, 1);
    for (m = 0; m < C2_NMODEL; m++) {            /* BRON: every model */
        c2.snd.model = (uint8_t)m;
        run_ms(200);
        snprintf(name, sizeof name, "01_bron_%02u", m);
        shot(dir, name);
    }
    c2.mix.fx = C2_FX_ECHO; c2.mix.fxk[0] = 60;
    {   static const uint8_t BTN[] = {B_SCL, B_SCL, B_ENV, B_ENV, B_EDIT, B_FX, B_FX, B_LFO, B_LFO, B_LFO, B_LFO, B_ARP};
        for (p = 0; p < sizeof BTN; p++) {
            press(BTN[p]);
            turn(EN_K1, 3);
            snprintf(name, sizeof name, "02_page_%02u", ui_page);
            shot(dir, name);
        }
    }
    check("the buttons reach every page (the player last)", ui_page == P_PLAY && c2.snd.play[0] == C2_PLAY_ARP);
    for (m = 1; m < C2_NFX; m++) {               /* every FX's page */
        press(B_FX); if (ui_page != P_FX) press(B_FX);
        c2.mix.fx = (uint8_t)m;
        snprintf(name, sizeof name, "03_fx_%02u", m);
        shot(dir, name);
    }
    press(B_LFO); press(B_LFO); press(B_LFO); press(B_LFO);
    check("LFO four times: the LANES", ui_page == P_LANES);
    c2.snd.lane[0][0] = c2.snd.lane[0][1] = 0;
    turn(EN_K1, 1); turn(EN_K2, 4); turn(EN_K3, 20);
    shot(dir, "04_lanes");
    check("a lane set from its page", c2.snd.lane[0][0] == C2_SRC_LFO1 && c2.snd.lane[0][1] == 4u);
    press(B_GLO); shot(dir, "05_network");
    press(B_GLO); shot(dir, "06_midi");
    press(B_GLO); shot(dir, "07_chip");
    press(B_GLO);
    check("GLO round: back to the instrument", sys.page == PAGE_MORPHIC);
    {   c2_sound_t keep = c2.snd;
        settings_save();
        c2.snd.model = 3; c2.snd.knob[2] = 1;
        settings_boot();
        check("the settings survive a save and a load", !memcmp(&keep, &c2.snd, sizeof keep));
    }
    check("nothing drawn off the screen", off_screen == 0);
    printf(fails ? "%d FAILED\n" : "codex2 screen: all passed\n", fails);
    return fails != 0;
}
