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
void ble_app_disconnect(void) {}
void ble_app_task(void) {}
#endif
int ble_app_sysex_send(const uint8_t *b, uint32_t n) { (void)b; (void)n; return -1; }
int ble_app_sysex_take(uint8_t *b, uint32_t max) { (void)b; (void)max; return 0; }
static uint32_t fm1_ticks(void) { return 12345u; }
uint32_t _data_start[1], _bss_end[1], _pool_start[1], _pool_end[1];   /* (app.ld's symbols: the DIAG view) */
char _ustack_lo[2048], _guard1[1];
static struct { uint32_t late, max_us, last_us; } felucca_dbg = {0, 1240, 830};
#include "../firmware/src/panel.c"
#include "../firmware/src/synth.c"
#include "../firmware/src/events.c"
static void midi_out_event(uint32_t pkt) { (void)pkt; }
#define KB_SILENT 0xFFu
#define KEY_VEL 100u
#include "../firmware/src/models.c"
#include "../firmware/src/synaptic.c"
#include "../firmware/src/synnet.c"
#include "../firmware/src/ui.c"

static void k_check(const char *w, int ok, int *bad) { printf("%-70s %s\n", w, ok ? "ok" : "FAIL"); *bad += !ok; }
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
    for (ch = 0; ch < 3u; ch++) {                /* the visual worlds */
        char name[32];
        character_load(2);
        sys.world = (uint8_t)ch;
        synth_kill();
        synth_note_on(48, 100, ZONE_ALL);
        synth_note_on(64, 100, ZONE_ALL);
        synth_note_on(71, 100, ZONE_ALL);
        run_ms(300);
        snprintf(name, sizeof name, "1%u_world_%s", ch, WORLD_NAME[ch]);
        shot(dir, name, 1);
    }
    sys.world = 0;
    enc_steps[panel.enc[EN_K1]] = 5;                        /* a knob turned: its status line */
    ui_input();
    shot(dir, "20_knob", 1);
    edges = btn_bit(B_GLO);                      /* the NETWORK view */
    ui_input();
    shot(dir, "21_network", 1);
    edges = btn_bit(B_GLO);                      /* the SYNAPTIC view: no peers, then three (one relayed) */
    ui_input();
    syn_init(0x1A2B);
    shot(dir, "22_synaptic_alone", 1);
    {
        static const uint16_t ids[3] = {0x0456, 0x2F00, 0x3310};
        static const uint8_t hops[3] = {1, 1, 2}, chars[3] = {4, 5, 2};
        uint32_t k;
        for (k = 0; k < 3u; k++) {
            syn.peer[k].live = 1; syn.peer[k].id = ids[k]; syn.peer[k].hops = hops[k];
            syn.peer[k].seen_ms = fm1_ms; syn.peer[k].caps[0] = chars[k]; syn.peer[k].ncaps = 1;
        }
        syn_cfg(0)->mode = IM_ECHO;
        enc_steps[panel.enc[EN_K4]] = 10;
        ui_input();
    }
    shot(dir, "23_synaptic_peers", 1);
    edges = btn_bit(B_GLO);                      /* the DIAG view */
    ui_input();
    shot(dir, "24_diag", 1);
    edges = btn_bit(B_GLO);
    ui_input();
    sys.octave = 2; sys.bpm = 97; sys.coupling = 33; sys.mode = MODE_MORPH;
    edges = btn_bit(B_SAVE);
    ui_input();
    {
        int8_t o = sys.octave;
        uint8_t c = sys.character, l0 = sys.lvl[0], b = sys.bpm, cp = sys.coupling, m = sys.mode;
        uint32_t sd;
        settings_t *r = (settings_t *)(void *)flash_store[OBJ_SETTINGS];
        character_load(8);                       /* (TESLA: a species, with its seed) */
        sys.octave = o; sys.lvl[0] = l0; sys.bpm = b; sys.coupling = cp; sys.mode = m;
        c = sys.character;
        sd = sys.seed;
        edges = btn_bit(B_SAVE);
        ui_input();
        sys.octave = 0; sys.bpm = 120; sys.coupling = 0; sys.mode = 0; sys.seed = 0; character_load(0);
        settings_boot();
        k_check("settings: SAVE and power-on give back everything (LIM3, CRC)", settings_from == 3u &&
                sys.octave == o && sys.character == c && sys.lvl[0] == l0 && sys.bpm == b && sys.coupling == cp &&
                sys.mode == m && sys.seed == sd && sys.model == 0u && sys.world == 0u, &bad);
        r->bpm ^= 1;                             /* a damaged record: ignored, the defaults play */
        settings_boot();
        k_check("settings: a damaged record (CRC) is ignored, the defaults play", settings_from == 0xBADu &&
                sys.character == 0u && sys.bpm == 120u, &bad);
        r->bpm ^= 1;
        saved_len[OBJ_SETTINGS] = 20;            /* cut off */
        settings_boot();
        k_check("settings: a cut-off record is ignored", settings_from == 0xBADu && sys.character == 0u, &bad);
        {   /* LIM2 (v0.2) moved over */
            settings2_t v2;
            memset(&v2, 0, sizeof v2);
            v2.magic = SET_MAGIC; v2.octave = -2; v2.character = 4; v2.mode = 2; v2.bpm = 90;
            v2.lvl[0] = 33; v2.coupling = 50; v2.node_id = 0x1357; v2.model = 3; v2.world = 2;
            memcpy(flash_store[OBJ_SETTINGS], &v2, sizeof v2);
            saved_len[OBJ_SETTINGS] = sizeof v2;
            settings_boot();
            k_check("settings: a LIM2 record (v0.2) is moved over", settings_from == 2u && sys.octave == -2 &&
                    sys.character == 4u && sys.mode == 2u && sys.bpm == 90u && sys.lvl[0] == 33u &&
                    syn_id == 0x1357u && sys.model == 3u && sys.world == 2u, &bad);
            saved_len[OBJ_SETTINGS] = 16;        /* (v0.1: no node ID, model, world) */
            settings_boot();
            k_check("settings: a LIM2 record of v0.1 (16 bytes) too", settings_from == 2u && sys.character == 4u, &bad);
        }
        {   /* a later, longer LIM3: what this firmware knows is read */
            uint8_t big[48];
            settings_t v;
            character_load(5);
            settings_save();
            memcpy(&v, flash_store[OBJ_SETTINGS], sizeof v);
            memset(big, 0x5A, sizeof big);
            v.size = 44; v.version = 4;
            memcpy(big, &v, sizeof v - 4u);
            {
                uint32_t crc = crc32(big, 40);
                memcpy(big + 40, &crc, 4);
            }
            memcpy(flash_store[OBJ_SETTINGS], big, 44);
            saved_len[OBJ_SETTINGS] = 44;
            character_load(0);
            settings_boot();
            k_check("settings: a later, longer record: its known fields read", settings_from == 3u && sys.character == 5u, &bad);
        }
    }
    printf("nothing off the screen %s\n", off_screen ? "FAIL" : "ok");
    bad += off_screen != 0;
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
