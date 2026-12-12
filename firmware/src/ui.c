/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the screen, the LEDs, the buttons and the saved settings. Main loop only.
 *
 * The screen is the folio playing, drawn over all of it after the manuscript's pages, living with the sound
 * (folio_ui.c): no numbers, no bars; every knob has its place in the drawing. A word now and then (the folio's
 * name when PRESETS turns, SAVED). The NETWORK page (GLO) has the BLE MIDI settings and, below, the numbers: note,
 * octave, voices, tempo, the second core, the audio load, the version.
 * Controls:
 *   PRESETS   the 128 composed sounds (patches.c; their name a moment); MIDI program change the same
 *   KNOB 1..4 the page's four knobs (the model's own, a module's, the FX's, the filter's), their name a moment
 *   HOME tap opens the VOYNICH MATRIX (four LFO routes across OSC -> FOLD -> X-MOD -> FILTER -> FX -> OUTPUT);
 *         HOME held + ALGORITHM: tempo. In the matrix SELECT chooses a lane; KNOB 1 source, 2 destination,
 *         3 signed amount, 4 LFO master depth
 *   ALGORITHM the model (21); on the FX page the FX hybrid, on the FILTER page the filter world;
 *             with HOME held (and on the NETWORK page): the tempo
 *   OCT- / OCT+ the octave (both held 5 s: update mode, main.c); SAVE keeps all of it
 *   GLO       the NETWORK view (BLE MIDI), connected as on HAWK CHUA's BLE MIDI page: KNOB 1 BLE MODE (OFF, DEVICE,
 *             HOST: turning it starts the radio), KNOB 2 SCAN, KNOB 3 the DEVICE, KNOB 4 LINK (connect / disconnect).
 *             GLO again: back. The radio is off at every power-on (builds without BLE say so) */
#define UI_VERSION FELUCCA_VERSION
#define UI_PALETTE 10u                   /* VELLUM (build/gen/ui_palettes.h): the manuscript's vellum and ink */
#define SET_MAGIC 0x4C494D32u            /* "LIM2" */

static uint8_t fm1_emu;                  /* an emulated FM-1 (a browser's): the main loop paces slower */
static uint8_t ui_force = 1;             /* redraw everything (after the splash, the update screen) */
static char ui_event[24];
static uint32_t ui_event_ms;

static void ui_say(const char *s)        /* the status line, for 2 s */
{
    str_cpy(ui_event, s, sizeof ui_event);
    ui_event_ms = fm1_ms | 1u;
}

static void ui_cat(char *d, uint32_t n, const char *s)
{
    uint32_t i = 0;
    while (i + 1u < n && d[i])
        i++;
    while (i + 1u < n && *s)
        d[i++] = *s++;
    d[i] = 0;
}

static void style_apply(void)
{
    palette_set(UI_PALETTE);
    ui_force = 1;
}

/* ---------------------------------------------------------- settings --- */
typedef struct {
    uint32_t magic;
    int8_t octave;
    uint8_t character, unused_mode, bpm;          /* (LIMINAL's mode: no longer used, kept for the record's layout) */
    uint8_t lvl[4];
    uint8_t coupling, pad[3];
    uint16_t unused_node;                        /* (LIMINAL's SYNAPTIC node, its play model and visual world: no longer */
    uint8_t unused_model, unused_world;          /* used; the record keeps its layout, so older saves still load) */
    uint8_t mods[20];                            /* ADSR VCA SEQ ARP LFO, 4 each (v0.1.2; saved before: the defaults) */
    uint8_t fx_algo, fx[4];                      /* the FX hybrid and its knobs (v0.1.3) */
    uint8_t fold[4];                             /* the FOLD module (v0.1.4) */
    uint8_t filt_world, filt[4], org[4];         /* the filter and the ORGANISM (v0.1.5) */
    uint8_t patch;                               /* the composed sound last chosen (v0.1.8) */
    uint8_t matrix[12];                          /* four persistent modulation lanes */
    uint8_t matrix_logic[6];                     /* HOME logic profile, inversion flags and four input selections */
} settings_t;

static void character_load(uint32_t ch)          /* its levels (the knobs then change them) */
{
    uint32_t j;
    ch %= NCHAR;
    sys.character = (uint8_t)ch;
    for (j = 0; j < 4u; j++)
        sys.lvl[j] = CHARACTERS[ch].lvl[j];
    sys.adsr[0] = CHARACTERS[ch].atk;            /* (the folio's own attack and release; D and S as they were) */
    sys.adsr[3] = CHARACTERS[ch].rel;
}

/* the module pages (VOYNICH CODEX): the folio (OSC), ADSR, VCA, SEQ, ARP, LFO. SELECT turns through them; ENV,
 * SEQ, ARP, LFO open theirs (again: back to the folio). The four knobs act on the page open */
enum { MOD_OSC, MOD_ADSR, MOD_VCA, MOD_SEQ, MOD_ARP, MOD_LFO, MOD_FX, MOD_FOLD, MOD_FILTER, MOD_ORGAN, NMOD };
/* (FOLD: v0.1.4, EDIT; FILTER and ORGANISM: v0.1.5, SCL) */
static const char *const MOD_NAME[NMOD] = {"FOLIO", "ADSR", "VCA", "SEQ", "ARP", "LFO", "FX", "FOLD", "FILTER", "ORGANISM"};
static uint8_t ui_mod;
static uint8_t ui_matrix, matrix_lane, matrix_view, matrix_input;
static const char *const MATRIX_SRC_NAME[11] = {"LFO A", "LFO B", "LFO C", "LFO D", "VELOCITY", "PITCH", "BEAT", "S&H", "SEQ", "ARP", "LOGIC"};
static const char *const MATRIX_DST_NAME[13] = {
    "OSC TIMBRE", "OSC MOTION", "OSC SPACE", "FOLD DRIVE", "FOLD BIAS",
    "X-MOD DEPTH", "FILTER K1", "FILTER K2", "ORGANISM CROSS",
    "FX PARAM 1", "FX PARAM 2", "FX MIX", "OUTPUT LEVEL"
};
static const char *const MOD_KNOB[NMOD][4] = {   /* (the module pages' knobs; FOLIO, FX, FILTER: their own) */
    {"", "", "", ""}, {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}, {"LEVEL", "CURVE", "VELOCITY", "DRIVE"},
    {"STEPS", "RATE", "ACCENT", "FORM / EVOLVE"}, {"MODE", "RATE", "RANGE", "GATE"}, {"RATE", "DEPTH", "SPREAD", "SHAPE"},
    {"", "", "", ""}, {"TYPE", "DRIVE", "BIAS", "MIX"}, {"", "", "", ""}, {"FEEDBACK", "VCM", "CROSS", "HARMONIC"}};
static const char *knob_name(uint32_t m, uint32_t j)   /* the name of KNOB j + 1 on page m */
{
    j &= 3u;
    return m == MOD_OSC ? CHARACTERS[sys.character % NCHAR].kn[j] : m == MOD_FX ? FX_KNOB[sys.fx_algo % NFX][j] :
           m == MOD_FILTER ? FW_KNOB[sys.filt_world % NFW][j] :
           m == MOD_ARP && sys.seq[0] >= 8u && j == 3u ? "LOGIC" : MOD_KNOB[m % NMOD][j];
}
static volatile uint8_t *mod_knobs(uint32_t m)
{
    return m == MOD_ADSR ? sys.adsr : m == MOD_VCA ? sys.vca : m == MOD_SEQ ? sys.seq : m == MOD_ARP ? sys.arp :
           m == MOD_LFO ? sys.lfo : m == MOD_FX ? sys.fx : m == MOD_FOLD ? sys.fold : m == MOD_FILTER ? sys.filt :
           m == MOD_ORGAN ? sys.org : sys.lvl;
}

static void settings_boot(void)          /* power-on, before the audio */
{
    settings_t s;
    uint32_t f = irq_save();
    flash_ok = fl_id_ok(FL_FAR(fl_jedec_ram)());   /* (either flash chip the FM-1 ships with: fm1_flash.h) */
    if (fl_emulated())
        fm1_emu = 1;
    irq_restore(f);
    character_load(CHAR_BOOT);              /* (nothing saved: the first folio of the codex) */
    if (flash_ok) {
    int n;
    memset(&s, 0, sizeof s);
    n = st_load(OBJ_SETTINGS, &s, sizeof s);
    if (n >= (int)__builtin_offsetof(settings_t, unused_node) && s.magic == SET_MAGIC) {
        uint32_t j;
        sys.octave = (int8_t)clamp(s.octave, OCT_MIN, OCT_MAX);
        character_load(s.character % NCHAR);
        sys.bpm = (uint8_t)clamp(s.bpm, 40, 240);
        sys.coupling = s.coupling & 127u;
        for (j = 0; j < 4u; j++)
            sys.lvl[j] = s.lvl[j] & 127u;
        if (n >= (int)__builtin_offsetof(settings_t, mods) + 20)   /* (the modules: saved since v0.1.2) */
            for (j = 0; j < 20u; j++)
                mod_knobs(MOD_ADSR + j / 4u)[j % 4u] = s.mods[j] & 127u;
        if (n >= (int)__builtin_offsetof(settings_t, fx) + 4) {   /* (the FX: since v0.1.3) */
            sys.fx_algo = (uint8_t)(s.fx_algo % NFX);
            for (j = 0; j < 4u; j++)
                sys.fx[j] = s.fx[j] & 127u;
        }
        if (n >= (int)__builtin_offsetof(settings_t, fold) + 4)   /* (FOLD: since v0.1.4) */
            for (j = 0; j < 4u; j++)
                sys.fold[j] = s.fold[j] & 127u;
        if (n >= (int)__builtin_offsetof(settings_t, patch) + 1)   /* (the composed sound: since v0.1.8) */
            sys.patch = (uint8_t)(s.patch % NPATCH);
        if (n >= (int)__builtin_offsetof(settings_t, matrix) + 12)
            for (j = 0; j < 12u; j++)
                sys.matrix[j] = s.matrix[j] & 127u;
        if (n >= (int)__builtin_offsetof(settings_t, matrix_logic) + 6) {
            sys.matrix_logic[0] = s.matrix_logic[0] % 46u;
            sys.matrix_logic[1] = s.matrix_logic[1] & 31u;
            for (j = 0; j < 4u; j++) sys.matrix_logic[2u + j] = s.matrix_logic[2u + j] & 7u;
        }
        if (n >= (int)__builtin_offsetof(settings_t, org) + 4) {   /* (the filter: since v0.1.5) */
            sys.filt_world = (uint8_t)(s.filt_world % NFW);
            for (j = 0; j < 4u; j++) {
                sys.filt[j] = s.filt[j] & 127u;
                sys.org[j] = s.org[j] & 127u;
            }
        }
    }
    }
}

static int settings_save(void)           /* 0 = saved */
{
    settings_t s;
    if (!flash_ok)
        return 1;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC;
    s.octave = sys.octave;
    s.character = sys.character;
    s.bpm = sys.bpm;
    s.coupling = sys.coupling;
    {
        uint32_t j;
        for (j = 0; j < 4u; j++)
            s.lvl[j] = sys.lvl[j];
        for (j = 0; j < 20u; j++)
            s.mods[j] = mod_knobs(MOD_ADSR + j / 4u)[j % 4u];
        s.fx_algo = sys.fx_algo;
        for (j = 0; j < 4u; j++)
            s.fx[j] = sys.fx[j];
        for (j = 0; j < 4u; j++)
            s.fold[j] = sys.fold[j];
        s.filt_world = sys.filt_world;
        s.patch = sys.patch;
        for (j = 0; j < 4u; j++) {
            s.filt[j] = sys.filt[j];
            s.org[j] = sys.org[j];
        }
        for (j = 0; j < 12u; j++)
            s.matrix[j] = sys.matrix[j];
        s.matrix_logic[0] = sys.matrix_logic[0] % 46u;
        s.matrix_logic[1] = sys.matrix_logic[1] & 31u;
        for (j = 0; j < 4u; j++) s.matrix_logic[2u + j] = sys.matrix_logic[2u + j] & 7u;
    }
    return st_save(OBJ_SETTINGS, &s, sizeof s);
}

/* ------------------------------------------------------------ screen --- */
#include "folio_ui.c"                            /* (the folios drawn) */

static void note_name(char *b, uint32_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char v[8];
    str_cpy(b, NN[n % 12u], 8);
    fmt_int(v, (int32_t)(n / 12u) - 1);
    ui_cat(b, 8, v);
}

/* ----------------------------------------------------------- network --- */
enum { PAGE_MORPHIC, PAGE_NETWORK };
static uint8_t net_cursor;                       /* the scanned device KNOB 3 points at (HAWK CHUA's ble_sel) */
static const char *const ROLE_NAME[3] = {"OFF", "DEVICE", "HOST"};
static const char *const BLE_ST_NAME[7] = {"OFF", "ADVERTISING", "SCANNING", "CONNECTING", "CONNECTED", "MIDI READY",
                                           "ERROR"};

static void draw_network(void)                   /* the top, in the NETWORK view: rows 0 .. 115 */
{
    uint32_t st = ble_app_status(), n = ble_app_scan_count(), i;
    char b[40];
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, "NETWORK", T_MID);
    cv_text_r(232, 4, &AF_S, "BLE MIDI", T_THEME, T_BG);
#if !FELUCCA_BLE_RUNTIME
    cv_text(ink_in(&AF_M, "NO BLE IN THIS BUILD", 240), 40, &AF_M, "NO BLE IN THIS BUILD", T_TEXT);
    cv_text(ink_in(&AF_S, "INSTALL VOYNICH-CODEX-BLE", 240), 64, &AF_S, "INSTALL VOYNICH-CODEX-BLE", T_MID);
    (void)st; (void)n; (void)i; (void)b;
#else
    {   /* the two ends: this FM-1 and the peer, a line between them while connected */
        int on = st == BLE_APP_ST_READY || st == BLE_APP_ST_CONNECTED;
        const char *sn = BLE_ST_NAME[st < 7u ? st : 6u];
        cv_rect(20, 22, 10, 10, T_ACCENT);
        if (on)
            cv_line(30, 27, 210, 27, st == BLE_APP_ST_READY ? T_THEME : T_MID);
        if (on || st == BLE_APP_ST_CONNECTING)
            cv_rect(210, 22, 10, 10, st == BLE_APP_ST_READY ? T_THEME : T_MID);
        else
            cv_frame(210, 22, 10, 10, T_DIM);
        cv_text(ink_in(&AF_S, sn, 240), 36, &AF_S, sn, on ? T_THEME : T_TEXT);
    }
    {   /* HAWK CHUA's four cells: 1 BLE MODE, 2 SCAN, 3 DEVICE, 4 LINK (the knobs below them) */
        static const char *const LBL[4] = {"1 BLE MODE", "2 SCAN", "3 DEVICE", "4 LINK"};
        char val[4][24];
        int rssi = 0;
        str_cpy(val[0], ROLE_NAME[ble_app_mode() % 3u], 24);
        str_cpy(val[1], st == BLE_APP_ST_SCANNING ? "SCANNING" : "START", 24);
        if (n) {
            if (net_cursor >= n)
                net_cursor = 0;
            if (ble_app_scan_device(net_cursor, val[2], &rssi) != 0 || !val[2][0])
                str_cpy(val[2], "UNKNOWN", 24);
        } else
            str_cpy(val[2], "NO DEVICE", 24);
        str_cpy(val[3], BLE_ST_NAME[st < 7u ? st : 6u], 24);
        for (i = 0; i < 4u; i++) {
            int32_t x = (int32_t)(i & 1u) * 120, y = 56 + (int32_t)(i >> 1) * 28;
            cv_text(x + 6, y, &AF_S, LBL[i], T_MID);
            cv_text(x + 6, y + 12, &AF_S, val[i], i == 3u && st == BLE_APP_ST_READY ? T_THEME : T_TEXT);
        }
        (void)b;
    }
#endif
    cv_blit(0, 0);
}

static void draw_info(void)                      /* the NETWORK page, rows 116 .. 239: the numbers */
{
    char b[40], v[12];
    cv_begin(240, 124, T_BG);
    cv_rect(0, 0, 240, 1, T_LINE);
    if (sys.last_note < 128u)
        note_name(b, sys.last_note);
    else
        str_cpy(b, "-", sizeof b);
    ui_cat(b, sizeof b, "   OCT ");
    if (sys.octave > 0)
        ui_cat(b, sizeof b, "+");
    fmt_int(v, sys.octave); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "   ");
    fmt_int(v, sys.voices); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "/");
    fmt_int(v, NVOICE); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "   ");
    fmt_int(v, sys.bpm); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, " BPM");
    cv_text(ink_in(&AF_S, b, 240), 84, &AF_S, b, T_TEXT);
    if (ui_event_ms && fm1_ms - ui_event_ms < 2000u)
        str_cpy(b, ui_event, sizeof b);
    else {
        ui_event_ms = 0;
#if FELUCCA_CPU2
        str_cpy(b, fm1_c1_on ? "CORE 2 ON" : sys.cpu2 ? "CORE 2 WAIT" : "CORE 2 OFF", sizeof b);
#else
        str_cpy(b, "ONE CORE", sizeof b);
#endif
        ui_cat(b, sizeof b, "   CPU ");
        fmt_int(v, (int32_t)(sys.cpu_q8 * 100u / 256u)); ui_cat(b, sizeof b, v);
        ui_cat(b, sizeof b, "%   ");
        ui_cat(b, sizeof b, UI_VERSION);
    }
    cv_text(ink_in(&AF_S, b, 240), 104, &AF_S, b, ui_event_ms ? T_THEME : T_DIM);
    cv_blit(0, 116);
}

static void ui_draw(void)
{
    static uint32_t last, shown_top = 0xFFFFFFFFu;
    if (ui_force) {
        ui_force = 0;
        lcd_fill(0, 0, 240, 240, T_BG);
        shown_top = 0;
        folio_fresh();
        last = fm1_ms - 1000u;
    }
    if (fm1_ms - last < 40u)                     /* (~25 frames/s) */
        return;
    last = fm1_ms;
    if (sys.page == PAGE_NETWORK) {
        static uint32_t net_ms;
        if (shown_top != 0xFFFFFFFEu || fm1_ms - net_ms > 100u) {   /* (it changes by itself) */
            net_ms = fm1_ms;
            shown_top = 0xFFFFFFFEu;
            draw_network();
        }
        draw_info();
        return;
    }
    shown_top = 0;
    if (ui_event_ms && fm1_ms - ui_event_ms < 2000u)
        draw_folio(ui_event);
    else {
        ui_event_ms = 0;
        draw_folio(0);
    }
}

/* SPLASH (f1r): an opening folio, not a title card. A living initial grows from a seed:
 * the central stem tapers into a rosette, its six paired leaves widen towards the foot;
 * two manuscript columns and a short rubric keep the page's textual character. */
static void draw_splash(void)
{
    uint32_t half, k;
    for (half = 0; half < 2u; half++) {
        cv_begin(240, half ? 116u : 124u, T_BG);
        cv_oy = half ? -124 : 0;
        fu_vellum();

        /* The opening initial: a narrow upper crown opening into a broad botanical cone. */
        fu_wash(120, 132, 42, 72, fu_green_wash());
        fu_line(120 << 4, 210 << 4, 120 << 4, 70 << 4, T_THEME);
        fu_line(123 << 4, 210 << 4, 123 << 4, 70 << 4, T_THEME);
        for (k = 0; k < 6u; k++) {
            int32_t y = 92 + (int32_t)k * 19;
            int32_t span = 10 + (int32_t)k * 6;
            int32_t L = 16 + (int32_t)k * 3;
            uint32_t left = 0xD0000000u + k * 0x01800000u;
            uint32_t right = 0x30000000u - k * 0x01800000u;
            fu_line(120 << 4, y << 4, (120 - span) << 4, (y - 7) << 4, T_MID);
            fu_line(123 << 4, y << 4, (123 + span) << 4, (y - 7) << 4, T_MID);
            fu_leaf((120 - span) << 4, (y - 7) << 4, left, L << 4, 5600, k & 1u ? T_MID : T_THEME);
            fu_leaf((123 + span) << 4, (y - 7) << 4, right, L << 4, 5600, k & 1u ? T_THEME : T_MID);
        }
        /* The root and seed close the cone; the crown opens as a small rosette. */
        for (k = 0; k < 5u; k++) {
            uint32_t a = k * 0x33333333u + 0x10000000u;
            fu_line(121 << 4, 204 << 4, (121 << 4) + fu_cos(a, (10 + (int32_t)k * 4) << 4),
                    (218 << 4) + fu_sin(a, 6 << 4), T_MID);
        }
        fu_wash(121, 68, 10, 8, fu_green_wash());
        for (k = 0; k < 8u; k++) {
            uint32_t a = k * 0x20000000u;
            fu_leaf(121 << 4, 69 << 4, a, 17 << 4, 4600, k & 1u ? T_THEME : T_ACCENT);
        }
        fu_ellipse(121 << 4, 69 << 4, 5 << 4, 5 << 4, 12, T_ACCENT);

        /* Manuscript text is part of the opening folio, not a modern title overlay:
           uneven columns frame the plant and a short rubric occupies the upper field. */
        fu_script_block(7, 28, 42, 6, 0xF1A1u, T_DIM);
        fu_script_block(191, 28, 42, 6, 0xF1B2u, T_DIM);
        fu_script_block(83, 8, 74, 3, 0xF1E5u, T_THEME);
        fu_script_block(91, 48, 58, 1, 0xF1E6u, T_DIM);
        fu_script_block(8, 205, 58, 2, 0xF1C3u, T_DIM);
        fu_script_block(174, 205, 58, 2, 0xF1D4u, T_DIM);
        cv_oy = 0;
        cv_blit(0, half ? 124u : 0u);
    }
}

/* -------------------------------------------------------------- LEDs --- */
/* The picture is built off-line and written one byte per column (clearing and relighting would let the 10 kHz scan
 * catch the dark gap and flicker). Every LED glows dim (fm1_led_dim), lit while pressed. */
static void led_on(uint8_t *nl, uint32_t id)            /* matrix id: button 0..13, note key 14..40 */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id)
                nl[p] |= (uint8_t)(1u << r);
}

static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL];
    uint32_t i, notes = fm1_in.notes, btns = fm1_in.buttons;
    if (fm1_led_anim_on())                               /* the power-on sweep still runs (hal/fm1_led_anim.h) */
        return;
    memset(nl, 0, sizeof nl);
    for (i = 0; i < NKEYS; i++)
        if ((notes >> i) & 1u)
            led_on(nl, 14u + i);
    for (i = 0; i < 14u; i++)
        if ((btns >> i) & 1u)
            led_on(nl, i);
    if (sys.octave < 0)
        led_on(nl, panel.btn[B_OCTDN]);
    if (sys.octave > 0)
        led_on(nl, panel.btn[B_OCTUP]);
    led_on(nl, panel.btn[sys.page != PAGE_MORPHIC ? B_GLO : B_HOME]);
    if (ble_app_status() == BLE_APP_ST_READY)            /* PLAY (red): a BLE MIDI peer is connected */
        led_on(nl, panel.btn[B_PLAY]);
    if (ui_mod == MOD_FX || sys.fx_algo)                 /* FX: lit while open or playing */
        led_on(nl, panel.btn[B_FX]);
    if (ui_mod == MOD_FILTER || ui_mod == MOD_ORGAN || sys.filt_world || sys.org[0] || sys.org[1] || sys.org[2])
        led_on(nl, panel.btn[B_SCL]);                    /* SCL (FILTER, ORGANISM): lit while open or acting */
    if (ui_mod == MOD_FOLD || sys.fold[0] >= 12u)        /* EDIT (FOLD): lit while open or folding */
        led_on(nl, panel.btn[B_EDIT]);
    if (ui_mod == MOD_ADSR)                              /* the module page open: its button lit */
        led_on(nl, panel.btn[B_ENV]);
    if (ui_mod == MOD_LFO || (sys.lfo[1] && synth_beat < 0x40000000u))   /* (LFO on: it blinks on the beat) */
        led_on(nl, panel.btn[B_LFO]);
    if (ui_mod == MOD_SEQ || sys.seq[0] >= 8u)          /* SEQ, ARP: lit while open or playing */
        led_on(nl, panel.btn[B_SEQ]);
    if (ui_mod == MOD_ARP || sys.arp[0] >= 16u || synth_beat < 0x40000000u)   /* (ARP also blinks the beat) */
        led_on(nl, panel.btn[B_ARP]);
#if FELUCCA_CPU2
    if (fm1_c1_on)                                       /* PLAY's green: the second core is working */
        nl[LED_PLAY_GREEN_COL] |= (uint8_t)(1u << LED_PLAY_GREEN_ROW);
#endif
    for (i = 0; i < FM1_NCOL; i++) {
        fm1_led[i] = nl[i];
        fm1_led_mid[i] = 0;
    }
}

static void ui_leds_init(void)                           /* the idle glow under every LED */
{
    uint8_t nl[FM1_NCOL];
    uint32_t i;
    memset(nl, 0, sizeof nl);
    for (i = 0; i < 14u + NKEYS; i++)
        led_on(nl, i);
    for (i = 0; i < FM1_NCOL; i++)
        fm1_led_dim[i] = nl[i];
}

/* ------------------------------------------------------------- input --- */
/* a knob turned fast goes faster: by how many detents a second it turns the same way (under ~12 one detent one
 * step; then x2, x4, x8: 0 .. 127 in a flick of ~16 detents), slowing again by halves as it slows; one detent still
 * one step (after M-VAVE's fm1_open, app/screen.c read_encoders); every knob and encoder (ui_enc), lists too.
 * Same implementation as hawk-chua (Plieuw/hawk-chua). */
static uint32_t enc_t[NE];
static int8_t enc_dir[NE];
static uint8_t enc_speed[NE];
static int32_t knob_accel(uint32_t role, int32_t s)
{
    int8_t d = (int8_t)(s > 0 ? 1 : -1);
    uint32_t dt = fm1_ms - enc_t[role], n = (uint32_t)(s > 0 ? s : -s), f = 1;
    if (d == enc_dir[role] && dt <= 150u) {     /* (on the same way: its rate, detents a second) */
        uint32_t rate = n * 1000u / (dt ? dt : 1u);
        f = rate < 12u ? 1u : rate < 24u ? 2u : rate < 40u ? 4u : 8u;
        if (f < enc_speed[role])                 /* (slowing: by halves, no jump) */
            f = enc_speed[role] / 2u > f ? enc_speed[role] / 2u : f;
    }
    enc_speed[role] = (uint8_t)f;
    enc_dir[role] = d;
    enc_t[role] = fm1_ms;
    return s * (int32_t)f;
}
static int32_t ui_enc(uint32_t role)            /* every knob and encoder: detents, accelerated */
{
    int32_t s = panel_enc(role);
    return s ? knob_accel(role, s) : 0;
}

static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0) | rm_btn, j;
    int32_t d;
    int home = (fm1_in.buttons & btn_bit(B_HOME)) != 0u;
    rm_btn = 0;
    if (pressed & btn_bit(B_GLO)) {
        sys.page = sys.page == PAGE_MORPHIC ? PAGE_NETWORK : PAGE_MORPHIC;
        ui_matrix = 0;
        ui_force = 1;
    }
    if (sys.page == PAGE_NETWORK) {              /* the NETWORK view: SELECT, PRESETS, PLAY, REC are its own */
        /* (as HAWK CHUA's BLE MIDI page, ui.c page 21: the same calls, the same answers) */
        if ((d = ui_enc(EN_K1)) != 0) {
            int32_t mode = clamp((int32_t)ble_app_mode() + d, BLE_APP_OFF, BLE_APP_HOST);
            int r = ble_app_set_mode((uint8_t)mode);
            ui_say(r ? "BLE MODE UNAVAILABLE" : mode == BLE_APP_OFF ? "BLE OFF" :
                   mode == BLE_APP_DEVICE ? "BLE DEVICE" : "BLE HOST");
        }
        if ((d = ui_enc(EN_K2)) != 0) {
            int r = ble_app_scan_start();
            ui_say(r == 0 ? "BLE SCANNING" : r == -2 ? "BLE: WAIT" :
                   r == -3 ? "BLE: DISCONNECT FIRST" : "BLE: SELECT HOST");
        }
        if ((d = ui_enc(EN_K3)) != 0) {
            uint8_t count = ble_app_scan_count();
            if (count) {
                net_cursor = (uint8_t)(((int32_t)net_cursor + d + 6 * count) % count);
                ui_say("BLE DEVICE SELECTED");
            } else
                ui_say("BLE: SCAN FIRST");
        }
        if ((d = ui_enc(EN_K4)) != 0) {
            uint8_t st = ble_app_status();
            if (st == BLE_APP_ST_CONNECTED || st == BLE_APP_ST_READY || st == BLE_APP_ST_CONNECTING) {
                ble_app_disconnect();
                ui_say("BLE DISCONNECT");
            } else {
                int r = ble_app_connect(net_cursor);
                ui_say(r == 0 ? "BLE CONNECTING" : r == -2 ? "BLE: WAIT" :
                       r == -3 ? "BLE: ALREADY CONNECTED" : "BLE: NO DEVICE");
            }
        }
    }
    if (sys.page == PAGE_MORPHIC && (d = ui_enc(EN_PRESET)) != 0) {   /* PRESETS: the 128 composed sounds */
        patch_apply((uint32_t)((int32_t)sys.patch + (int32_t)NPATCH * 8 + d) % NPATCH);
        ui_say(PATCHES[sys.patch].name);
    }
    if (sys.page == PAGE_MORPHIC && (pressed & btn_bit(B_HOME))) {
        ui_matrix ^= 1u;
        matrix_view = 0;
        ui_force = 1;
        ui_say(ui_matrix ? "VOYNICH MATRIX" : "RETURN TO FOLIO");
    }
    if (sys.page == PAGE_MORPHIC && ui_matrix) {
        if (pressed & btn_bit(B_EDIT)) {
            matrix_view ^= 1u;
            ui_say(matrix_view ? "MATRIX LOGIC" : "MATRIX ROUTES");
            ui_force = 1;
        }
        if (matrix_view) {
            if ((d = ui_enc(EN_SELECT)) != 0)
                matrix_input = (uint8_t)(((int32_t)matrix_input + d + 16) % 4);
            if ((d = ui_enc(EN_K1)) != 0)
                sys.matrix_logic[0] = (uint8_t)(((int32_t)sys.matrix_logic[0] + d + 46 * 8) % 46);
            if ((d = ui_enc(EN_K2)) != 0)
                sys.matrix_logic[2u + matrix_input] = (uint8_t)(((int32_t)sys.matrix_logic[2u + matrix_input] + d + 64) % 8);
            if ((d = ui_enc(EN_K3)) != 0 && (d & 1))
                sys.matrix_logic[1] ^= (uint8_t)(1u << matrix_input);
            if ((d = ui_enc(EN_K4)) != 0 && (d & 1))
                sys.matrix_logic[1] ^= 16u;
        } else {
            if ((d = ui_enc(EN_SELECT)) != 0)
                matrix_lane = (uint8_t)(((int32_t)matrix_lane + d + 32) % 4);
            if ((d = ui_enc(EN_K1)) != 0)
                sys.matrix[matrix_lane * 3u] = (uint8_t)(((int32_t)sys.matrix[matrix_lane * 3u] + d + 128) % 11);
            if ((d = ui_enc(EN_K2)) != 0)
                sys.matrix[matrix_lane * 3u + 1u] = (uint8_t)(((int32_t)sys.matrix[matrix_lane * 3u + 1u] + d + 13 * 16) % 13);
            if ((d = ui_enc(EN_K3)) != 0)
                sys.matrix[matrix_lane * 3u + 2u] = (uint8_t)clamp(sys.matrix[matrix_lane * 3u + 2u] + d * 2, 0, 127);
        }
        if (!matrix_view && (d = ui_enc(EN_K4)) != 0)
            sys.lfo[1] = (uint8_t)clamp(sys.lfo[1] + d * 2, 0, 127);
    }
    if (sys.page == PAGE_MORPHIC && !ui_matrix) { /* module pages: SELECT and their own buttons */
        static const uint8_t BTN[6][2] = {{B_ENV, MOD_ADSR}, {B_SEQ, MOD_SEQ}, {B_ARP, MOD_ARP}, {B_LFO, MOD_LFO},
                                          {B_FX, MOD_FX}, {B_EDIT, MOD_FOLD}};
        uint32_t was = ui_mod;
        if ((d = ui_enc(EN_SELECT)) != 0) {
            if (ui_mod == MOD_FOLD)
                folio_fold_view_step(d);         /* SELECT traverses the FOLD's four linked folios */
            else
                ui_mod = (uint8_t)(((int32_t)ui_mod + d + NMOD * 8) % NMOD);
        }
        for (j = 0; j < 6u; j++)
            if (pressed & btn_bit(BTN[j][0]))
                ui_mod = ui_mod == BTN[j][1] ? MOD_OSC : BTN[j][1];
        if (pressed & btn_bit(B_SCL))            /* SCL: FILTER, again ORGANISM, again back to the folio */
            ui_mod = ui_mod == MOD_FILTER ? MOD_ORGAN : ui_mod == MOD_ORGAN ? MOD_OSC : MOD_FILTER;
        if (ui_mod != was)
            ui_say(ui_mod == MOD_OSC ? CHARACTERS[sys.character % NCHAR].name :
                   ui_mod == MOD_FX ? FX_NAME[sys.fx_algo % NFX] :
                   ui_mod == MOD_FILTER ? FW_NAME[sys.filt_world % NFW] : MOD_NAME[ui_mod]);
    }
    for (j = 0; j < 4u && sys.page == PAGE_MORPHIC && !ui_matrix; j++)   /* (the drawing shows them; the name a moment) */
        if ((d = ui_enc(EN_K1 + j)) != 0) {
            volatile uint8_t *kn = mod_knobs(ui_mod);
            uint32_t was = kn[j] * 13u / 128u;
            kn[j] = (uint8_t)clamp(kn[j] + d * 2, 0, 127);
            if (ui_mod == MOD_FOLD && j == 0u)   /* (the fold's type: its name) */
                ui_say(FOLD_NAME[kn[0] * 13u / 128u]);
            else
                ui_say(knob_name(ui_mod, j));    /* the knob's name, a moment (no number: the drawing shows it) */
            (void)was;
        }
    if ((d = ui_enc(EN_ALGO)) != 0) {         /* ALGORITHM: the model; on the FX page the hybrid, on the FILTER
                                                  * page the world; HOME + ALGORITHM: the tempo (v0.1.8) */
        if (home || sys.page != PAGE_MORPHIC)
            sys.bpm = (uint8_t)clamp(sys.bpm + d, 40, 240);   /* (ARP's light shows the beat) */
        else if (ui_mod == MOD_FX) {
            sys.fx_algo = (uint8_t)(((int32_t)sys.fx_algo + d + NFX * 8) % NFX);
            ui_say(FX_NAME[sys.fx_algo]);
        } else if (ui_mod == MOD_FILTER) {
            sys.filt_world = (uint8_t)(((int32_t)sys.filt_world + d + NFW * 8) % NFW);
            ui_say(FW_NAME[sys.filt_world]);
        } else {
            character_load((uint32_t)((int32_t)sys.character + NCHAR * 8 + d) % NCHAR);
            ui_say(CHARACTERS[sys.character].name);
        }
    }
    if (pressed & btn_bit(B_OCTDN) && sys.octave > OCT_MIN)
        sys.octave--;
    if (pressed & btn_bit(B_OCTUP) && sys.octave < OCT_MAX)
        sys.octave++;
    if (pressed & btn_bit(B_SAVE))
        ui_say(!settings_save() ? "SAVED" : flash_ok ? "SAVE FAILED" : "NO FLASH");
}
