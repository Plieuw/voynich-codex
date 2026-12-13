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
 *             GLO again: the MIDI page (v0.3.1): KNOB 1 TRS IN, KNOB 2 USB MIDI (OFF IN OUT IN+OUT), KNOB 3 RX CHANNEL
 *             (ALL, 1..16), KNOB 4 TX CHANNEL, ALGORITHM the tempo; an external MIDI clock has the tempo over it,
 *             always (keys.c). GLO again: back. The radio is off at every power-on (builds without BLE say so) */
#define UI_VERSION FELUCCA_VERSION
#define UI_PALETTE 10u                   /* VELLUM (build/gen/ui_palettes.h): the manuscript's vellum and ink */
#define SET_MAGIC 0x4C494D32u            /* "LIM2" */

static uint8_t fm1_emu;                  /* an emulated FM-1 (a browser's): the main loop paces slower */
static uint8_t ui_force = 1;             /* redraw everything (after the splash, the update screen) */
static char ui_event[24];
static uint32_t ui_event_ms;

static uint8_t ui_value_led_id = 0xFFu;      /* keyboard key marking the last parameter value */
static uint32_t ui_value_led_ms;            /* refreshed on every parameter-knob movement */
static uint8_t ui_active_knob = 0xFFu;       /* the folio's living text-space focus */
static uint32_t ui_knob_flash_ms;             /* gold glyphs fade after the last turn */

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
    uint8_t rev_algo, rev[4];                     /* independent second FX layer (v0.1.9) */
    uint8_t seq_algo, arp_algo;                  /* the SEQ's and the ARP's engines (v0.2.9) */
    uint8_t slope_algo, slope[4];                /* the SLOPE (v0.3.0) */
    uint8_t midi_mark, midi_trs, midi_usb, midi_rx, midi_tx;   /* the MIDI page (v0.3.1; mark: saved) */
    uint8_t matrix[12];                          /* four persistent modulation lanes */
    uint8_t matrix_logic[6];                     /* HOME logic profile, inversion flags and four input selections */
    uint8_t hand_mark, hand_on, hand_cc[2], hand_inv;   /* the HAND controller (v0.3.7; mark: saved) */
} settings_t;
#define HAND_MARK 0x48u
#define MIDI_MARK 0x5Au
#define FOLD_LAYOUT_MARKER 0xA5u /* saved FOLD controls reordered */
#define FX_LAYOUT_MARKER 0xA6u   /* saved FX controls: MIX first */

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
enum { MOD_OSC, MOD_ADSR, MOD_VCA, MOD_SEQ, MOD_ARP, MOD_LFO, MOD_FX, MOD_FOLD, MOD_FILTER, MOD_ORGAN, MOD_REVERB, MOD_SLOPE, NMOD };
/* (SLOPE: v0.3.0, ENV again) */
/* (FOLD: v0.1.4, EDIT; FILTER and ORGANISM: v0.1.5, SCL) */
static const char *const MOD_NAME[NMOD] = {"FOLIO", "ADSR", "VCA", "SEQ", "ARP", "LFO", "FX", "FOLD", "FILTER", "ORGANISM", "REVERB", "SLOPE"};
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
    {"", "", "", ""}, {"DRY", "DRIVE", "BIAS", "TYPE"}, {"", "", "", ""}, {"FEEDBACK", "VCM", "CROSS", "HARMONIC"},
    {"", "", "", ""}, {"RISE", "FALL", "DEPTH", "DEST"}};   /* (REVERB: REV_KNOB, fx.c) */
static const char *knob_name(uint32_t m, uint32_t j)   /* the name of KNOB j + 1 on page m */
{
    j &= 3u;
    return m == MOD_OSC ? CHARACTERS[sys.character % NCHAR].kn[j] : m == MOD_FX ? FX_KNOB[sys.fx_algo % NFX][j] :
           m == MOD_REVERB ? REV_KNOB[sys.rev_algo % NREV][j] :
           m == MOD_SEQ ? SEQ_KNOB[sys.seq_algo % NSEQ][j] : m == MOD_ARP && sys.seq[0] >= 8u && j == 3u ? "LOGIC" : m == MOD_ARP ? ARP_KNOB[sys.arp_algo % NARP][j] :
           m == MOD_FILTER ? FW_KNOB[sys.filt_world % NFW][j] : MOD_KNOB[m % NMOD][j];
}
static volatile uint8_t *mod_knobs(uint32_t m)
{
    return m == MOD_ADSR ? sys.adsr : m == MOD_VCA ? sys.vca : m == MOD_SEQ ? sys.seq : m == MOD_ARP ? sys.arp :
           m == MOD_LFO ? sys.lfo : m == MOD_FX ? sys.fx : m == MOD_FOLD ? sys.fold : m == MOD_FILTER ? sys.filt :
           m == MOD_ORGAN ? sys.org : m == MOD_REVERB ? sys.rev : m == MOD_SLOPE ? sys.slope : sys.lvl;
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
            if (s.unused_model != FX_LAYOUT_MARKER) { uint8_t old_mix = sys.fx[3]; sys.fx[3] = sys.fx[2]; sys.fx[2] = sys.fx[1]; sys.fx[1] = sys.fx[0]; sys.fx[0] = old_mix; }
        }
        if (n >= (int)__builtin_offsetof(settings_t, fold) + 4) { /* (FOLD: since v0.1.4) */
            for (j = 0; j < 4u; j++)
                sys.fold[j] = s.fold[j] & 127u;
            if (s.unused_model != FOLD_LAYOUT_MARKER && s.unused_model != FX_LAYOUT_MARKER) {
                uint8_t old_type = sys.fold[0];
                sys.fold[0] = sys.fold[3];
                sys.fold[3] = old_type;
            }
        }
        if (n >= (int)__builtin_offsetof(settings_t, patch) + 1)   /* (the composed sound: since v0.1.8) */
            sys.patch = (uint8_t)(s.patch % NPATCH);
        if (n >= (int)__builtin_offsetof(settings_t, rev) + 4) {
            sys.rev_algo = (uint8_t)(s.rev_algo % NREV);
            for (j = 0; j < 4u; j++)
                sys.rev[j] = s.rev[j] & 127u;
        }
        if (n >= (int)__builtin_offsetof(settings_t, arp_algo) + 1) {   /* (the players' engines: since v0.2.9) */
            sys.seq_algo = (uint8_t)(s.seq_algo % NSEQ);
            sys.arp_algo = (uint8_t)(s.arp_algo % NARP);
        }
        if (n >= (int)__builtin_offsetof(settings_t, midi_tx) + 1 && s.midi_mark == MIDI_MARK) {   /* (v0.3.1) */
            sys.midi_trs = (uint8_t)(s.midi_trs & 1u);
            sys.midi_usb = (uint8_t)(s.midi_usb & 3u);
            sys.midi_rx = (uint8_t)(s.midi_rx % 17u);
            sys.midi_tx = (uint8_t)(s.midi_tx & 15u);
        }
        if (n >= (int)__builtin_offsetof(settings_t, slope) + 4) {   /* (the SLOPE: since v0.3.0) */
            sys.slope_algo = (uint8_t)(s.slope_algo % NSLOPE);
            for (j = 0; j < 4u; j++)
                sys.slope[j] = s.slope[j] & 127u;
        }
        if (n >= (int)__builtin_offsetof(settings_t, matrix) + 12)
            for (j = 0; j < 12u; j++)
                sys.matrix[j] = s.matrix[j] & 127u;
        if (n >= (int)__builtin_offsetof(settings_t, matrix_logic) + 6) {
            sys.matrix_logic[0] = s.matrix_logic[0] % 46u;
            sys.matrix_logic[1] = s.matrix_logic[1] & 31u;
            for (j = 0; j < 4u; j++) sys.matrix_logic[2u + j] = s.matrix_logic[2u + j] & 7u;
        }
        if (n >= (int)__builtin_offsetof(settings_t, hand_inv) + 1 && s.hand_mark == HAND_MARK) {   /* (v0.3.7) */
            sys.hand_on = (uint8_t)(s.hand_on & 1u);
            sys.hand_cc[0] = (uint8_t)(s.hand_cc[0] % 121u);
            sys.hand_cc[1] = (uint8_t)(s.hand_cc[1] % 121u);
            sys.hand_inv = (uint8_t)(s.hand_inv & 3u);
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
    rev_reset();                              /* initialise the second FX layer before the audio IRQ starts */
}

static int settings_save(void)           /* 0 = saved */
{
    settings_t s;
    if (!flash_ok)
        return 1;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC;
    s.unused_model = FX_LAYOUT_MARKER;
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
        s.rev_algo = sys.rev_algo;
        s.seq_algo = sys.seq_algo;
        s.arp_algo = sys.arp_algo;
        s.slope_algo = sys.slope_algo;
        s.midi_mark = MIDI_MARK;
        s.midi_trs = sys.midi_trs;
        s.midi_usb = sys.midi_usb;
        s.midi_rx = sys.midi_rx;
        s.midi_tx = sys.midi_tx;
        for (j = 0; j < 4u; j++)
            s.slope[j] = sys.slope[j];
        for (j = 0; j < 4u; j++)
            s.rev[j] = sys.rev[j];
        for (j = 0; j < 4u; j++) {
            s.filt[j] = sys.filt[j];
            s.org[j] = sys.org[j];
        }
        for (j = 0; j < 12u; j++)
            s.matrix[j] = sys.matrix[j];
        s.matrix_logic[0] = sys.matrix_logic[0] % 46u;
        s.matrix_logic[1] = sys.matrix_logic[1] & 31u;
        for (j = 0; j < 4u; j++) s.matrix_logic[2u + j] = sys.matrix_logic[2u + j] & 7u;
        s.hand_mark = HAND_MARK;
        s.hand_on = sys.hand_on;
        s.hand_cc[0] = sys.hand_cc[0];
        s.hand_cc[1] = sys.hand_cc[1];
        s.hand_inv = sys.hand_inv;
    }
    return st_save(OBJ_SETTINGS, &s, sizeof s);
}

/* ------------------------------------------------------------ screen --- */
/* Input state shared with the manuscript renderer; main-loop owned, never read by the audio ISR. */
static uint8_t folio_hand_pos, folio_hand_live;
#include "folio_ui.c"                            /* (the folios drawn) */

/* A small marginal apparatus shared by the non-synthesis folios. The original FM-1
 * controls and text remain untouched; only the page furniture is redrawn in the
 * manuscript's ink grammar. folio selects the illustration family, not a decoded meaning. */
static void ui_folio_frame(uint32_t h, uint32_t folio)
{
    int32_t yb = (int32_t)h - 8;
    uint32_t i, k;
    cv_frame(1, 1, 238, (int32_t)h - 2, T_DIM);
    cv_line(5, 17, 235, 17, T_MID);
    cv_line(5, yb, 235, yb, T_TINT);
    /* Four small marginal emblems; they stay outside the control/value columns. */
    for (i = 0; i < 4u; i++) {
        int32_t x = (i & 1u) ? 230 : 10;
        int32_t y = (i & 2u) ? yb - 3 : 8;
        if (folio >= 85u && folio <= 86u) {
            fu_ellipse(x << 4, y << 4, 5 << 4, 5 << 4, 12, T_THEME);
            for (k = 0; k < 6u; k++) {
                uint32_t a = k * 0x2AAAAAAAu;
                int32_t px = x + fu_cos(a, 7 << 4) / 16;
                int32_t py = y + fu_sin(a, 7 << 4) / 16;
                fu_ellipse(px << 4, py << 4, 2 << 4, 2 << 4, 8, T_TINT);
            }
            fu_dot(x, y, 1, T_ACCENT);
        } else if (folio >= 67u && folio <= 74u) {
            fu_ellipse(x << 4, y << 4, 4 << 4, 4 << 4, 12, T_THEME);
            for (k = 0; k < 8u; k++) {
                uint32_t a = k * 0x20000000u;
                fu_line(x << 4, y << 4, (x << 4) + fu_cos(a, 7 << 4),
                        (y << 4) + fu_sin(a, 7 << 4), T_TINT);
            }
            fu_dot(x, y, 2, T_ACCENT);
        } else if (folio >= 103u) {
            fu_line(x << 4, (y - 5) << 4, x << 4, (y + 5) << 4, T_THEME);
            fu_line((x - 5) << 4, y << 4, (x + 5) << 4, y << 4, T_THEME);
            fu_line((x - 3) << 4, (y - 3) << 4, (x + 3) << 4, (y + 3) << 4, T_TINT);
            fu_line((x - 3) << 4, (y + 3) << 4, (x + 3) << 4, (y - 3) << 4, T_TINT);
            fu_dot(x, y, 1, T_ACCENT);
        } else {
            fu_line(x << 4, (y + 6) << 4, x << 4, (y - 6) << 4, T_THEME);
            fu_line(x << 4, y << 4, (x - 5) << 4, (y - 3) << 4, T_TINT);
            fu_line(x << 4, y << 4, (x + 5) << 4, (y - 3) << 4, T_TINT);
            fu_ellipse((x - 4) << 4, (y - 3) << 4, 3 << 4, 2 << 4, 8, T_MID);
            fu_ellipse((x + 4) << 4, (y - 3) << 4, 3 << 4, 2 << 4, 8, T_MID);
            fu_dot(x, y - 6, 1, T_ACCENT);
        }
    }
}

static void note_name(char *b, uint32_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char v[8];
    str_cpy(b, NN[n % 12u], 8);
    fmt_int(v, (int32_t)(n / 12u) - 1);
    ui_cat(b, 8, v);
}

/* ----------------------------------------------------------- network --- */
enum { PAGE_MORPHIC, PAGE_NETWORK, PAGE_MIDI, PAGE_CHIP };
static uint8_t net_cursor;                       /* the scanned device KNOB 3 points at (HAWK CHUA's ble_sel) */
static const char *const ROLE_NAME[3] = {"OFF", "DEVICE", "HOST"};
static const char *const BLE_ST_NAME[7] = {"OFF", "ADVERTISING", "SCANNING", "CONNECTING", "CONNECTED", "MIDI READY",
                                           "ERROR"};

static void draw_network(void)                   /* the top, in the NETWORK view: rows 0 .. 115 */
{
    uint32_t st = ble_app_status(), n = ble_app_scan_count(), i;
    char b[40];
    cv_begin(240, 116, T_BG);
    ui_folio_frame(116u, 68u);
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
        fu_ellipse(25 << 4, 27 << 4, 5 << 4, 5 << 4, 12, T_ACCENT);
        fu_dot(25, 27, 2, T_ACCENT);
        if (on)
            cv_line(30, 27, 210, 27, st == BLE_APP_ST_READY ? T_THEME : T_MID);
        fu_ellipse(215 << 4, 27 << 4, 5 << 4, 5 << 4, 12,
                   on || st == BLE_APP_ST_CONNECTING ? (st == BLE_APP_ST_READY ? T_THEME : T_MID) : T_DIM);
        if (on || st == BLE_APP_ST_CONNECTING)
            fu_dot(215, 27, 2, st == BLE_APP_ST_READY ? T_THEME : T_MID);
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
        /* Four marginal stations joined as one hand-drawn conduit, not four interface tiles. */
        {
            static const int16_t nx[4] = {28, 207, 48, 187}, ny[4] = {57, 57, 91, 91};
            cv_line(34, 57, 201, 57, T_DIM);
            cv_line(207, 63, 193, 91, T_DIM);
            cv_line(181, 91, 54, 91, T_DIM);
            cv_line(48, 85, 28, 63, T_DIM);
            for (i = 0; i < 4u; i++) {
                int32_t x = nx[i], y = ny[i];
                uint16_t ink = i == 3u && st == BLE_APP_ST_READY ? T_ACCENT : T_TINT;
                fu_ellipse(x << 4, y << 4, 7 << 4, 7 << 4, 12, ink);
                fu_ellipse(x << 4, y << 4, 3 << 4, 3 << 4, 8, T_MID);
                fu_dot(x, y, i == 3u && st == BLE_APP_ST_READY ? 2 : 1, ink);
                if (i & 1u) {
                    cv_text_r(x - 10, y - 13, &AF_S, LBL[i], T_MID, T_BG);
                    cv_text_r(x - 10, y + 8, &AF_S, val[i], i == 3u && st == BLE_APP_ST_READY ? T_THEME : T_TEXT, T_BG);
                } else {
                    cv_text(x + 10, y - 13, &AF_S, LBL[i], T_MID);
                    cv_text(x + 10, y + 8, &AF_S, val[i], T_TEXT);
                }
            }
        }
        (void)b;
    }
#endif
    cv_blit(0, 0);
}

static const char *const USB_MODE_NAME[4] = {"OFF", "IN", "OUT", "IN + OUT"};
static const char *const CLK_SRC_NAME[4] = {"INTERNAL", "USB CLOCK", "TRS CLOCK", "BLE CLOCK"};
static void draw_midi(void)                      /* the MIDI page (v0.3.1), the top: rows 0 .. 115 */
{
    static const char *const LBL[4] = {"1 TRS IN", "2 USB MIDI", "3 RX CHANNEL", "4 TX CHANNEL"};
    char val[4][16], b[24], v[12];
    uint32_t i, ext = sys.bpm_ext != 0u;
    cv_begin(240, 116, T_BG);
    ui_folio_frame(116u, 107u);
    cv_text(8, 4, &AF_S, "MIDI", T_MID);
    cv_text_r(232, 4, &AF_S, "TEMPO, PORTS", T_THEME, T_BG);
    fmt_int(b, ext ? sys.bpm_ext : sys.bpm);     /* the tempo that plays, large; where it comes from under it */
    ui_cat(b, sizeof b, " BPM");
    cv_text(ink_in(&AF_M, b, 240), 18, &AF_M, b, ext ? T_THEME : T_TEXT);
    str_cpy(b, CLK_SRC_NAME[sys.clk_src & 3u], sizeof b);
    if (ext) {
        ui_cat(b, sizeof b, "  (INT ");
        fmt_int(v, sys.bpm); ui_cat(b, sizeof b, v);
        ui_cat(b, sizeof b, ")");
    }
    cv_text(ink_in(&AF_S, b, 240), 40, &AF_S, b, ext ? T_THEME : T_MID);
    if (synth_beat < 0x30000000u) {              /* the beat: a small living star */
        fu_ellipse(226 << 4, 26 << 4, 4 << 4, 4 << 4, 12, ext ? T_THEME : T_ACCENT);
        fu_dot(226, 26, 2, ext ? T_THEME : T_ACCENT);
    }
    str_cpy(val[0], sys.midi_trs ? "ON" : "OFF", 16);
    str_cpy(val[1], USB_MODE_NAME[sys.midi_usb & 3u], 16);
    if (sys.midi_rx) fmt_int(val[2], sys.midi_rx); else str_cpy(val[2], "ALL", 16);
    fmt_int(val[3], (sys.midi_tx & 15u) + 1);
    /* Four ports are marginal stations around the living tempo, rather than a settings grid. */
    {
        static const int16_t mx[4] = {25, 215, 25, 215}, my[4] = {65, 65, 96, 96};
        cv_line(32, 65, 208, 65, T_DIM);
        cv_line(215, 72, 215, 89, T_DIM);
        cv_line(208, 96, 32, 96, T_DIM);
        cv_line(25, 89, 25, 72, T_DIM);
        for (i = 0; i < 4u; i++) {
            int32_t x = mx[i], y = my[i];
            uint16_t ink = (i == 0u && sys.midi_trs) || (i == 1u && sys.midi_usb) ? T_ACCENT : T_TINT;
            fu_ellipse(x << 4, y << 4, 7 << 4, 7 << 4, 12, ink);
            fu_ellipse(x << 4, y << 4, 2 << 4, 2 << 4, 8, T_MID);
            fu_dot(x, y, 1, ink);
            if (i & 1u) {
                cv_text_r(x - 10, y - 13, &AF_S, LBL[i], T_MID, T_BG);
                cv_text_r(x - 10, y + 8, &AF_S, val[i], T_TEXT, T_BG);
            } else {
                cv_text(x + 10, y - 13, &AF_S, LBL[i], T_MID);
                cv_text(x + 10, y + 8, &AF_S, val[i], T_TEXT);
            }
        }
    }
    cv_blit(0, 0);
}

/* the HAND meter (v0.3.2), on the NETWORK page under the BLE cells, in HOST mode with a device chosen (KNOB 3):
 * its signal strength, report by report, to see on the FM-1 what a hand near it does. S = 255 - (gain + fine) of the
 * RSSI word (bigger: stronger, as ble_scan_strength reads it, inferred); the line is the last 96 reports, scaled
 * between their lowest and highest; HAND the value a control would get from it (the newest against that range,
 * smoothed). Numbers are fine here: this is the GLO page */
static uint8_t net_meter_idx = 0xFFu;
/* the HAND controller (v0.3.7, the user's wish 13 Dec: the Bluetooth hand controller, to two MIDI CCs). The chosen
 * device's signal (the HAND meter, HOST mode) as a hand near the FM-1 moves it: S = 255 - (gain + fine) of each new
 * report; the range learns itself (the lowest and highest seen, each creeping back towards the signal over ~half a
 * minute, at least 6 apart so noise is not blown up), the value is smoothed, held near its ends (a dead zone of 3 at
 * either end) and sent only when it moves by 2 or more, at most every 15 ms, as two MIDI CCs (CC A, CC B; either may
 * be turned round): through keys.c as if they came in (the XG map: CC 74 FILTER A, CC 71 FILTER B ...) and out on USB
 * and BLE MIDI when MIDI out is on. Main loop. NETWORK page: PLAY on / off, SELECT CC A, PRESETS CC B, REC which
 * one is turned round. With no report for a second it holds. */
static int32_t hand_lo_q8, hand_hi_q8, hand_sm_q8;
static uint32_t hand_t_seen, hand_sent_ms;
static uint8_t ui_boot_crashed, ui_boot_clean = 1;   /* main.c: this boot followed a crash; a clean one */
static uint8_t hand_have, hand_pos, hand_last[2] = {0xFFu, 0xFFu};
static const char *hand_cc_name(uint32_t cc)
{
    switch (cc) {
    case 1: return "LFO DEPTH";      case 7: return "LEVEL";        case 11: return "EXPRESSION";
    case 16: return "KNOB 1";        case 17: return "KNOB 2";      case 18: return "KNOB 3";
    case 19: return "KNOB 4";        case 20: return "FX MIX";      case 21: return "FX 1";
    case 22: return "FX 2";          case 23: return "FX 3";        case 71: return "FILTER B";
    case 72: return "RELEASE";       case 73: return "ATTACK";      case 74: return "FILTER A";
    case 75: return "DECAY";         case 76: return "LFO RATE";    case 77: return "LFO DEPTH";
    case 80: return "SLOPE RISE";    case 81: return "SLOPE FALL";  case 82: return "SLOPE DEPTH";
    case 83: return "SLOPE DEST";    case 91: return "REVERB";      case 93: return "FX MIX";
    case 94: return "FOLD DRY";      default: return "CC";
    }
}
/* MODEL (CC A / B at 120, the default; the user, 13 Dec: the right parameters per oscillator model): the hand plays
 * the two of the folio's own knobs that open its sound most, each over the range where it does (knob, low, high), sent
 * as CC 16..19 (XG general purpose: the folio's knobs), so it goes out the same way. Pitch ratios, stage counts and
 * mode switches are left out: they jump. Indexed by the model (CHARACTERS) */
#define HAND_MODEL 120u
static const uint8_t HAND_MAP[NCHAR][2][3] = {
    {{0, 30, 110}, {1, 10, 100}},    /* HERBARIUM: REACH, WIND */
    {{0, 0, 127}, {3, 0, 100}},      /* ASTRA: ENTROPY, SUB */
    {{0, 10, 100}, {1, 0, 127}},     /* ROSETTA: POSITION, MIRROR */
    {{1, 0, 127}, {3, 10, 110}},     /* BALNEA: THICK, TENSION */
    {{1, 0, 127}, {3, 0, 110}},      /* PHYLLOTAXIS FOLD: SYMMETRY, CROSS-MOD */
    {{0, 10, 120}, {3, 0, 110}},     /* ROOT DISTORTION: CURVATURE, SATURATION */
    {{1, 20, 127}, {2, 0, 110}},     /* BLOOM MULTIPLIER: BLOOM DEPTH, SPREAD */
    {{0, 10, 120}, {1, 0, 127}},     /* CHEBYSHEV BLOOM: HARMONICS, ODD/EVEN */
    {{0, 0, 100}, {2, 0, 90}},       /* ROOT CHAOS: COUPLING, FEEDBACK */
    {{1, 0, 127}, {3, 0, 100}},      /* ASTRA DUAL PHASE: PHASE DIST, CROSS-PM */
    {{1, 0, 110}, {3, 0, 80}},       /* ORBITAL FM: INDEX, FEEDBACK */
    {{1, 0, 127}, {3, 0, 127}},      /* ZODIAC RINGMOD: RING / AM, SIDEBAND */
    {{1, 0, 127}, {2, 10, 120}},     /* VECTOR PHASE TERRAIN: TERRAIN, ORBIT */
    {{0, 0, 127}, {3, 0, 110}},      /* ROSETTA HARMONIC FOLD: FOLD, REFOLD */
    {{0, 0, 120}, {1, 0, 100}},      /* ROSETTA CROSS-MOD: CROSS-PM, FEEDBACK */
    {{0, 0, 127}, {3, 10, 127}},     /* MODAL ARCHITECTURE: STRUCTURE, EXCITATION */
    {{1, 0, 110}, {2, 0, 110}},      /* FRACTAL PHASE: AMOUNT, EVOLVE */
    {{0, 0, 127}, {1, 10, 120}},     /* HYDROPHONE: PRESSURE, RESONANCE */
    {{2, 20, 120}, {3, 10, 127}},    /* TUBE NETWORK: REFLECTION, EXCITATION */
    {{1, 10, 127}, {2, 20, 120}},    /* MERIDIAN PULSE: PULSE, RESONANCE */
    {{1, 0, 120}, {2, 0, 120}},      /* VOYNICH COMPLEX: MOD, FOLD */
    {{1, 0, 120}, {3, 0, 110}},      /* ANIMISTIC: CROSS, RETURN */
    {{1, 0, 127}, {3, 0, 127}},      /* TRIPTYCH: WEAVE, BALANCE */
    {{1, 0, 127}, {2, 0, 120}},      /* FOLD CASCADE: BEND, COUPLING */
    {{0, 10, 127}, {2, 0, 127}},     /* MEDICINE: POTENCY, BLEND */
    {{1, 0, 127}, {2, 0, 127}},      /* RELIGION: CHOIR, HALO */
    {{1, 20, 127}, {2, 20, 127}},    /* SERGE TRIPLEX: COUPLING, FOLD */
    {{0, 0, 127}, {2, 20, 127}},     /* SERGE MIRROR: SHAPE, FOLD */
    {{1, 10, 127}, {2, 20, 127}},    /* SERGE RUNG: RUNG, FOLD */
    {{1, 20, 127}, {2, 20, 127}},    /* SERGE TRIPLE: COUPLING, FOLD */
    {{1, 0, 127}, {2, 20, 127}},     /* SERGE SLOPE: SLOPE, FOLD */
    {{1, 10, 127}, {2, 20, 127}},    /* SERGE WAVE MULT: MULTIPLY, FOLD */
};
static uint8_t hand_model = 0xFFu;               /* (the model the last values were for) */
/* the page's own (v0.3.8, the user: the hand changes the parameters of the page on the screen): two knobs of each
 * module page and their ranges (knob, low, high); the folio: HAND_MAP. Written as the page's knobs are (main loop) */
static const uint8_t HAND_PAGE[NMOD][2][3] = {
    {{0, 0, 0}, {0, 0, 0}},          /* FOLIO: HAND_MAP */
    {{0, 0, 100}, {3, 0, 127}},      /* ADSR: ATTACK, RELEASE */
    {{3, 0, 127}, {1, 0, 127}},      /* VCA: DRIVE, CURVE */
    {{2, 0, 127}, {1, 20, 110}},     /* SEQ: ACCENT, RATE */
    {{2, 0, 127}, {3, 10, 127}},     /* ARP: RANGE, GATE */
    {{0, 0, 127}, {1, 0, 127}},      /* LFO: RATE, DEPTH */
    {{1, 0, 127}, {2, 0, 127}},      /* FX: its first two (MIX stays) */
    {{1, 0, 127}, {2, 0, 127}},      /* FOLD: DRIVE, BIAS */
    {{0, 10, 127}, {1, 0, 120}},     /* FILTER: its first two (cutoff, resonance or its world's pair) */
    {{0, 0, 110}, {2, 0, 127}},      /* ORGANISM: FEEDBACK, CROSS */
    {{1, 0, 127}, {2, 0, 127}},      /* REVERB: its second and third (MIX stays) */
    {{0, 0, 127}, {1, 0, 127}},      /* SLOPE: RISE, FALL */
};
static uint8_t hand_page;                        /* the module page the hand plays (the last one on the screen) */
static uint32_t hand_air_n;
static void hand_target(uint32_t which, uint32_t *knob, uint32_t *lo, uint32_t *hi)
{
    const uint8_t *m = hand_page == MOD_OSC ? HAND_MAP[sys.character % NCHAR][which] : HAND_PAGE[hand_page % NMOD][which];
    *knob = m[0]; *lo = m[1]; *hi = m[2];
}
static const char *hand_dest_name(uint32_t which)   /* what A / B moves now, in words */
{
    uint32_t kn, lo, hi;
    if (sys.hand_cc[which] < HAND_MODEL)
        return hand_cc_name(sys.hand_cc[which]);
    hand_target(which, &kn, &lo, &hi);
    return knob_name(hand_page, kn);
}
static void hand_send(uint32_t which, uint32_t v)
{
    uint32_t ch = sys.midi_tx & 15u, cc = sys.hand_cc[which] % 121u;
    if (cc >= HAND_MODEL) {                      /* the page's own knob, over its range, as the knob would */
        uint32_t kn, lo, hi;
        volatile uint8_t *a = hand_page == MOD_OSC ? sys.lvl : mod_knobs(hand_page);
        hand_target(which, &kn, &lo, &hi);
        a[kn & 3u] = (uint8_t)(lo + (v * (hi - lo) + 63u) / 127u);
        return;
    }
    midi_enqueue_at(0x0Bu | (0xB0u | ch) << 8 | cc << 16 | (v & 127u) << 24, 4u, fm1_ms);   /* (a fixed CC: source 4) */
}
/* the hand's signal: the one device chosen on the NETWORK page when there is one, else the AIR (every device
 * around, ble_app_air): a hand near the FM-1 makes it larger. -1: nothing new */
static int hand_signal(int32_t *sv)
{
    uint16_t w[1];
    uint32_t age, t, n;
    if (ble_app_meter(w, 1u, &age) != 0u && age < 1000u) {
        t = fm1_ms - age;
        if (hand_have && t == hand_t_seen)
            return -1;
        hand_t_seen = t;
        *sv = -((255 - (int32_t)((w[0] & 63u) + (w[0] >> 8 & 63u))) << 8);   /* (lower signal: more hand) */
        return 0;
    }
    *sv = ble_app_air(&age, &n);
    if (age > 1000u || n == hand_air_n)
        return -1;                               /* (quiet for a second, or nothing new: it holds) */
    hand_air_n = n;
    return 0;
}
/* on by itself (v0.4.0, the user, 13 Dec: "on by default, no menu"): every power-on the HAND turns on and the radio
 * listens (HOST), 1.5 s after the splash, as PLAY on the NETWORK page does; PLAY there still turns it off. Not after a
 * crash, a watchdog restart or a failed boot (ui_boot_clean, main.c): then it waits for PLAY, and the NETWORK page
 * shows the crash's numbers, so a fault in the Bluetooth cannot restart the FM-1 over and over */
/* the radio started with the second core paused (synth.c synth_c1_hold): set, a moment so the block in flight ends
 * (a half is 2.9 ms), the start, then core 1 back 4 s later (hand_service). (v0.4.1) */
static uint32_t c1_hold_until;
static int ble_mode_safe(uint8_t mode)
{
    int r;
    if (mode == BLE_APP_OFF || ble_app_mode() == mode)
        return ble_app_set_mode(mode);
    synth_c1_hold = 1;
    fm1_delay_ms(8);
    r = ble_app_set_mode(mode);
    c1_hold_until = (fm1_ms + 4000u) | 1u;
    return r;
}
static void c1_hold_service(void)
{
    if (c1_hold_until && (int32_t)(fm1_ms - c1_hold_until) >= 0) {
        c1_hold_until = 0;
        synth_c1_hold = 0;
    }
}
static uint8_t hand_auto = 1;
static uint32_t hand_auto_t0;
static void hand_autostart(void)
{
    if (!hand_auto)
        return;
    if (!hand_auto_t0) {
        hand_auto_t0 = fm1_ms | 1u;
        return;
    }
    if (fm1_ms - hand_auto_t0 < 1500u)
        return;
    hand_auto = 0;
    sys.hand_on = ui_boot_clean ? 1u : 0u;
    hand_have = 0;
    hand_last[0] = hand_last[1] = 0xFFu;
    ble_app_hand(sys.hand_on);
    if (!sys.hand_on)
        return;
    if (ble_app_mode() != BLE_APP_HOST && ble_mode_safe(BLE_APP_HOST) != 0) {
        sys.hand_on = 0;                         /* (a build without HOST: nothing to listen with) */
        return;
    }
    ui_say("HAND ON: THE AIR");
}
static void hand_service(void)
{
    int32_t sv, span, pos;
    folio_hand_live = (uint8_t)(sys.hand_on && hand_have && (fm1_ms - hand_t_seen < 250u));
    c1_hold_service();
    hand_autostart();
    if (sys.page == PAGE_MORPHIC && !ui_matrix && hand_page != ui_mod) {   /* (another page: its knobs, at once) */
        hand_page = ui_mod;
        hand_last[0] = hand_last[1] = 0xFFu;
    }
    ble_app_hand(sys.hand_on);                   /* (HOST connects to nothing while the HAND is on) */
    if (!sys.hand_on || hand_signal(&sv) < 0)
        return;
    if (!hand_have) {
        hand_lo_q8 = hand_hi_q8 = hand_sm_q8 = sv;
        hand_have = 1;
    }
    hand_lo_q8 = sv < hand_lo_q8 ? sv : hand_lo_q8 + ((sv - hand_lo_q8) >> 9);
    hand_hi_q8 = sv > hand_hi_q8 ? sv : hand_hi_q8 - ((hand_hi_q8 - sv) >> 9);
    hand_sm_q8 += (sv - hand_sm_q8) >> 2;
    span = hand_hi_q8 - hand_lo_q8;
    if (span < (6 << 8))
        span = 6 << 8;
    pos = clamp((hand_sm_q8 - hand_lo_q8) * 127 / span, 0, 127);
    pos = pos <= 3 ? 0 : pos >= 124 ? 127 : pos;
    hand_pos = (uint8_t)pos;
    folio_hand_pos = hand_pos;
    folio_hand_live = 1u;
    if (hand_model != sys.character) {          /* (another model: its knobs get the hand at once) */
        hand_model = sys.character;
        hand_last[0] = hand_last[1] = 0xFFu;
    }
    if (fm1_ms - hand_sent_ms < 15u)
        return;
    {
        uint32_t k;
        for (k = 0; k < 2u; k++) {
            uint32_t v = (sys.hand_inv >> k & 1u) ? 127u - (uint32_t)pos : (uint32_t)pos;
            if (hand_last[k] == 0xFFu || v + 2u <= hand_last[k] || v >= hand_last[k] + 2u ||
                ((v == 0u || v == 127u) && v != hand_last[k])) {
                hand_send(k, v);
                hand_last[k] = (uint8_t)v;
                hand_sent_ms = fm1_ms;
            }
        }
    }
}
static const char *const BA_STEP_NAME[11] = {"", "RADIO STARTING", "RADIO UP", "CHANGING ROLE", "ROLE SET",
    "SCAN STARTING", "READING THE SCAN", "AGEING THE LIST", "CONNECTING", "RUNNING", "TURNING OFF"};
/* the last CRASH, after the restart (v0.4.0, the user, 13 Dec: "a red screen without text" with the Bluetooth on):
 * the red screen can fail to write its numbers (a second fault while drawing, most likely an overflowed stack: the
 * reporter then resets at once), but hal/fm1_irq.h has kept the first fault's record in .noinit. Shown on the NETWORK
 * page until HOST runs again; tools/crash_where.py (the CI's crash_addrs) turns PC / RETS into the function.
 * The stacks' deepest use since power-on (painted at boot, main.c): U the main loop's, S the interrupts' (the BLE
 * interrupt, the audio nested in it, TIMER5 in that). ui_boot_crashed: main.c, this boot followed a crash */
#define STK_PAINT 0x5AC3A55Cu
#ifdef FM1_CRASH_MAGIC
extern char _ustack_top[];                       /* (app.ld; the others: hal/fm1_guard.h) */
#define STK_W(a) ((uint32_t *)(uintptr_t)(a))
static void stacks_paint(void)                   /* power-on, interrupts still off: the interrupt stack whole, the
                                                  * main stack below this frame (512 bytes kept for the calls) */
{
    uint32_t *p, here = (uint32_t)(uintptr_t)&p;
    for (p = STK_W(_sstack_lo); p < STK_W(_sstack_top); p++)
        *p = STK_PAINT;
    for (p = STK_W(_ustack_lo); (uint32_t)(uintptr_t)p + 512u < here; p++)
        *p = STK_PAINT;
}
static uint32_t stack_used(const char *lo, const char *top)   /* bytes, from the top to the deepest word */
{
    const uint32_t *p = STK_W(lo);
    while (p < STK_W(top) && *p == STK_PAINT)
        p++;
    return (uint32_t)((uintptr_t)top - (uintptr_t)p);
}
static uint32_t stack_used_u(void) { return stack_used(_ustack_lo, _ustack_top); }
static uint32_t stack_used_s(void) { return stack_used(_sstack_lo, _sstack_top); }
static uint32_t stack_size_s(void) { return (uint32_t)((uintptr_t)_sstack_top - (uintptr_t)_sstack_lo); }
static int crash_record(uint32_t r[6])           /* PC RETS SP VEC seconds which-stack (0 main, 1 interrupts, 2 other) */
{
    uint32_t sp = fm1_crash.sp;
    if (!ui_boot_crashed || fm1_crash.magic != FM1_CRASH_MAGIC)
        return 0;
    r[0] = fm1_crash.pc; r[1] = fm1_crash.rets; r[2] = sp; r[3] = fm1_crash.vec; r[4] = fm1_crash.uptime_ms / 1000u;
    r[5] = sp >= (uint32_t)(uintptr_t)_sstack_lo - 256u && sp <= (uint32_t)(uintptr_t)_sstack_top ? 1u :
           sp >= (uint32_t)(uintptr_t)_ustack_lo - 256u && sp <= (uint32_t)(uintptr_t)_ustack_top ? 0u : 2u;
    return 1;
}
#else
static uint32_t stack_used_u(void) { return 0u; }
static uint32_t stack_used_s(void) { return 0u; }
static uint32_t stack_size_s(void) { return 1u; }
static int crash_record(uint32_t r[6]) { (void)r; return 0; }
#endif
static void ui_hex(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}
static int draw_last_crash(void)                 /* rows 0 .. 76 of the NETWORK page's bottom strip */
{
    uint32_t r[6];
    char b[48], v[12];
    if (!crash_record(r))
        return 0;
    cv_text(6, 4, &AF_S, "LAST RUN CRASHED (HAND: PLAY)", T_ACCENT);
    str_cpy(b, "PC ", sizeof b); ui_hex(v, r[0]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "  RETS "); ui_hex(v, r[1]); ui_cat(b, sizeof b, v);
    cv_text(6, 22, &AF_S, b, T_TEXT);
    str_cpy(b, "SP ", sizeof b); ui_hex(v, r[2]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, r[5] == 1u ? " IRQ" : r[5] == 0u ? " MAIN" : " ?");
    ui_cat(b, sizeof b, "  V"); fmt_int(v, (int32_t)r[3]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "  "); fmt_int(v, (int32_t)r[4]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, " S");
    cv_text(6, 40, &AF_S, b, T_TEXT);
    {
        uint32_t ms, mode, stop, st = ble_app_last_hang(&ms, &mode, &stop);
        str_cpy(b, "BT ", sizeof b);
        ui_cat(b, sizeof b, st && st < 11u ? BA_STEP_NAME[st] : "OFF");
        cv_text(6, 58, &AF_S, b, T_MID);
    }
    return 1;
}
static int ui_crash_card(void)                   /* the CHIP page's top half, rows 24 .. 100: the crash's numbers */
{
    uint32_t r[6];
    char b[48], v[12];
    if (!crash_record(r))
        return 0;
    cv_text(8, 24, &AF_S, "LAST RUN CRASHED:", T_ACCENT);
    str_cpy(b, "PC ", sizeof b); ui_hex(v, r[0]); ui_cat(b, sizeof b, v);
    cv_text(8, 42, &AF_S, b, T_TEXT);
    str_cpy(b, "RETS ", sizeof b); ui_hex(v, r[1]); ui_cat(b, sizeof b, v);
    cv_text(8, 60, &AF_S, b, T_TEXT);
    str_cpy(b, "SP ", sizeof b); ui_hex(v, r[2]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, r[5] == 1u ? " IRQ" : r[5] == 0u ? " MAIN" : " ?");
    ui_cat(b, sizeof b, "  V"); fmt_int(v, (int32_t)r[3]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "  "); fmt_int(v, (int32_t)r[4]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, " S");
    cv_text(8, 78, &AF_S, b, T_TEXT);
    {
        uint32_t ms, mode, stop, st = ble_app_last_hang(&ms, &mode, &stop);
        str_cpy(b, "BT ", sizeof b);
        ui_cat(b, sizeof b, st && st < 11u ? BA_STEP_NAME[st] : "OFF");
        cv_text(8, 96, &AF_S, b, T_MID);
    }
    return 1;
}
static int draw_last_hang(void)                  /* after a restart by the watchdog: where the Bluetooth was */
{
    uint32_t ms, mode, stop, st = ble_app_last_hang(&ms, &mode, &stop);
    char b[48], v[12];
    if (!st)
        return 0;
    cv_text(6, 4, &AF_S, "LAST RUN STOPPED IN THE BLUETOOTH:", T_ACCENT);
    str_cpy(b, st < 11u ? BA_STEP_NAME[st] : "?", sizeof b);
    ui_cat(b, sizeof b, mode == BLE_APP_HOST ? "  (HOST)" : mode == BLE_APP_DEVICE ? "  (DEVICE)" : "");
    cv_text(6, 22, &AF_S, b, T_TEXT);
    str_cpy(b, "AT ", sizeof b);
    fmt_int(v, (int32_t)(ms / 1000u)); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, " S   LINK ");
    {
        static const char HX[] = "0123456789ABCDEF";
        uint32_t k, n = (uint32_t)str_len(b);
        for (k = 0; k < 8u && n + 1u < sizeof b; k++)
            b[n++] = HX[stop >> (28u - 4u * k) & 15u];
        b[n] = 0;
    }
    cv_text(6, 40, &AF_S, b, T_MID);
    return 1;
}
static void draw_meter(void)                     /* rows 0 .. 76 of the bottom strip */
{
    uint16_t w[96];
    uint32_t age, n = ble_app_meter(w, 96u, &age), k, lo = 255, hi = 0, sv[96];
    char b[48], v[12];
    if (ble_app_mode() != BLE_APP_HOST) {
        if (!draw_last_crash())                  /* (shown until HOST is chosen) */
            (void)draw_last_hang();
        return;
    }
    {
        uint32_t ag, nr;
        (void)ble_app_air(&ag, &nr);
        cv_text(6, 4, &AF_S, !sys.hand_on ? "HAND OFF (PLAY)" : n ? "HAND ON: ONE DEVICE" : ag < 1000u ? "HAND ON: THE AIR" :
                "HAND ON: LISTENING", sys.hand_on ? T_THEME : T_MID);
    }
    {   /* the two CCs it sends (PLAY on / off, SELECT A, PRESETS B, REC which turned round) */
        uint32_t k;
        str_cpy(b, MOD_NAME[hand_page % NMOD], sizeof b);   /* the page it plays, and its two knobs */
        ui_cat(b, sizeof b, ": ");
        for (k = 0; k < 2u; k++) {               /* A 74 FILTER A, or A WIND (the page's own knob) */
            ui_cat(b, sizeof b, k ? "  B " : "A ");
            if (sys.hand_cc[k] < HAND_MODEL) {
                fmt_int(v, sys.hand_cc[k]); ui_cat(b, sizeof b, v);
                ui_cat(b, sizeof b, " ");
            }
            if (sys.hand_inv >> k & 1u)
                ui_cat(b, sizeof b, "~");
            ui_cat(b, sizeof b, hand_dest_name(k));
        }
        cv_text(6, 61, &AF_S, b, sys.hand_on ? T_TEXT : T_DIM);
    }
    if (!n) {                                    /* no device chosen: the AIR, every device around */
        uint32_t ag, nr;
        (void)ble_app_air(&ag, &nr);
        str_cpy(b, "THE AIR: ", sizeof b);
        fmt_int(v, ble_app_scan_count()); ui_cat(b, sizeof b, v);
        ui_cat(b, sizeof b, " DEVICES AROUND");
        cv_text(6, 22, &AF_S, b, ag < 1000u ? T_TEXT : T_DIM);
        cv_line(8, 48, 232, 48, T_TINT);          /* the hand's place along the page, not a meter bar */
        fu_ellipse((8 + hand_pos * 224 / 127) << 4, 48 << 4, 5 << 4, 4 << 4, 12,
                   sys.hand_on ? T_ACCENT : T_DIM);
        fu_dot(8 + hand_pos * 224 / 127, 48, 2, sys.hand_on ? T_THEME : T_DIM);
        return;
    }
    for (k = 0; k < n; k++) {
        sv[k] = 255u - ((w[k] & 63u) + (w[k] >> 8 & 63u));
        lo = sv[k] < lo ? sv[k] : lo;
        hi = sv[k] > hi ? sv[k] : hi;
    }
    str_cpy(b, "S ", sizeof b);
    fmt_int(v, (int32_t)sv[n - 1u]); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "  HAND ");
    fmt_int(v, hand_pos); ui_cat(b, sizeof b, v);
    cv_text_r(234, 4, &AF_S, b, age < 1000u ? T_TEXT : T_DIM, T_BG);
    cv_frame(6, 20, 228, 38, T_DIM);             /* the last reports, a line, scaled lo .. hi */
    for (k = 1; k < n; k++) {
        int32_t span = hi > lo ? (int32_t)(hi - lo) : 1;
        int32_t x0 = 7 + (int32_t)(k - 1u) * 226 / 95, x1 = 7 + (int32_t)k * 226 / 95;
        int32_t y0 = 56 - (int32_t)(sv[k - 1u] - lo) * 34 / span, y1 = 56 - (int32_t)(sv[k] - lo) * 34 / span;
        cv_line(x0, y0, x1, y1, T_THEME);
    }
    fu_ellipse((7 + (int32_t)(n - 1u) * 226 / 95) << 4, (56 - hand_pos * 34 / 127) << 4,
               4 << 4, 4 << 4, 12, T_ACCENT);
    fu_dot(7 + (int32_t)(n - 1u) * 226 / 95, 56 - hand_pos * 34 / 127, 2, T_THEME); /* newest hand reading */
}

/* the CHIP page (v0.3.3, the user's wish 12 Dec: see how the chipset does DSP): GLO a third time. On the FM-1 itself it
 * times what the sound code is made of, so choices about the DSP rest on this chip's numbers, not on guesses: an add,
 * a multiply, the 32 x 32 -> 64 multiply (pr_mulhs), the divider (by a variable and by a constant: what -Os makes of
 * x / 27), the same division by multiplication (pr_div27, dsp_prim.h), a shift, and a table read from the flash (the
 * SINE table every oscillator reads) and from internal SRAM. Each: 2048 in a chain, the fastest of nine runs (the
 * audio interrupt keeps running), less the loop alone; TIMER4 counts 24 MHz. Main loop only: turning SELECT runs it
 * again */
#define CB_N 2048u
#define CB_TESTS 9u
static volatile int32_t cb_in1 = 1103515245, cb_in2 = 27, cb_out;
static int16_t cb_ram[256];
static uint32_t cb_ns10[CB_TESTS];               /* the results: tenths of a ns per operation */
static uint8_t cb_done;
static const char *const CB_NAME[CB_TESTS] = {"LOOP + LOAD", "ADD", "MULTIPLY", "MUL 32x32>64", "DIVIDE (VAR)",
                                              "DIVIDE BY 27", "DIV27 BY MUL", "TABLE FLASH", "TABLE SRAM"};
static uint32_t cb_run(uint32_t which)
{
    int32_t v = cb_in1;
    uint32_t i, t0 = fm1_ticks();
    switch (which) {
    case 0: for (i = 0; i < CB_N; i++) v ^= cb_in2; break;
    case 1: for (i = 0; i < CB_N; i++) v = (v ^ cb_in2) + (int32_t)i; break;
    case 2: for (i = 0; i < CB_N; i++) v = (v ^ cb_in2) * 1103515245; break;
    case 3: for (i = 0; i < CB_N; i++) v = pr_mulhs(v ^ cb_in2, 1431655766) + (int32_t)i; break;
    case 4: for (i = 0; i < CB_N; i++) v = ((v ^ cb_in2) & 0x7FFFFFF) / cb_in2 + (int32_t)i; break;
    case 5: for (i = 0; i < CB_N; i++) v = ((v ^ cb_in2) & 0x7FFFFFF) / 27 + (int32_t)i; break;
    case 6: for (i = 0; i < CB_N; i++) v = pr_div27((v ^ cb_in2) & 0x7FFFFFF) + (int32_t)i; break;
    case 7: for (i = 0; i < CB_N; i++) v = SINE[(uint32_t)(v ^ cb_in2) & 255u] + (int32_t)i; break;
    default: for (i = 0; i < CB_N; i++) v = cb_ram[(uint32_t)(v ^ cb_in2) & 255u] + (int32_t)i; break;
    }
    cb_out = v;
    return fm1_ticks() - t0;
}
static void chip_bench(void)
{
    uint32_t k, r, best[CB_TESTS];
    for (k = 0; k < 256u; k++)
        cb_ram[k] = SINE[k];
    for (k = 0; k < CB_TESTS; k++) {
        best[k] = 0xFFFFFFFFu;
        for (r = 0; r < 9u; r++) {
            uint32_t t = cb_run(k);
            best[k] = t < best[k] ? t : best[k];
        }
    }
    for (k = 0; k < CB_TESTS; k++) {             /* ticks of 1/24 us; k 0: the loop and the load alone */
        uint32_t t = k ? (best[k] > best[0] ? best[k] - best[0] : 0u) : best[0];
        cb_ns10[k] = t * 10000u / 24u / CB_N;    /* (t < 2^20: fits) */
    }
    cb_done = 1;
}
static void cb_fmt(char *b, uint32_t ns10)       /* "12.3 NS" */
{
    char v[12];
    fmt_int(b, (int32_t)(ns10 / 10u));
    ui_cat(b, 24, ".");
    fmt_int(v, (int32_t)(ns10 % 10u));
    ui_cat(b, 24, v);
    ui_cat(b, 24, " NS");
}
static void draw_chip(uint32_t half)             /* rows 0 .. 115, or 116 .. 239 */
{
    char b[24], c[24];
    uint32_t k, k0 = half ? 5u : 0u, k1 = half ? CB_TESTS : 5u;
    if (!cb_done)
        chip_bench();
    cv_begin(240, half ? 124 : 116, T_BG);
    ui_folio_frame(half ? 124u : 116u, 85u);
    if (!half) {
        cv_text(8, 4, &AF_S, "CHIP  AC791N", T_MID);
        cv_text_r(232, 4, &AF_S, "SELECT  PRESETS", T_THEME, T_BG);
    } else
        cv_rect(0, 0, 240, 1, T_LINE);
    if (!half && ui_crash_card()) {              /* (v0.4.1: the last crash, also while HOST runs) */
        cv_blit(0, 0u);
        return;
    }
    /* The nine measurements read as a marginal chain of specimens, not a settings list. */
    {
        int32_t first_y = half ? 13 : 29;
        int32_t last_y = first_y + (int32_t)(k1 - k0 - 1u) * 18;
        cv_line(9, first_y, 9, last_y, T_DIM);
    }
    for (k = k0; k < k1; k++) {
        int32_t y = (half ? 8 : 24) + (int32_t)(k - k0) * 18;
        uint16_t ink = k == 5u || k == 6u ? T_ACCENT : T_TINT;
        fu_ellipse(9 << 4, (y + 5) << 4, 5 << 4, 7 << 4, 12, ink);
        fu_ellipse(9 << 4, (y + 5) << 4, 2 << 4, 3 << 4, 8, T_MID);
        fu_dot(9, y + 5, k == 5u || k == 6u ? 2 : 1, T_THEME);
        cv_text(19, y, &AF_S, CB_NAME[k], k == 5u || k == 6u ? T_TEXT : T_MID);
        cb_fmt(b, cb_ns10[k]);
        if (k && cb_ns10[1]) {                   /* (and against an add) */
            ui_cat(b, sizeof b, "  x");
            fmt_int(c, (int32_t)((cb_ns10[k] + cb_ns10[1] / 2u) / cb_ns10[1]));
            ui_cat(b, sizeof b, c);
        }
        cv_text_r(232, y, &AF_S, b, k == 5u || k == 6u ? T_THEME : T_TEXT, T_BG);
    }
    if (half) {   /* the audio's own load, live (v0.3.4): play and read; PRESETS steps the model here, to compare them */
        char d[40];
        str_cpy(d, "AUDIO ", sizeof d);
        fmt_int(c, (int32_t)(sys.cpu_q8 * 100u / 256u)); ui_cat(d, sizeof d, c);
        ui_cat(d, sizeof d, "%   PEAK ");
        fmt_int(c, (int32_t)felucca_dbg.max_us); ui_cat(d, sizeof d, c);
        ui_cat(d, sizeof d, " US");
        cv_text(8, 82, &AF_S, d, T_THEME);
        str_cpy(d, "V ", sizeof d);
        fmt_int(c, (int32_t)sys.voices); ui_cat(d, sizeof d, c);
        ui_cat(d, sizeof d, "/");
        fmt_int(c, (int32_t)synth_limit()); ui_cat(d, sizeof d, c);
        cv_text_r(232, 82, &AF_S, d, T_THEME, T_BG);
        cv_text(8, 102, &AF_S, CHARACTERS[sys.character % NCHAR].name, T_TEXT);
        {   /* (v0.4.0) the stacks' deepest use since power-on: the main loop's, the interrupts' (of its size, %) */
            str_cpy(d, "U", sizeof d);
            fmt_int(c, (int32_t)stack_used_u()); ui_cat(d, sizeof d, c);
            ui_cat(d, sizeof d, " S");
            fmt_int(c, (int32_t)stack_used_s()); ui_cat(d, sizeof d, c);
            ui_cat(d, sizeof d, " ");
            fmt_int(c, (int32_t)(stack_used_s() * 100u / stack_size_s())); ui_cat(d, sizeof d, c);
            ui_cat(d, sizeof d, "%");
            cv_text_r(232, 102, &AF_S, d, stack_used_s() * 8u > stack_size_s() * 7u ? T_ACCENT : T_TEXT, T_BG);
        }
    }
    cv_blit(0, half ? 116u : 0u);
}

static void draw_info(void)                      /* the NETWORK page, rows 116 .. 239: the numbers */
{
    char b[40], v[12];
    cv_begin(240, 124, T_BG);
    ui_folio_frame(124u, sys.page == PAGE_NETWORK ? 78u : 103u);
    cv_rect(0, 0, 240, 1, T_LINE);
    if (sys.page == PAGE_NETWORK) {              /* (the HAND meter follows the device KNOB 3 chose) */
        if (ble_app_scan_count() && net_meter_idx != net_cursor && ble_app_meter_select(net_cursor) == 0)
            net_meter_idx = net_cursor;
        draw_meter();
    }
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
    fmt_int(v, sys.bpm_ext ? sys.bpm_ext : sys.bpm); ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, sys.bpm_ext ? " BPM EXT" : " BPM");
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
    if (sys.page == PAGE_MIDI) {                 /* (it changes by itself: the beat, the clock) */
        draw_midi();
        draw_info();
        return;
    }
    if (sys.page == PAGE_CHIP) {                 /* (v0.3.3) */
        draw_chip(0);
        draw_chip(1);
        return;
    }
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

/* BOOT BOOK: a gilded cover, then the codex opens onto its first folio.
 * The short page-turn is drawn in five complete frames before audio starts. */
static void splash_book_frame(uint32_t frame)
{
    uint32_t half;
    const uint16_t cover = 0x2924u, gold = 0xD5A5u, gold_dim = 0x8B6Bu;
    const uint16_t paper = 0xE6D7u, ink = 0x5943u, spine = 0xB69Au;
    for (half = 0; half < 2u; half++) {
        int32_t spread = frame ? 22 + (int32_t)frame * 21 : 0;
        cv_begin(240, half ? 116u : 124u, frame ? cover : cover);
        cv_oy = half ? -124 : 0;
        if (!frame) {
            /* Deep leather, double gilt rule and a restrained illuminated medallion. */
            cv_rect(7, 7, 226, 226, gold_dim);
            cv_rect(10, 10, 220, 220, cover);
            cv_rect(14, 14, 212, 212, gold);
            cv_rect(17, 17, 206, 206, cover);
            cv_rect(21, 21, 198, 198, gold_dim);
            cv_rect(23, 23, 194, 194, cover);
            fu_ellipse(120 << 4, 118 << 4, 47 << 4, 67 << 4, 64, gold_dim);
            fu_ellipse(120 << 4, 118 << 4, 42 << 4, 61 << 4, 64, gold);
            fu_ellipse(120 << 4, 118 << 4, 34 << 4, 53 << 4, 64, gold_dim);
            fu_script_block(29, 42, 48, 3, 0xC0DEu, gold_dim);
            fu_script_block(163, 42, 48, 3, 0xF011u, gold_dim);
            cv_text(ink_in(&AF_L, "VOYNICH", 240), 83, &AF_L, "VOYNICH", gold_dim);
            cv_text(ink_in(&AF_L, "VOYNICH", 240), 81, &AF_L, "VOYNICH", gold);
            cv_text(ink_in(&AF_M, "CODEX", 240), 119, &AF_M, "CODEX", gold);
            cv_text(ink_in(&AF_S, "by plieuwski", 240), 165, &AF_S, "by plieuwski", gold);
            fu_ellipse(120 << 4, 190 << 4, 22 << 4, 5 << 4, 24, gold_dim);
            fu_dot(120, 190, 2, gold);
        } else {
            /* Pages emerge from the central binding and widen until the book lies open. */
            cv_rect(120 - spread, 25, spread, 190, paper);
            cv_rect(120, 25, spread, 190, paper);
            cv_rect(120 - spread, 25, spread, 2, gold_dim);
            cv_rect(120, 25, spread, 2, gold_dim);
            cv_rect(120 - spread, 213, spread, 2, gold_dim);
            cv_rect(120, 213, spread, 2, gold_dim);
            cv_rect(120 - spread, 25, 2, 190, gold_dim);
            cv_rect(120 + spread - 2, 25, 2, 190, gold_dim);
            cv_rect(118, 25, 4, 190, spine);
            cv_rect(119, 25, 2, 190, gold_dim);
            if (frame >= 2u) {
                fu_script_block(120 - spread + 7, 48, spread - 14, 5, 0xF1A1u, ink);
                fu_script_block(127, 48, spread - 14, 5, 0xF1B2u, ink);
            }
            if (frame >= 3u) {
                cv_text(ink_in(&AF_M, "VOYNICH CODEX", 240), 34, &AF_M, "VOYNICH CODEX", ink);
                fu_ellipse(120 << 4, 132 << 4, 28 << 4, 43 << 4, 36, gold_dim);
                fu_ellipse(120 << 4, 132 << 4, 21 << 4, 35 << 4, 36, ink);
            }
            if (frame == 4u) {
                fu_script_block(120 - spread + 8, 177, spread - 16, 2, 0xF1C3u, ink);
                fu_script_block(128, 177, spread - 16, 2, 0xF1D4u, ink);
            }
        }
        cv_oy = 0;
        cv_blit(0, half ? 124u : 0u);
    }
    lcd_sync();
}

static void draw_splash(void)
{
    uint32_t frame;
    splash_book_frame(0u);
    for (frame = 1u; frame <= 4u; frame++) {
        splash_book_frame(frame);
    }
}

/* THE OPENING (v0.2.6, the user's wish: a real experience, the letters appearing as by magic, taking its time).
 * Drawn after the platform is up (main.c: audio and USB already run, the watchdog fed every frame), ~8.5 s:
 *     0 .. 1.5 s  the leather cover; a gilt rule draws itself round it, a spark at its head; the medallion glows up
 *   1.5 .. 2.7 s  the book opens from the spine
 *   2.7 .. 5.2 s  a spark flies over the page in an arc; under it, one by one, large Voynichese letters appear,
 *                 born gold out of a burst of sparks, settling into ink
 *   4.4 .. 6.2 s  under them VOYNICH CODEX writes itself, letter by letter, gold then ink
 *   5.6 .. 7.0 s  the maker's line fades in; a vine grows along the foot of the page, leaf by leaf
 *   7.0 .. 8.5 s  a last shimmer passes over the gilt; then the first folio
 * A key or button ends it, but only once the title is written (after 6.2 s). Fixed colours: the book, not the
 * palette */
#define SPLASH_MS 8500u
#define SPLASH_SKIP_MS 6800u
static int32_t sp_ease(int32_t x, int32_t len)   /* 0 .. 256 over 0 .. len, slow at both ends */
{
    int32_t u = clamp(x * 256 / (len ? len : 1), 0, 256);
    return u * u * (768 - 2 * u) >> 16;
}
static void sp_sparks(int32_t x, int32_t y, int32_t age, uint32_t seed, uint16_t gold, uint16_t bg)
{   /* a burst: eight sparks flying out and fading over 500 ms */
    uint32_t k;
    if (age < 0 || age > 500)
        return;
    for (k = 0; k < 8u; k++) {
        uint32_t a = k * 0x20000000u + (fu_hash(seed + k) & 0x0FFFFFFFu);
        int32_t r = 3 + age * (10 + (int32_t)(fu_hash(seed ^ k) % 12u)) / 500;
        uint16_t c = ux_mix(gold, bg, age * 100 / 500);
        fu_dot(x + (fu_cos(a, r << 4) >> 4), y + (fu_sin(a, r << 4) >> 4), age < 200 ? 1 : 0, c);
    }
}
static void sp_star(int32_t x, int32_t y, int32_t r, uint16_t c)   /* a four-pointed glint */
{
    fu_line((x - r) << 4, y << 4, (x + r) << 4, y << 4, c);
    fu_line(x << 4, (y - r) << 4, x << 4, (y + r) << 4, c);
    fu_dot(x, y, 1, c);
}
static void splash_scene(uint32_t ms)
{
    const uint16_t cover = 0x2924u, gold = 0xD5A5u, gold_dim = 0x8B6Bu, paper = 0xE6D7u, ink = 0x5943u;
    static const uint8_t TITLE[10] = {2, 0, 12, 8, 6, 3, 14, 0, 9, 13};   /* (the Voynichese "title": fu_glyph kinds) */
    int32_t t = (int32_t)ms, k;
    if (t < 1500) {                              /* the cover */
        int32_t p = sp_ease(t, 1300), per = 4 * 212, head = per * p / 256, x = 14, y = 14, seg;
        cv_rect(0, 0, 240, 240, cover);
        for (seg = 0; seg < 4; seg++) {          /* the gilt rule, drawn round the cover */
            int32_t len = clamp(head - seg * 212, 0, 212), dx = seg == 0 ? 1 : seg == 2 ? -1 : 0,
                    dy = seg == 1 ? 1 : seg == 3 ? -1 : 0;
            if (len > 0) {
                fu_line(x << 4, y << 4, (x + dx * len) << 4, (y + dy * len) << 4, gold);
                fu_line((x + dy * 3) << 4, (y - dx * 3) << 4, (x + dx * len + dy * 3) << 4, (y + dy * len - dx * 3) << 4, gold_dim);
            }
            if (len < 212) {
                sp_star(x + dx * len, y + dy * len, 4 + (t / 60 & 1), gold);
                break;
            }
            x += dx * 212;
            y += dy * 212;
        }
        if (t > 800) {                           /* the medallion glows up */
            uint16_t c = ux_mix(cover, gold, clamp((t - 800) * 100 / 600, 0, 100));
            fu_ellipse(120 << 4, 118 << 4, 47 << 4, 67 << 4, 64, ux_mix(cover, gold_dim, clamp((t - 800) * 100 / 600, 0, 100)));
            fu_ellipse(120 << 4, 118 << 4, 42 << 4, 61 << 4, 64, c);
            for (k = 0; k < 6; k++)
                sp_star(120 + fu_cos((uint32_t)k * 0x2AAAAAAAu + (uint32_t)t * 400000u, 52 << 4) / 16,
                        118 + fu_sin((uint32_t)k * 0x2AAAAAAAu + (uint32_t)t * 400000u, 72 << 4) / 16, 2, c);
        }
        return;
    }
    {   /* the open book (from 1.5 s), widening to its full spread by 2.7 s */
        int32_t spread = 4 + 104 * sp_ease(t - 1500, 1200) / 256;
        cv_rect(0, 0, 240, 240, cover);
        cv_rect(120 - spread, 20, 2 * spread, 200, paper);
        cv_rect(120 - spread, 20, 2 * spread, 2, gold_dim);
        cv_rect(120 - spread, 218, 2 * spread, 2, gold_dim);
        cv_rect(120 - spread, 20, 2, 200, gold_dim);
        cv_rect(120 + spread - 2, 20, 2, 200, gold_dim);
        cv_rect(118, 20, 4, 200, gold_dim);
        cv_rect(119, 20, 2, 200, gold_dim);
        if (t < 2700)
            return;
    }
    {   /* the spark's flight and the Voynichese letters born under it (3 x the size of the margin script) */
        int32_t i, gx0 = 34, step = 18, fly = t - 2700, pos = fly * 1024 / 2300;   /* (glyph slots x 1024 / 10) */
        for (i = 0; i < 10; i++) {
            int32_t born = 2700 + i * 220, age = t - born, gx = gx0 + i * step + (i >= 5 ? 8 : 0), gy = 62;
            if (age < 0)
                continue;
            fu_tx_s = 768;                       /* (the page transform: a glyph three times its size, a broad nib) */
            fu_tx_oy = gy - gy * 3;
            fu_tx_on = 1;
            for (k = 0; k < 2; k++) {
                fu_tx_ox = gx - gx * 3 + k;
                fu_glyph(gx, gy, TITLE[i], ux_mix(gold, ink, clamp((age - 150) * 100 / 600, 0, 100)));
            }
            fu_tx_on = 0;
            sp_sparks(gx + 6, gy, age, (uint32_t)i * 7919u, gold, paper);
        }
        if (fly < 2400) {                        /* the flying spark, in an arc over the letters, a trail behind it */
            int32_t x = gx0 + (pos * step * 10 >> 10), y = 38 - fu_sin((uint32_t)pos * 0x00200000u, 14 << 4) / 16;
            for (k = 1; k <= 5; k++)
                fu_dot(x - k * 4, y + k * (k - 3) / 2, 0, ux_mix(gold, paper, k * 18));
            sp_star(x, y, 5, gold);
        }
    }
    if (t >= 4400) {                             /* VOYNICH (large) and CODEX, writing themselves letter by letter */
        static const char *const word[2] = {"VOYNICH", "CODEX"};
        static const aafont_t *const font[2] = {&AF_L, &AF_M};
        static const int16_t wy[2] = {94, 130}, start[2] = {4400, 5400};
        char one[2] = {0, 0}, pre[8];
        int32_t l, i;
        for (l = 0; l < 2; l++) {
            int32_t x0 = (240 - text_w(font[l], word[l])) / 2;
            for (i = 0; word[l][i]; i++) {
                int32_t age = t - (start[l] + i * 140), q, xx;
                if (age < 0)
                    break;
                for (q = 0; q < i; q++)
                    pre[q] = word[l][q];
                pre[i] = 0;
                one[0] = word[l][i];
                xx = x0 + text_w(font[l], pre);
                cv_text(xx, wy[l], font[l], one, ux_mix(gold, ink, clamp((age - 120) * 100 / 600, 0, 100)));
                if (age < 350)
                    sp_star(xx + text_w(font[l], one) / 2, wy[l] - 2, 2 + (350 - age) / 70, gold);
                sp_sparks(xx + text_w(font[l], one) / 2, wy[l] + 6, age, (uint32_t)(l * 31 + i) * 104729u, gold, paper);
            }
        }
    }
    if (t >= 5600) {                             /* the maker's line, and a vine growing along the foot */
        int32_t a = clamp((t - 6000) * 100 / 900, 0, 100), g = sp_ease(t - 5600, 1400), xmax = 30 + 180 * g / 256, x, px = 30,
                py = 192;
        cv_text(ink_in(&AF_S, "by plieuwski", 240), 156, &AF_S, "by plieuwski", ux_mix(paper, ink, a));
        for (x = 34; x <= xmax; x += 4) {
            int32_t y = 192 + fu_sin((uint32_t)x * 0x04000000u, 4 << 4) / 16;
            fu_line(px << 4, py << 4, x << 4, y << 4, ink);
            if ((x - 34) % 24 == 0 && x < xmax - 6)
                fu_leaf(x << 4, y << 4, (x / 24) & 1 ? 0xD0000000u : 0x30000000u, 9 << 4, 9000, ink);
            px = x;
            py = y;
        }
        if (xmax < 210)
            sp_star(xmax, py, 3, gold);
    }
    if (t >= 7000) {                             /* the last shimmer over the gilt edges of the pages */
        int32_t p = (t - 7000) * 240 / 1500;
        for (k = 0; k < 3; k++) {
            int32_t x = 12 + p - k * 9;
            if (x > 12 && x < 228) {
                fu_dot(x, 21, 1, ux_mix(gold, paper, k * 30));
                fu_dot(240 - x, 219, 1, ux_mix(gold, paper, k * 30));
            }
        }
    }
}
static void splash_anim_frame(uint32_t ms)       /* (main.c, after start-up: one frame of the opening) */
{
    uint32_t half;
    for (half = 0; half < 2u; half++) {
        cv_begin(240, half ? 116u : 124u, 0x2924u);
        cv_oy = half ? -124 : 0;
        splash_scene(ms);
        cv_oy = 0;
        cv_blit(0, half ? 124u : 0u);
    }
    lcd_sync();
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

static void led_mid_on(uint8_t *nl, uint32_t id)   /* a key at the soft, one-in-eight LED level */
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
    for (i = 0; i < FM1_NCOL; i++)
        fm1_led_mid[i] = 0;
    for (i = 0; i < NKEYS; i++)
        if ((notes >> i) & 1u)
            led_on(nl, 14u + i);
    for (i = 0; i < 14u; i++)
        if ((btns >> i) & 1u)
            led_on(nl, i);
    if (ui_value_led_id >= 14u && ui_value_led_id < 14u + NKEYS) {
        uint32_t age = fm1_ms - ui_value_led_ms;
        if (age < 900u) {                         /* while turning: the whole keyboard softly wakes */
            for (i = 0; i < NKEYS; i++)
                led_mid_on(fm1_led_mid, 14u + i);
            led_on(nl, ui_value_led_id);          /* exact value: the brightest point */
        } else if (age < 1700u)
            led_mid_on(fm1_led_mid, ui_value_led_id);      /* then the value itself gently settles */
        else
            ui_value_led_id = 0xFFu;
    }
    if (sys.octave < 0)
        led_on(nl, panel.btn[B_OCTDN]);
    if (sys.octave > 0)
        led_on(nl, panel.btn[B_OCTUP]);
    led_on(nl, panel.btn[sys.page != PAGE_MORPHIC ? B_GLO : B_HOME]);
    if (ble_app_status() == BLE_APP_ST_READY)            /* PLAY (red): a BLE MIDI peer is connected */
        led_on(nl, panel.btn[B_PLAY]);
    if (ui_mod == MOD_FX || ui_mod == MOD_REVERB || sys.fx_algo || sys.rev_algo) /* both FX layers share the FX lamp */
        led_on(nl, panel.btn[B_FX]);
    if (ui_mod == MOD_FILTER || ui_mod == MOD_ORGAN || sys.filt_world || sys.org[0] || sys.org[1] || sys.org[2])
        led_on(nl, panel.btn[B_SCL]);                    /* SCL (FILTER, ORGANISM): lit while open or acting */
    if (ui_mod == MOD_FOLD || sys.fold[3] >= 12u)        /* EDIT (FOLD): lit while open or folding */
        led_on(nl, panel.btn[B_EDIT]);
    if (ui_mod == MOD_ADSR)                              /* the module page open: its button lit */
        led_on(nl, panel.btn[B_ENV]);
    if (ui_mod == MOD_LFO || (sys.lfo[1] && synth_beat < 0x40000000u))   /* (LFO on: it blinks on the beat) */
        led_on(nl, panel.btn[B_LFO]);
    if (ui_mod == MOD_SEQ || sys.seq[0] >= 8u)          /* SEQ, ARP: lit while open or playing */
        led_on(nl, panel.btn[B_SEQ]);
    if (ui_mod == MOD_ARP || (sys.arp[0] >= 16u && synth_beat < 0x40000000u))
        led_on(nl, panel.btn[B_ARP]);             /* (only an enabled ARP marks the beat) */
#if FELUCCA_CPU2
    if (fm1_c1_on)                                       /* PLAY's green: the second core is working */
        nl[LED_PLAY_GREEN_COL] |= (uint8_t)(1u << LED_PLAY_GREEN_ROW);
#endif
    for (i = 0; i < FM1_NCOL; i++) {
        fm1_led[i] = nl[i];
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
static uint8_t ui_home_used;                     /* HOME held for something (the tempo, a return): not the MATRIX */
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
        sys.page = sys.page == PAGE_MORPHIC ? PAGE_NETWORK : sys.page == PAGE_NETWORK ? PAGE_MIDI :
                   sys.page == PAGE_MIDI ? PAGE_CHIP : PAGE_MORPHIC;
        if (sys.page == PAGE_CHIP)
            cb_done = 0;                         /* (measured as it opens) */
        ui_matrix = 0;
        ui_force = 1;
    }
    if (sys.page == PAGE_NETWORK) {              /* the NETWORK view: SELECT, PRESETS, PLAY, REC are its own */
        /* (as HAWK CHUA's BLE MIDI page, ui.c page 21: the same calls, the same answers) */
        if ((d = ui_enc(EN_K1)) != 0) {
            int32_t mode = clamp((int32_t)ble_app_mode() + d, BLE_APP_OFF, BLE_APP_HOST);
            int r = ble_mode_safe((uint8_t)mode);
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
                net_meter_idx = 0xFFu;           /* (the HAND meter follows it) */
                ui_say("BLE DEVICE SELECTED");
            } else
                ui_say("BLE: SCAN FIRST");
        }
        if (pressed & btn_bit(B_PLAY)) {         /* the HAND controller (v0.3.7): on / off; it listens in HOST */
            sys.hand_on ^= 1u;
            hand_have = 0;
            hand_last[0] = hand_last[1] = 0xFFu;
            ble_app_hand(sys.hand_on);
            if (sys.hand_on && ble_app_mode() != BLE_APP_HOST)
                ble_mode_safe(BLE_APP_HOST);     /* (HOST: the radio listens; with the HAND it connects to nothing) */
            ui_say(sys.hand_on ? "HAND ON: THE AIR" : "HAND OFF");
        }
        if ((d = ui_enc(EN_SELECT)) != 0) {      /* its CC A, CC B (0 .. 119) */
            sys.hand_cc[0] = (uint8_t)(((int32_t)sys.hand_cc[0] + d + 121 * 8) % 121);
            hand_last[0] = 0xFFu;
            ui_say(sys.hand_cc[0] >= HAND_MODEL ? "A: THE MODEL'S OWN" : hand_cc_name(sys.hand_cc[0]));
        }
        if ((d = ui_enc(EN_PRESET)) != 0) {
            sys.hand_cc[1] = (uint8_t)(((int32_t)sys.hand_cc[1] + d + 121 * 8) % 121);
            hand_last[1] = 0xFFu;
            ui_say(sys.hand_cc[1] >= HAND_MODEL ? "B: THE MODEL'S OWN" : hand_cc_name(sys.hand_cc[1]));
        }
        if (pressed & btn_bit(B_REC)) {          /* which one goes the other way: none, A, B, both */
            static const char *const INV[4] = {"HAND: BOTH WITH THE HAND", "HAND: A TURNED ROUND", "HAND: B TURNED ROUND",
                                               "HAND: BOTH TURNED ROUND"};
            sys.hand_inv = (uint8_t)((sys.hand_inv + 1u) & 3u);
            hand_last[0] = hand_last[1] = 0xFFu;
            ui_say(INV[sys.hand_inv]);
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
    if (sys.page == PAGE_CHIP) {                 /* the CHIP page: SELECT measures again, PRESETS steps the model */
        if (ui_enc(EN_SELECT) != 0) {
            cb_done = 0;
            ui_say("MEASURING");
        }
        if ((d = ui_enc(EN_PRESET)) != 0) {
            character_load((uint32_t)((int32_t)sys.character + d + NCHAR * 4) % NCHAR);
            felucca_dbg.max_us = 0;              /* (the peak: this model's from now) */
            ui_say(CHARACTERS[sys.character].name);
        }
    }
    if (sys.page == PAGE_MIDI) {                 /* the MIDI page: TRS IN, USB MIDI, RX and TX channels */
        if ((d = ui_enc(EN_K1)) != 0) {
            sys.midi_trs = d > 0;
            ui_say(sys.midi_trs ? "TRS IN ON" : "TRS IN OFF");
        }
        if ((d = ui_enc(EN_K2)) != 0) {
            sys.midi_usb = (uint8_t)clamp((int32_t)sys.midi_usb + (d > 0 ? 1 : -1), 0, 3);
            ui_say(sys.midi_usb == 0u ? "USB MIDI OFF" : sys.midi_usb == 1u ? "USB MIDI IN" :
                   sys.midi_usb == 2u ? "USB MIDI OUT" : "USB MIDI IN + OUT");
        }
        if ((d = ui_enc(EN_K3)) != 0) {
            sys.midi_rx = (uint8_t)clamp((int32_t)sys.midi_rx + (d > 0 ? 1 : -1), 0, 16);
            ui_say(sys.midi_rx ? "RX CHANNEL" : "RX ALL CHANNELS");
        }
        if ((d = ui_enc(EN_K4)) != 0) {
            sys.midi_tx = (uint8_t)clamp((int32_t)sys.midi_tx + (d > 0 ? 1 : -1), 0, 15);
            ui_say("TX CHANNEL");
        }
    }
    if (sys.page == PAGE_MORPHIC && (d = ui_enc(EN_PRESET)) != 0) {   /* PRESETS: the 128 composed sounds */
        patch_apply((uint32_t)((int32_t)sys.patch + (int32_t)NPATCH * 8 + d) % NPATCH);
        ui_say(PATCHES[sys.patch].name);
    }
    {   /* HOME let go on the folio opens the VOYNICH MATRIX (and closes it); not when it was held for the tempo
         * (HOME + ALGORITHM) or pressed on a module page (that returns to the folio, as before) */
        static uint8_t home_was;
        if ((pressed & btn_bit(B_HOME)) && !ui_matrix && ui_mod != MOD_OSC)
            ui_home_used = 1;
        if (home_was && !home) {
            if (!ui_home_used && sys.page == PAGE_MORPHIC) {
                ui_matrix ^= 1u;
                matrix_view = 0;
                ui_force = 1;
                ui_say(ui_matrix ? "VOYNICH MATRIX" : "RETURN TO FOLIO");
            }
            ui_home_used = 0;
        }
        home_was = (uint8_t)home;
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
            if (pressed & btn_bit(BTN[j][0])) {
                if (BTN[j][1] == MOD_FX)
                    ui_mod = ui_mod == MOD_FX ? MOD_REVERB : ui_mod == MOD_REVERB ? MOD_OSC : MOD_FX;
                else if (BTN[j][1] == MOD_ADSR)  /* ENV: ADSR, again the SLOPE, again back to the folio */
                    ui_mod = ui_mod == MOD_ADSR ? MOD_SLOPE : ui_mod == MOD_SLOPE ? MOD_OSC : MOD_ADSR;
                else
                    ui_mod = ui_mod == BTN[j][1] ? MOD_OSC : BTN[j][1];
            }
        if (pressed & btn_bit(B_SCL))            /* SCL: FILTER, again ORGANISM, again back to the folio */
            ui_mod = ui_mod == MOD_FILTER ? MOD_ORGAN : ui_mod == MOD_ORGAN ? MOD_OSC : MOD_FILTER;
        if (pressed & btn_bit(B_HOME))             /* HOME is always a direct return to the living folio */
            ui_mod = MOD_OSC;
        if (ui_mod != was)
            ui_say(ui_mod == MOD_OSC ? CHARACTERS[sys.character % NCHAR].name :
                   ui_mod == MOD_FX ? FX_NAME[sys.fx_algo % NFX] :
                   ui_mod == MOD_REVERB ? REV_NAME[sys.rev_algo % NREV] :
                   ui_mod == MOD_SEQ ? SEQ_ALGO_NAME[sys.seq_algo % NSEQ] :
                   ui_mod == MOD_ARP ? ARP_ALGO_NAME[sys.arp_algo % NARP] :
                   ui_mod == MOD_SLOPE ? SLOPE_ALGO_NAME[sys.slope_algo % NSLOPE] :
                   ui_mod == MOD_FILTER ? FW_NAME[sys.filt_world % NFW] : MOD_NAME[ui_mod]);
    }
    for (j = 0; j < 4u && sys.page == PAGE_MORPHIC && !ui_matrix; j++)   /* (the drawing shows them; the name a moment) */
        if ((d = ui_enc(EN_K1 + j)) != 0) {
            volatile uint8_t *kn = mod_knobs(ui_mod);
            kn[j] = (uint8_t)clamp(kn[j] + d * 2, 0, 127);
            ui_value_led_id = (uint8_t)(14u + ((uint32_t)kn[j] * (NKEYS - 1u) + 63u) / 127u);
            ui_value_led_ms = fm1_ms;
            ui_active_knob = (uint8_t)j;
            ui_knob_flash_ms = fm1_ms;
            ui_event_ms = 0; /* the knob speaks only through its morphing golden Voynich glyphs */
            if (ui_mod == MOD_SLOPE && j == 3u)  /* (DEST: where it goes, in words) */
                ui_say(SLOPE_DEST_NAME[(kn[3] & 127u) * NSL / 128u]);
        }
    if ((d = ui_enc(EN_ALGO)) != 0) {         /* ALGORITHM: the model; on the FX page the hybrid, on the FILTER
                                                  * page the world; HOME + ALGORITHM: the tempo (v0.1.8) */
        if (home || sys.page != PAGE_MORPHIC) {
            ui_home_used = (uint8_t)(ui_home_used | (home != 0));   /* (HOME held for the tempo: no MATRIX) */
            sys.bpm = (uint8_t)clamp(sys.bpm + d, 40, 240);   /* (ARP's light shows the beat) */
            if (sys.bpm_ext)                     /* (an external clock plays: this one waits for it to stop) */
                ui_say("EXTERNAL CLOCK HAS THE TEMPO");
        }
        else if (ui_mod == MOD_FX) {
            sys.fx_algo = (uint8_t)(((int32_t)sys.fx_algo + d + NFX * 8) % NFX);
            ui_say(FX_NAME[sys.fx_algo]);
        } else if (ui_mod == MOD_REVERB) {
            sys.rev_algo = (uint8_t)(((int32_t)sys.rev_algo + d + NREV * 8) % NREV);
            ui_say(REV_NAME[sys.rev_algo]);
        } else if (ui_mod == MOD_SEQ) {        /* (v0.2.9: the SEQ's engine) */
            sys.seq_algo = (uint8_t)(((int32_t)sys.seq_algo + d + NSEQ * 8) % NSEQ);
            ui_say(SEQ_ALGO_NAME[sys.seq_algo]);
        } else if (ui_mod == MOD_SLOPE) {      /* (the SLOPE's way: GATE TRIGGER CYCLE FOLLOW) */
            sys.slope_algo = (uint8_t)(((int32_t)sys.slope_algo + d + NSLOPE * 8) % NSLOPE);
            ui_say(SLOPE_ALGO_NAME[sys.slope_algo]);
        } else if (ui_mod == MOD_ARP) {        /* (the ARP's) */
            sys.arp_algo = (uint8_t)(((int32_t)sys.arp_algo + d + NARP * 8) % NARP);
            ui_say(ARP_ALGO_NAME[sys.arp_algo]);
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
