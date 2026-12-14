/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the screen, the LEDs, the buttons and the saved settings (main loop only). docs/CODEX2_CONCEPT.md.
 *
 * One button per step of the chain; pressed again, the step's next page:
 *   HOME  BRON      the model (ALGORITHM: which of twelve; KNOB 1..4 its own). HOME held + ALGORITHM: the tempo
 *   SCL   VORM      FILTER, FOLD
 *   ENV   VORM      ADSR, VCA
 *   EDIT  MATERIE / OOR   DRIVE TONE BEAT FOCUS
 *   FX    RUIMTE    FX (ALGORITHM: which), ROOM (ALGORITHM: which)
 *   LFO   MODULATIE LFO 1, LFO 2 (ALGORITHM: the shape), SLOPE (ALGORITHM: its way), LANES (SELECT: the lane)
 *   ARP / SEQ  the player, on in that mode (again: off); its four knobs
 *   PLAY  the LOOP;  SAVE  everything kept;  PRESETS  the sounds;  OCT- / OCT+  the octave (both 5 s: update mode)
 *   GLO   NETWORK (BLE MIDI), MIDI (ports, channels, tempo), CHIP (its timing, the audio's load), back
 * The page: above, the sound itself drawn as ink (what the voices play, a moment ago) and the page's name; below, its
 * four knobs, each a name and an arc (no numbers: the GLO pages have those). A word now and then (SAVED, a name). */
#define UI_VERSION FELUCCA_VERSION
#define UI_PALETTE 10u                           /* VELLUM (build/gen/ui_palettes.h) */
#define SET_MAGIC 0x43445832u                    /* "CDX2" */

static uint8_t fm1_emu;
static uint8_t ui_force = 1;
static char ui_event[28];
static uint32_t ui_event_ms;
static uint8_t ui_boot_crashed, ui_boot_clean = 1;   /* main.c */

static void ui_say(const char *s)
{
    str_cpy(ui_event, s, sizeof ui_event);
    ui_event_ms = fm1_ms | 1u;
}
static void ui_cat(char *d, uint32_t n, const char *s)
{
    uint32_t i = 0;
    while (i + 1u < n && d[i]) i++;
    while (i + 1u < n && *s) d[i++] = *s++;
    d[i] = 0;
}
static void style_apply(void)
{
    palette_set(UI_PALETTE);
    ui_force = 1;
}

/* ------------------------------------------------------------------------- the sounds (PRESETS) --- */
/* until the 128 (phase 5): one starting sound for each model */
static uint8_t ui_patch;
static void sound_default(uint32_t model)
{
    static const c2_sound_t BASE = {0, {64, 64, 64, 64}, {4, 70, 96, 60}, {100, 64, 70, 30}, {0, 64, 0},
                                    {100, 20, 0, 40}, {{48, 0}, {64, 0}}, {0, 40, 60}, {{0}}, {0, 70, 0, 20, 64}};
    c2.snd = BASE;
    c2.snd.model = (uint8_t)(model % C2_NMODEL);
    if (model == C2_TUBE || model == C2_BALNEA || model == C2_HERBARIUM) c2.snd.adsr[0] = 30;   /* (blown, swelling) */
}
static void mix_default(void)
{
    static const c2_mix_t M = {0, 64, 0, {40, 64, 64, 64}, 1, {30, 64, 64, 64}, {0, 127}, 100, 127};
    c2.mix = M;
}
static void patch_load(uint32_t n)
{
    ui_patch = (uint8_t)(n % C2_NMODEL);
    sound_default(ui_patch);
}

/* ---------------------------------------------------------------------------------- settings --- */
typedef struct {
    uint32_t magic, size;
    int8_t octave;
    uint8_t bpm, patch, page_unused;
    uint8_t midi_trs, midi_usb, midi_rx, midi_tx;
    c2_sound_t snd;
    c2_mix_t mix;
} settings_t;

static void settings_defaults(void)
{
    sys.octave = 0;
    c2.bpm = 100;
    sys.midi_trs = 1;
    sys.midi_usb = 3;
    sys.midi_rx = 0;
    sys.midi_tx = 0;
    patch_load(C2_HERBARIUM);
    mix_default();
}
static void settings_boot(void)                  /* power-on, before the audio */
{
    settings_t s;
    int n;
    sys.cpu2 = 1;
    sys.last_note = 0xFFu;
    settings_defaults();
    {
        uint32_t f = irq_save();
        flash_ok = fl_id_ok(FL_FAR(fl_jedec_ram)());   /* (either flash chip the FM-1 ships with: fm1_flash.h) */
        if (fl_emulated())
            fm1_emu = 1;
        irq_restore(f);
    }
    if (!flash_ok)
        return;
    memset(&s, 0, sizeof s);
    n = st_load(OBJ_SETTINGS, &s, sizeof s);
    if (n != (int)sizeof s || s.magic != SET_MAGIC || s.size != sizeof s)
        return;                                  /* (CODEX 1's record or none: the defaults) */
    sys.octave = (int8_t)clamp(s.octave, OCT_MIN, OCT_MAX);
    c2.bpm = (uint32_t)clamp(s.bpm, 40, 240);
    ui_patch = (uint8_t)(s.patch % C2_NMODEL);
    sys.midi_trs = s.midi_trs & 1u;
    sys.midi_usb = s.midi_usb & 3u;
    sys.midi_rx = (uint8_t)(s.midi_rx > 16u ? 0u : s.midi_rx);
    sys.midi_tx = s.midi_tx & 15u;
    c2.snd = s.snd;
    c2.mix = s.mix;
    c2.mix.expr = 127;                           /* (MIDI expression: always from full at power-on) */
}
static int settings_save(void)                   /* 0 = saved */
{
    settings_t s;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC;
    s.size = sizeof s;
    s.octave = sys.octave;
    s.bpm = (uint8_t)c2.bpm;
    s.patch = ui_patch;
    s.midi_trs = sys.midi_trs; s.midi_usb = sys.midi_usb; s.midi_rx = sys.midi_rx; s.midi_tx = sys.midi_tx;
    s.snd = c2.snd;
    s.mix = c2.mix;
    return st_save(OBJ_SETTINGS, &s, sizeof s);
}

/* ------------------------------------------------------------------------------------- pages --- */
enum { PAGE_MORPHIC, PAGE_NETWORK, PAGE_MIDI, PAGE_CHIP };
enum { P_BRON, P_FILTER, P_FOLD, P_ADSR, P_VCA, P_SUM, P_FX, P_ROOM, P_LFO1, P_LFO2, P_SLOPE, P_LANES, P_PLAY, NPAGE };
static const char *const STEP_NAME[NPAGE] = {"BRON", "VORM", "VORM", "VORM", "VORM", "MATERIE  OOR", "RUIMTE",
                                             "RUIMTE", "MODULATIE", "MODULATIE", "MODULATIE", "MODULATIE", "SPELEN"};
static const char *const PAGE_NAME[NPAGE] = {"", "FILTER", "FOLD", "ADSR", "VCA", "THE SUM", "", "", "LFO 1", "LFO 2",
                                             "SLOPE", "LANES", ""};
static uint8_t ui_page, ui_lane, ui_knob = 0xFFu;
static uint32_t ui_knob_ms;

static uint8_t *page_knob(uint32_t p, uint32_t j)   /* the byte KNOB j + 1 sets on page p (0: none) */
{
    c2_sound_t *s = &c2.snd;
    j &= 3u;
    switch (p) {
    case P_BRON: return &s->knob[j];
    case P_FILTER: return &s->filt[j];
    case P_FOLD: return j < 3u ? &s->fold[j] : 0;
    case P_ADSR: return &s->adsr[j];
    case P_VCA: return &s->vca[j];
    case P_SUM: return j == 0u ? &c2.mix.drive : j == 1u ? &c2.mix.tone : &c2.mix.ear[j - 2u];
    case P_FX: return c2.mix.fx || !j ? &c2.mix.fxk[j] : 0;
    case P_ROOM: return &c2.mix.rk[j];
    case P_LFO1: return j == 0u ? &s->lfo[0][0] : 0;
    case P_LFO2: return j == 0u ? &s->lfo[1][0] : 0;
    case P_SLOPE: return j == 1u || j == 2u ? &s->slope[j] : 0;
    case P_LANES: return j < 3u ? &s->lane[ui_lane][j] : 0;
    default: return j < 4u ? &s->play[1u + j] : 0;
    }
}
static const char *page_knob_name(uint32_t p, uint32_t j)
{
    static const char *const FILT[4] = {"CUTOFF", "RESONANCE", "LP  BP  HP", "KEYTRACK"};
    static const char *const FOLD[4] = {"DRIVE", "BIAS", "MIX", ""};
    static const char *const ADSR[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    static const char *const VCA[4] = {"LEVEL", "CURVE", "VELOCITY", "SPREAD"};
    static const char *const SUM[4] = {"DRIVE", "TONE", "BEAT", "FOCUS"};
    static const char *const ARP[4] = {"RATE", "ORDER", "RANGE", "GATE"};
    static const char *const SEQ[4] = {"RATE", "FORM", "STEPS", "DENSITY"};
    static const char *const LANE[4] = {"FROM", "TO", "AMOUNT", ""};
    j &= 3u;
    switch (p) {
    case P_BRON: return C2_KNOB_NAME[c2.snd.model % C2_NMODEL][j];
    case P_FILTER: return FILT[j];
    case P_FOLD: return FOLD[j];
    case P_ADSR: return ADSR[j];
    case P_VCA: return VCA[j];
    case P_SUM: return SUM[j];
    case P_FX: return C2_FX_KNOB[c2.mix.fx % C2_NFX][j];
    case P_ROOM: return C2_ROOM_KNOB[j];
    case P_LFO1: case P_LFO2: return j ? "" : "RATE";
    case P_SLOPE: return j == 1u ? "RISE" : j == 2u ? "FALL" : "";
    case P_LANES: return LANE[j];
    default: return c2.snd.play[0] == C2_PLAY_SEQ ? SEQ[j] : ARP[j];
    }
}
static const char *page_title(uint32_t p, char *b)   /* the page's own name: the model, the FX, the room ... */
{
    static const char *const SHAPE[6] = {"SINE", "TRIANGLE", "RAMP", "SQUARE", "STEPS", "DRIFT"};
    static const char *const SLOPE[C2_NSLOPE] = {"GATE", "TRIGGER", "CYCLE", "FOLLOW"};
    static const char *const PLAY[C2_NPLAY] = {"PLAYER OFF", "ARP", "SEQ"};
    switch (p) {
    case P_BRON: return C2_MODEL_NAME[c2.snd.model % C2_NMODEL];
    case P_FX: return C2_FX_NAME[c2.mix.fx % C2_NFX];
    case P_ROOM: return C2_ROOM_NAME[c2.mix.room % C2_NROOM];
    case P_LFO1: case P_LFO2: {
        str_cpy(b, PAGE_NAME[p], 32);
        ui_cat(b, 32, "  ");
        ui_cat(b, 32, SHAPE[(c2.snd.lfo[p - P_LFO1][1] & 127u) * 6u >> 7]);
        return b;
    }
    case P_SLOPE: str_cpy(b, "SLOPE  ", 32); ui_cat(b, 32, SLOPE[c2.snd.slope[0] % C2_NSLOPE]); return b;
    case P_LANES: {
        char v[8];
        str_cpy(b, "LANE ", 32);
        fmt_int(v, (int32_t)ui_lane + 1);
        ui_cat(b, 32, v);
        return b;
    }
    case P_PLAY: return PLAY[c2.snd.play[0] % C2_NPLAY];
    default: return PAGE_NAME[p];
    }
}
static const char *knob_word(uint32_t p, uint32_t j)   /* a word for a knob whose values are things, else 0 */
{
    if (p == P_LANES && j == 0u) return C2_SRC_NAME[c2.snd.lane[ui_lane][0] % C2_NSRC];
    if (p == P_LANES && j == 1u) return C2_DST_NAME[c2.snd.lane[ui_lane][1] % C2_NDST];
    if (p == P_SUM && j == 2u && !c2.mix.ear[0]) return "OFF";
    if (p == P_SUM && j == 3u && c2.mix.ear[1] >= 127u) return "ALL";
    return 0;
}

/* the sound, a moment ago: ui_scope (c2_audio.c writes it, every fourth sample of the left) */

static void draw_top(void)                       /* rows 0 .. 115: the step, the page's name, the sound in ink */
{
    char b[32];
    const char *t = page_title(ui_page, b);
    uint32_t i, w = ui_scope_w;
    int32_t px = 0, py = 0;
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, STEP_NAME[ui_page], T_MID);
    {
        char t2[16];
        fmt_int(t2, (int32_t)c2.bpm);
        ui_cat(t2, sizeof t2, c2.ext_inc ? " CLOCK" : " BPM");
        cv_text_r(220, 4, &AF_S, t2, T_MID, T_BG);
    }
    cv_text(ink_in(&AF_M, t, 240), 20, &AF_M, t, T_TEXT);
    {   /* the ink line: 112 points of the last 224 samples / 4, as tall as the sound is (louder: taller, to a limit) */
        int32_t peak = 2000;
        for (i = 0; i < 112u; i++) {
            int32_t v = ui_scope[(w - 224u + i * 2u) & 255u];
            v = v < 0 ? -v : v;
            if (v > peak) peak = v;
        }
        for (i = 0; i < 112u; i++) {
            int32_t v = ui_scope[(w - 224u + i * 2u) & 255u], x = 8 + (int32_t)i * 2, y = 78 - v * 30 / peak;
            y = clamp(y, 46, 110);
            if (i) cv_aline(px << 4, py << 4, x << 4, y << 4, T_TEXT);
            px = x;
            py = y;
        }
    }
    if (c2.beat < 0x30000000u)                   /* the beat */
        cv_rect(226, 22, 6, 6, c2.ext_inc ? T_THEME : T_ACCENT);
    cv_blit(0, 0);
}

static void draw_knobs(void)                     /* rows 116 .. 239: the four knobs, a word now and then */
{
    uint32_t j;
    cv_begin(240, 124, T_BG);
    cv_rect(0, 0, 240, 1, T_LINE);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)(j & 1u) * 120, y = 8 + (int32_t)(j >> 1) * 50, cx = x + 22, cy = y + 24, k;
        uint8_t *kv = page_knob(ui_page, j);
        const char *nm = page_knob_name(ui_page, j), *wd = knob_word(ui_page, j);
        int hot = ui_knob == j && fm1_ms - ui_knob_ms < 1500u;
        if (!kv || !nm[0])
            continue;
        cv_text(x + 46, y + 8, &AF_S, nm, hot ? T_ACCENT : T_MID);
        if (wd)
            cv_text(x + 46, y + 24, &AF_S, wd, T_TEXT);
        for (k = 0; k < 18; k++) {               /* the arc, 270 degrees from the lower left: its track, how far */
            uint32_t a0 = 0xA0000000u + (uint32_t)k * 0x0AAAAAAAu, a1 = a0 + 0x0AAAAAAAu, rr;
            int32_t lit = k < (int32_t)(((*kv & 127u) * 18u + 63u) / 127u);
            for (rr = lit ? 15u : 16u; rr <= 16u; rr++) {   /* (lit: two strokes, the ink heavier) */
                int32_t r16 = (int32_t)rr << 4;
                cv_aline((cx << 4) + (C2_SINE[(a0 >> 22) & 1023u] * r16 >> 15),
                         (cy << 4) - (C2_SINE[((a0 + 0x40000000u) >> 22) & 1023u] * r16 >> 15),
                         (cx << 4) + (C2_SINE[(a1 >> 22) & 1023u] * r16 >> 15),
                         (cy << 4) - (C2_SINE[((a1 + 0x40000000u) >> 22) & 1023u] * r16 >> 15),
                         lit ? (hot ? T_ACCENT : T_TEXT) : T_LINE);
            }
        }
        if (ui_page == P_LANES && j == 2u) {     /* AMOUNT: its middle marked (64: none) */
            cv_rect(cx - 1, cy - 17, 2, 4, T_TEXT);
        }
    }
    if (ui_event_ms && fm1_ms - ui_event_ms < 2000u)
        cv_text(ink_in(&AF_S, ui_event, 240), 106, &AF_S, ui_event, T_THEME);
    else
        ui_event_ms = 0;
    cv_blit(0, 116);
}

/* ------------------------------------------------------------------- the GLO pages (as CODEX 1) --- */
static uint8_t net_cursor;
static const char *const ROLE_NAME[3] = {"OFF", "DEVICE", "HOST"};
static const char *const BLE_ST_NAME[7] = {"OFF", "ADVERTISING", "SCANNING", "CONNECTING", "CONNECTED", "MIDI READY",
                                           "ERROR"};
static void note_name(char *b, uint32_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char v[8];
    str_cpy(b, NN[n % 12u], 8);
    fmt_int(v, (int32_t)(n / 12u) - 1);
    ui_cat(b, 8, v);
}
static void draw_network(void)
{
    uint32_t st = ble_app_status(), n = ble_app_scan_count(), i;
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, "NETWORK", T_MID);
    cv_text_r(232, 4, &AF_S, "BLE MIDI", T_THEME, T_BG);
#if !FELUCCA_BLE_RUNTIME
    cv_text(ink_in(&AF_M, "NO BLE IN THIS BUILD", 240), 40, &AF_M, "NO BLE IN THIS BUILD", T_TEXT);
    (void)st; (void)n; (void)i;
#else
    {
        static const char *const LBL[4] = {"1 BLE MODE", "2 SCAN", "3 DEVICE", "4 LINK"};
        char val[4][24];
        int rssi = 0, on = st == BLE_APP_ST_READY || st == BLE_APP_ST_CONNECTED;
        const char *sn = BLE_ST_NAME[st < 7u ? st : 6u];
        cv_rect(20, 22, 10, 10, T_ACCENT);
        if (on) cv_line(30, 27, 210, 27, st == BLE_APP_ST_READY ? T_THEME : T_MID);
        if (on || st == BLE_APP_ST_CONNECTING) cv_rect(210, 22, 10, 10, st == BLE_APP_ST_READY ? T_THEME : T_MID);
        else cv_frame(210, 22, 10, 10, T_DIM);
        cv_text(ink_in(&AF_S, sn, 240), 36, &AF_S, sn, on ? T_THEME : T_TEXT);
        str_cpy(val[0], ROLE_NAME[ble_app_mode() % 3u], 24);
        str_cpy(val[1], st == BLE_APP_ST_SCANNING ? "SCANNING" : "START", 24);
        if (n) {
            if (net_cursor >= n) net_cursor = 0;
            if (ble_app_scan_device(net_cursor, val[2], &rssi) != 0 || !val[2][0]) str_cpy(val[2], "UNKNOWN", 24);
        } else
            str_cpy(val[2], "NO DEVICE", 24);
        str_cpy(val[3], sn, 24);
        for (i = 0; i < 4u; i++) {
            int32_t x = (int32_t)(i & 1u) * 120, y = 56 + (int32_t)(i >> 1) * 28;
            cv_text(x + 6, y, &AF_S, LBL[i], T_MID);
            cv_text(x + 6, y + 12, &AF_S, val[i], i == 3u && st == BLE_APP_ST_READY ? T_THEME : T_TEXT);
        }
    }
#endif
    cv_blit(0, 0);
}
static const char *const USB_MODE_NAME[4] = {"OFF", "IN", "OUT", "IN + OUT"};
static void draw_midi(void)
{
    static const char *const LBL[4] = {"1 TRS IN", "2 USB MIDI", "3 RX CHANNEL", "4 TX CHANNEL"};
    char val[4][16], b[24];
    uint32_t i, ext = c2.ext_inc != 0u;
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, "MIDI", T_MID);
    cv_text_r(232, 4, &AF_S, "TEMPO, PORTS", T_THEME, T_BG);
    fmt_int(b, (int32_t)c2.bpm);
    ui_cat(b, sizeof b, ext ? " BPM  CLOCK" : " BPM");
    cv_text(ink_in(&AF_M, b, 240), 18, &AF_M, b, ext ? T_THEME : T_TEXT);
    cv_text(ink_in(&AF_S, "ALGORITHM: THE TEMPO", 240), 40, &AF_S, "ALGORITHM: THE TEMPO", T_MID);
    if (c2.beat < 0x30000000u) cv_rect(222, 22, 8, 8, ext ? T_THEME : T_ACCENT);
    str_cpy(val[0], sys.midi_trs ? "ON" : "OFF", 16);
    str_cpy(val[1], USB_MODE_NAME[sys.midi_usb & 3u], 16);
    if (sys.midi_rx) fmt_int(val[2], sys.midi_rx); else str_cpy(val[2], "ALL", 16);
    fmt_int(val[3], (sys.midi_tx & 15u) + 1);
    for (i = 0; i < 4u; i++) {
        int32_t x = (int32_t)(i & 1u) * 120, y = 58 + (int32_t)(i >> 1) * 28;
        cv_text(x + 6, y, &AF_S, LBL[i], T_MID);
        cv_text(x + 6, y + 12, &AF_S, val[i], T_TEXT);
    }
    cv_blit(0, 0);
}

/* the stacks and the last crash (CODEX 1 v0.4.0) */
#define STK_PAINT 0x5AC3A55Cu
#ifdef FM1_CRASH_MAGIC
extern char _ustack_top[];
#define STK_W(a) ((uint32_t *)(uintptr_t)(a))
static void stacks_paint(void)
{
    uint32_t *p, here = (uint32_t)(uintptr_t)&p;
    for (p = STK_W(_sstack_lo); p < STK_W(_sstack_top); p++) *p = STK_PAINT;
    for (p = STK_W(_ustack_lo); (uint32_t)(uintptr_t)p + 512u < here; p++) *p = STK_PAINT;
}
static uint32_t stack_used(const char *lo, const char *top)
{
    const uint32_t *p = STK_W(lo);
    while (p < STK_W(top) && *p == STK_PAINT) p++;
    return (uint32_t)((uintptr_t)top - (uintptr_t)p);
}
static uint32_t stack_used_s(void) { return stack_used(_sstack_lo, _sstack_top); }
static uint32_t stack_size_s(void) { return (uint32_t)((uintptr_t)_sstack_top - (uintptr_t)_sstack_lo); }
static uint32_t stack_used_u(void) { return stack_used(_ustack_lo, _ustack_top); }
static int crash_record(uint32_t r[4])
{
    if (!ui_boot_crashed || fm1_crash.magic != FM1_CRASH_MAGIC) return 0;
    r[0] = fm1_crash.pc; r[1] = fm1_crash.rets; r[2] = fm1_crash.sp; r[3] = fm1_crash.uptime_ms / 1000u;
    return 1;
}
#else
static void stacks_paint(void) {}
static uint32_t stack_used_s(void) { return 0u; }
static uint32_t stack_size_s(void) { return 1u; }
static uint32_t stack_used_u(void) { return 0u; }
static int crash_record(uint32_t r[4]) { (void)r; return 0; }
#endif
static void ui_hex(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

/* the CHIP page: what the sound code is made of, timed on this chip; the audio's load live */
#define CB_N 2048u
#define CB_TESTS 8u
static volatile int32_t cb_in1 = 1103515245, cb_in2 = 27, cb_out;
static int16_t cb_ram[256];
static uint32_t cb_ns10[CB_TESTS];
static uint8_t cb_done;
static const char *const CB_NAME[CB_TESTS] = {"LOOP + LOAD", "ADD", "MULTIPLY", "MUL 32x32>64", "DIVIDE (VAR)",
                                              "DIVIDE BY 27", "TABLE FLASH", "TABLE SRAM"};
static uint32_t cb_run(uint32_t which)
{
    int32_t v = cb_in1;
    uint32_t i, t0 = fm1_ticks();
    switch (which) {
    case 0: for (i = 0; i < CB_N; i++) v ^= cb_in2; break;
    case 1: for (i = 0; i < CB_N; i++) v = (v ^ cb_in2) + (int32_t)i; break;
    case 2: for (i = 0; i < CB_N; i++) v = (v ^ cb_in2) * 1103515245; break;
    case 3: for (i = 0; i < CB_N; i++) v = (int32_t)(((int64_t)(v ^ cb_in2) * 1431655766) >> 32) + (int32_t)i; break;
    case 4: for (i = 0; i < CB_N; i++) v = ((v ^ cb_in2) & 0x7FFFFFF) / cb_in2 + (int32_t)i; break;
    case 5: for (i = 0; i < CB_N; i++) v = ((v ^ cb_in2) & 0x7FFFFFF) / 27 + (int32_t)i; break;
    case 6: for (i = 0; i < CB_N; i++) v = C2_SINE[(uint32_t)(v ^ cb_in2) & 1023u] + (int32_t)i; break;
    default: for (i = 0; i < CB_N; i++) v = cb_ram[(uint32_t)(v ^ cb_in2) & 255u] + (int32_t)i; break;
    }
    cb_out = v;
    return fm1_ticks() - t0;
}
static void chip_bench(void)
{
    uint32_t k, r, best[CB_TESTS];
    for (k = 0; k < 256u; k++) cb_ram[k] = C2_SINE[k];
    for (k = 0; k < CB_TESTS; k++) {
        best[k] = 0xFFFFFFFFu;
        for (r = 0; r < 9u; r++) { uint32_t t = cb_run(k); best[k] = t < best[k] ? t : best[k]; }
    }
    for (k = 0; k < CB_TESTS; k++) {
        uint32_t t = k ? (best[k] > best[0] ? best[k] - best[0] : 0u) : best[0];
        cb_ns10[k] = t * 10000u / 24u / CB_N;
    }
    cb_done = 1;
}
static void draw_chip(uint32_t half)
{
    char b[40], c[16];
    uint32_t k, k0 = half ? 5u : 0u, k1 = half ? CB_TESTS : 5u, r[4];
    if (!cb_done) chip_bench();
    cv_begin(240, half ? 124 : 116, T_BG);
    if (!half) {
        cv_text(8, 4, &AF_S, "CHIP  AC791N", T_MID);
        cv_text_r(232, 4, &AF_S, "SELECT: AGAIN", T_THEME, T_BG);
    } else
        cv_rect(0, 0, 240, 1, T_LINE);
    if (!half && crash_record(r)) {
        cv_text(8, 24, &AF_S, "LAST RUN CRASHED:", T_ACCENT);
        str_cpy(b, "PC ", sizeof b); ui_hex(c, r[0]); ui_cat(b, sizeof b, c);
        cv_text(8, 42, &AF_S, b, T_TEXT);
        str_cpy(b, "RETS ", sizeof b); ui_hex(c, r[1]); ui_cat(b, sizeof b, c);
        cv_text(8, 60, &AF_S, b, T_TEXT);
        str_cpy(b, "SP ", sizeof b); ui_hex(c, r[2]); ui_cat(b, sizeof b, c);
        ui_cat(b, sizeof b, "  "); fmt_int(c, (int32_t)r[3]); ui_cat(b, sizeof b, c); ui_cat(b, sizeof b, " S");
        cv_text(8, 78, &AF_S, b, T_TEXT);
        cv_blit(0, 0);
        return;
    }
    for (k = k0; k < k1; k++) {
        int32_t y = (half ? 8 : 24) + (int32_t)(k - k0) * 18;
        cv_text(8, y, &AF_S, CB_NAME[k], T_MID);
        fmt_int(b, (int32_t)(cb_ns10[k] / 10u)); ui_cat(b, sizeof b, ".");
        fmt_int(c, (int32_t)(cb_ns10[k] % 10u)); ui_cat(b, sizeof b, c); ui_cat(b, sizeof b, " NS");
        cv_text_r(232, y, &AF_S, b, T_TEXT, T_BG);
    }
    if (half) {
        str_cpy(b, "AUDIO ", sizeof b);
        fmt_int(c, (int32_t)(sys.cpu_q8 * 100u / 256u)); ui_cat(b, sizeof b, c);
        ui_cat(b, sizeof b, "%   PEAK ");
        fmt_int(c, (int32_t)felucca_dbg.max_us); ui_cat(b, sizeof b, c); ui_cat(b, sizeof b, " US");
        cv_text(8, 66, &AF_S, b, T_THEME);
        str_cpy(b, "VOICES ", sizeof b);
        fmt_int(c, (int32_t)sys.voices); ui_cat(b, sizeof b, c);
        ui_cat(b, sizeof b, "  BUDGET ");
        fmt_int(c, (int32_t)c2.budget); ui_cat(b, sizeof b, c);
        cv_text(8, 84, &AF_S, b, T_TEXT);
        str_cpy(b, "U", sizeof b); fmt_int(c, (int32_t)stack_used_u()); ui_cat(b, sizeof b, c);
        ui_cat(b, sizeof b, " S"); fmt_int(c, (int32_t)(stack_used_s() * 100u / stack_size_s())); ui_cat(b, sizeof b, c);
        ui_cat(b, sizeof b, "%");
#if FELUCCA_CPU2
        ui_cat(b, sizeof b, fm1_c1_on ? "  CORE 2 ON" : "  CORE 2 OFF");
#endif
        cv_text(8, 102, &AF_S, b, T_TEXT);
        cv_text_r(232, 102, &AF_S, UI_VERSION, T_DIM, T_BG);
    }
    cv_blit(0, half ? 116u : 0u);
}
static void draw_info(void)                      /* the NETWORK and MIDI pages' lower half: the numbers */
{
    char b[48], v[12];
    cv_begin(240, 124, T_BG);
    cv_rect(0, 0, 240, 1, T_LINE);
    if (sys.last_note < 128u) note_name(b, sys.last_note); else str_cpy(b, "-", sizeof b);
    ui_cat(b, sizeof b, "   OCT ");
    if (sys.octave > 0) ui_cat(b, sizeof b, "+");
    fmt_int(v, sys.octave); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "   VOICES ");
    fmt_int(v, sys.voices); ui_cat(b, sizeof b, v);
    cv_text(ink_in(&AF_S, b, 240), 60, &AF_S, b, T_TEXT);
    if (ui_event_ms && fm1_ms - ui_event_ms < 2000u) str_cpy(b, ui_event, sizeof b);
    else {
        ui_event_ms = 0;
        str_cpy(b, "CPU ", sizeof b);
        fmt_int(v, (int32_t)(sys.cpu_q8 * 100u / 256u)); ui_cat(b, sizeof b, v);
        ui_cat(b, sizeof b, "%   CODEX 2  ");
        ui_cat(b, sizeof b, UI_VERSION);
    }
    cv_text(ink_in(&AF_S, b, 240), 84, &AF_S, b, ui_event_ms ? T_THEME : T_DIM);
    cv_blit(0, 116);
}

static void ui_draw(void)
{
    static uint32_t last;
    if (ui_force) {
        ui_force = 0;
        lcd_fill(0, 0, 240, 240, T_BG);
        last = fm1_ms - 1000u;
    }
    if (fm1_ms - last < 40u)
        return;
    last = fm1_ms;
    switch (sys.page) {
    case PAGE_NETWORK: draw_network(); draw_info(); return;
    case PAGE_MIDI: draw_midi(); draw_info(); return;
    case PAGE_CHIP: draw_chip(0); draw_chip(1); return;
    default: draw_top(); draw_knobs(); return;
    }
}

/* ------------------------------------------------------------------------------------ the opening --- */
/* the book: a leather cover, a gilt rule drawing itself round it, VOYNICH CODEX written a letter at a time, plieuwski
 * at its foot (fixed colours: the book, not the palette). ~4 s; a key or button ends it after 1.5 s */
#define SPLASH_MS 4000u
#define SPLASH_SKIP_MS 1500u
static void draw_splash(void)
{
    lcd_fill(0, 0, 240, 240, 0x2924u);
}
static void splash_anim_frame(uint32_t ms)
{
    static const char *const T1 = "VOYNICH", *const T2 = "CODEX";
    const uint16_t cover = 0x2924u, gold = 0xD5A5u, dim = 0x8B6Bu;
    uint32_t half;
    for (half = 0; half < 2u; half++) {
        int32_t g = clamp((int32_t)ms * 880 / 1500, 0, 880), k;   /* the rule's length round the frame */
        char b[8];
        uint32_t n1 = (uint32_t)clamp(((int32_t)ms - 1200) / 120, 0, 7), n2 = (uint32_t)clamp(((int32_t)ms - 2100) / 120, 0, 5);
        cv_begin(240, half ? 116u : 124u, cover);
        cv_oy = half ? -124 : 0;
        for (k = 0; k < g; k++) {                /* (clockwise from the top left, 220 a side) */
            int32_t s = k / 220, t = k % 220, x = s == 0 ? 10 + t : s == 1 ? 230 : s == 2 ? 230 - t : 10;
            int32_t y = s == 0 ? 10 : s == 1 ? 10 + t : s == 2 ? 230 : 230 - t;
            cv_pset(x, y, gold);
            cv_pset(x + (s == 1 ? -4 : s == 3 ? 4 : 0), y + (s == 0 ? 4 : s == 2 ? -4 : 0), dim);
        }
        str_cpy(b, T1, n1 + 1u);
        cv_text(ink_in(&AF_L, T1, 240), 80, &AF_L, b, gold);
        str_cpy(b, T2, n2 + 1u);
        cv_text(ink_in(&AF_M, T2, 240), 118, &AF_M, b, gold);
        if (ms > 2900u)
            cv_text(ink_in(&AF_S, "plieuwski", 240), 196, &AF_S, "plieuwski", ms > 3300u ? gold : dim);
        cv_oy = 0;
        cv_blit(0, half ? 124u : 0u);
    }
}

/* --------------------------------------------------------------------------------- BLE, core 2 --- */
/* the radio's start with core 2 working crashed CODEX 1 (v0.4.1): core 2 held round it and started again 4 s after
 * (main.c core2_stop / core2_start, v0.4.5); its voices meanwhile on core 0 (C1_ON is 0) */
static void core2_stop(void);
static int core2_start(void);
static uint32_t c1_back_at;
static int ble_mode_safe(uint8_t mode)
{
    int r;
    if (mode == BLE_APP_OFF || ble_app_mode() == mode)
        return ble_app_set_mode(mode);
    core2_stop();
    r = ble_app_set_mode(mode);
    c1_back_at = (fm1_ms + 4000u) | 1u;
    return r;
}
static void c1_back_service(void)
{
    if (c1_back_at && (int32_t)(fm1_ms - c1_back_at) >= 0) {
        c1_back_at = 0;
        if (core2_start() != 0)
            ui_say("CORE 2 STAYS OFF");
    }
}

/* -------------------------------------------------------------------------------------- LEDs --- */
static void led_on(uint8_t *nl, uint32_t id)
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) nl[p] |= (uint8_t)(1u << r);
}
static void ui_leds(void)
{
    static const uint8_t PAGE_BTN[NPAGE] = {B_HOME, B_SCL, B_SCL, B_ENV, B_ENV, B_EDIT, B_FX, B_FX, B_LFO, B_LFO, B_LFO,
                                            B_LFO, B_ARP};
    uint8_t nl[FM1_NCOL];
    uint32_t i, notes = fm1_in.notes, btns = fm1_in.buttons, on_beat = c2.beat < 0x40000000u;
    if (fm1_led_anim_on()) return;
    memset(nl, 0, sizeof nl);
    for (i = 0; i < FM1_NCOL; i++) fm1_led_mid[i] = 0;
    for (i = 0; i < NKEYS; i++) if (notes >> i & 1u) led_on(nl, 14u + i);
    for (i = 0; i < 14u; i++) if (btns >> i & 1u) led_on(nl, i);
    if (sys.octave < 0) led_on(nl, panel.btn[B_OCTDN]);
    if (sys.octave > 0) led_on(nl, panel.btn[B_OCTUP]);
    if (sys.page != PAGE_MORPHIC) led_on(nl, panel.btn[B_GLO]);
    else if (ui_page != P_PLAY) led_on(nl, panel.btn[PAGE_BTN[ui_page]]);
    if (c2.snd.play[0] == C2_PLAY_ARP && (ui_page == P_PLAY || on_beat)) led_on(nl, panel.btn[B_ARP]);
    if (c2.snd.play[0] == C2_PLAY_SEQ && (ui_page == P_PLAY || on_beat)) led_on(nl, panel.btn[B_SEQ]);
    if (c2_play_looping()) {                     /* PLAY: waiting for its beat, a flicker; running, the beat */
        if (c2_play_looping() == 1u ? (fm1_ms >> 6) & 1u : on_beat) led_on(nl, panel.btn[B_PLAY]);
    } else if (ble_app_status() == BLE_APP_ST_READY)
        led_on(nl, panel.btn[B_PLAY]);
#if FELUCCA_CPU2
    if (fm1_c1_on && !c2_play_looping()) nl[LED_PLAY_GREEN_COL] |= (uint8_t)(1u << LED_PLAY_GREEN_ROW);
#endif
    for (i = 0; i < FM1_NCOL; i++) fm1_led[i] = nl[i];
}
static void ui_leds_init(void)
{
    uint8_t nl[FM1_NCOL];
    uint32_t i;
    memset(nl, 0, sizeof nl);
    for (i = 0; i < 14u + NKEYS; i++) led_on(nl, i);
    for (i = 0; i < FM1_NCOL; i++) fm1_led_dim[i] = nl[i];
}

/* ------------------------------------------------------------------------------------- input --- */
static uint32_t enc_t[NE];
static int8_t enc_dir[NE];
static uint8_t enc_speed[NE];
static int32_t ui_enc(uint32_t role)             /* detents, faster as it turns faster (HAWK CHUA's) */
{
    int32_t s = panel_enc(role);
    int8_t d;
    uint32_t dt, n, f = 1;
    if (!s) return 0;
    d = (int8_t)(s > 0 ? 1 : -1);
    dt = fm1_ms - enc_t[role];
    n = (uint32_t)(s > 0 ? s : -s);
    if (d == enc_dir[role] && dt <= 150u) {
        uint32_t rate = n * 1000u / (dt ? dt : 1u);
        f = rate < 12u ? 1u : rate < 24u ? 2u : rate < 40u ? 4u : 8u;
        if (f < enc_speed[role]) f = enc_speed[role] / 2u > f ? enc_speed[role] / 2u : f;
    }
    enc_speed[role] = (uint8_t)f;
    enc_dir[role] = d;
    enc_t[role] = fm1_ms;
    return s * (int32_t)f;
}
static uint8_t wrap(int32_t v, uint32_t n) { return (uint8_t)(((v % (int32_t)n) + (int32_t)n) % (int32_t)n); }

static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0) | rm_btn, j;
    int32_t d;
    int home = (fm1_in.buttons & btn_bit(B_HOME)) != 0u;
    static uint8_t home_tempo;
    rm_btn = 0;
    c1_back_service();
    if (pressed & btn_bit(B_GLO)) {
        sys.page = sys.page == PAGE_MORPHIC ? PAGE_NETWORK : sys.page == PAGE_NETWORK ? PAGE_MIDI :
                   sys.page == PAGE_MIDI ? PAGE_CHIP : PAGE_MORPHIC;
        if (sys.page == PAGE_CHIP) cb_done = 0;
        ui_force = 1;
    }
    if (pressed & btn_bit(B_OCTDN) && sys.octave > OCT_MIN) { sys.octave--; ui_say("OCTAVE DOWN"); }
    if (pressed & btn_bit(B_OCTUP) && sys.octave < OCT_MAX) { sys.octave++; ui_say("OCTAVE UP"); }
    if (pressed & btn_bit(B_SAVE)) ui_say(!flash_ok || settings_save() ? "NOT SAVED" : "SAVED");
    if (pressed & btn_bit(B_PLAY) && sys.page != PAGE_NETWORK) {
        c2_play_loop();
        ui_say(c2.snd.play[0] == C2_PLAY_OFF ? "LOOP: TURN ARP OR SEQ ON" : c2_play_looping() ? "LOOP FROM THE NEXT BEAT" : "LOOP OFF");
    }
    if (home && (d = ui_enc(EN_ALGO)) != 0) {    /* HOME held + ALGORITHM: the tempo, anywhere */
        c2.bpm = (uint32_t)clamp((int32_t)c2.bpm + d, 40, 240);
        home_tempo = 1;
        ui_say(c2.ext_inc ? "THE CLOCK HAS THE TEMPO" : "TEMPO");
    }
    if (sys.page == PAGE_NETWORK) {
        if ((d = ui_enc(EN_K1)) != 0) {
            int32_t mode = clamp((int32_t)ble_app_mode() + d, BLE_APP_OFF, BLE_APP_HOST);
            int r = ble_mode_safe((uint8_t)mode);
            ui_say(r ? "BLE MODE UNAVAILABLE" : mode == BLE_APP_OFF ? "BLE OFF" : mode == BLE_APP_DEVICE ? "BLE DEVICE" : "BLE HOST");
        }
        if (ui_enc(EN_K2) != 0) {
            int r = ble_app_scan_start();
            ui_say(r == 0 ? "BLE SCANNING" : r == -2 ? "BLE: WAIT" : r == -3 ? "BLE: DISCONNECT FIRST" : "BLE: SELECT HOST");
        }
        if ((d = ui_enc(EN_K3)) != 0) {
            uint8_t count = ble_app_scan_count();
            if (count) { net_cursor = wrap((int32_t)net_cursor + d, count); ui_say("BLE DEVICE SELECTED"); }
            else ui_say("BLE: SCAN FIRST");
        }
        if (ui_enc(EN_K4) != 0) {
            uint8_t st = ble_app_status();
            if (st == BLE_APP_ST_CONNECTED || st == BLE_APP_ST_READY || st == BLE_APP_ST_CONNECTING) {
                ble_app_disconnect();
                ui_say("BLE DISCONNECT");
            } else {
                int r = ble_app_connect(net_cursor);
                ui_say(r == 0 ? "BLE CONNECTING" : r == -2 ? "BLE: WAIT" : r == -3 ? "BLE: ALREADY CONNECTED" : "BLE: NO DEVICE");
            }
        }
        return;
    }
    if (sys.page == PAGE_MIDI) {
        if ((d = ui_enc(EN_K1)) != 0) { sys.midi_trs = d > 0; ui_say(sys.midi_trs ? "TRS IN ON" : "TRS IN OFF"); }
        if ((d = ui_enc(EN_K2)) != 0) {
            sys.midi_usb = (uint8_t)clamp((int32_t)sys.midi_usb + (d > 0 ? 1 : -1), 0, 3);
            ui_say(USB_MODE_NAME[sys.midi_usb]);
        }
        if ((d = ui_enc(EN_K3)) != 0) {
            sys.midi_rx = (uint8_t)clamp((int32_t)sys.midi_rx + (d > 0 ? 1 : -1), 0, 16);
            c2_midi_channel(sys.midi_rx);
            ui_say(sys.midi_rx ? "RX CHANNEL" : "RX ALL CHANNELS");
        }
        if ((d = ui_enc(EN_K4)) != 0) { sys.midi_tx = (uint8_t)clamp((int32_t)sys.midi_tx + (d > 0 ? 1 : -1), 0, 15); ui_say("TX CHANNEL"); }
        if (!home && (d = ui_enc(EN_ALGO)) != 0) c2.bpm = (uint32_t)clamp((int32_t)c2.bpm + d, 40, 240);
        return;
    }
    if (sys.page == PAGE_CHIP) {
        if (ui_enc(EN_SELECT) != 0) { cb_done = 0; felucca_dbg.max_us = 0; ui_say("MEASURING"); }
        return;
    }
    {   /* the steps' buttons: open the step, or its next page */
        static const uint8_t NEXT[NPAGE] = {P_BRON, P_FOLD, P_FILTER, P_VCA, P_ADSR, P_SUM, P_ROOM, P_FX, P_LFO2, P_SLOPE,
                                            P_LANES, P_LFO1, P_PLAY};
        uint32_t was = ui_page;
        if (pressed & btn_bit(B_HOME)) ui_page = P_BRON;
        if (pressed & btn_bit(B_SCL)) ui_page = ui_page == P_FILTER || ui_page == P_FOLD ? NEXT[ui_page] : P_FILTER;
        if (pressed & btn_bit(B_ENV)) ui_page = ui_page == P_ADSR || ui_page == P_VCA ? NEXT[ui_page] : P_ADSR;
        if (pressed & btn_bit(B_EDIT)) ui_page = P_SUM;
        if (pressed & btn_bit(B_FX)) ui_page = ui_page == P_FX || ui_page == P_ROOM ? NEXT[ui_page] : P_FX;
        if (pressed & btn_bit(B_LFO)) ui_page = ui_page >= P_LFO1 && ui_page <= P_LANES ? NEXT[ui_page] : P_LFO1;
        for (j = 0; j < 2u; j++) {               /* ARP, SEQ: on in that mode, the page open; again: off */
            uint32_t b = j ? B_SEQ : B_ARP, mode = j ? C2_PLAY_SEQ : C2_PLAY_ARP;
            if (pressed & btn_bit(b)) {
                c2.snd.play[0] = (uint8_t)(c2.snd.play[0] == mode && ui_page == P_PLAY ? C2_PLAY_OFF : mode);
                ui_page = P_PLAY;
                ui_say(c2.snd.play[0] == C2_PLAY_OFF ? "PLAYER OFF" : mode == C2_PLAY_SEQ ? "SEQ" : "ARP");
            }
        }
        if (ui_page != was) { ui_knob = 0xFFu; ui_event_ms = 0; }
    }
    if ((d = ui_enc(EN_PRESET)) != 0) {          /* PRESETS: the sounds */
        patch_load((uint32_t)wrap((int32_t)ui_patch + d, C2_NMODEL));
        ui_say(C2_MODEL_NAME[ui_patch]);
    }
    if ((d = ui_enc(EN_SELECT)) != 0 && ui_page == P_LANES)   /* SELECT: the lane */
        ui_lane = wrap((int32_t)ui_lane + d, C2_NLANE);
    if (!home && !home_tempo && (d = ui_enc(EN_ALGO)) != 0) {   /* ALGORITHM: what the page is */
        static const uint32_t SHAPES = 6u;
        switch (ui_page) {
        case P_BRON: c2.snd.model = wrap((int32_t)c2.snd.model + d, C2_NMODEL); break;
        case P_FX: c2.mix.fx = wrap((int32_t)c2.mix.fx + d, C2_NFX); break;
        case P_ROOM: c2.mix.room = wrap((int32_t)c2.mix.room + d, C2_NROOM); break;
        case P_LFO1: case P_LFO2: {
            uint8_t *sh = &c2.snd.lfo[ui_page - P_LFO1][1];
            *sh = (uint8_t)((uint32_t)wrap((int32_t)((*sh & 127u) * SHAPES >> 7) + d, SHAPES) * 128u / SHAPES + 1u);
            break;
        }
        case P_SLOPE: c2.snd.slope[0] = wrap((int32_t)c2.snd.slope[0] + d, C2_NSLOPE); break;
        case P_PLAY: c2.snd.play[0] = wrap((int32_t)c2.snd.play[0] + d, C2_NPLAY); break;
        default: break;
        }
    }
    if (!home) home_tempo = 0;
    for (j = 0; j < 4u; j++) {                   /* KNOB 1..4: the page's own */
        int list = ui_page == P_LANES && j < 2u;  /* (a lane's source and destination: things, one a detent) */
        if ((d = list ? panel_enc(EN_K1 + j) : ui_enc(EN_K1 + j)) != 0) {
            uint8_t *kv = page_knob(ui_page, j);
            if (!kv) continue;
            if (list)
                *kv = wrap((int32_t)*kv + d, j ? C2_NDST : C2_NSRC);
            else
                *kv = (uint8_t)clamp((int32_t)*kv + d * 2, 0, 127);
            ui_knob = (uint8_t)j;
            ui_knob_ms = fm1_ms;
        }
    }
}
