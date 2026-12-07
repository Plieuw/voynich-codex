/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the screen, the LEDs, the buttons and the saved settings. Main loop only.
 *
 * The screen is one canvas (no virtual buttons or menus), in two parts:
 *   top     the folio, the five zones with their levels (named as the folio uses them) and the couplings (arcs)
 *   bottom  the voices: every sounding voice where it is (across: SPACE, up: PITCH, size: its level, a ring:
 *           TIMBRE); then the note, octave, voices, tempo, the second core, the audio load, a status line
 * Controls:
 *   PRESETS   the folio (HERBARIUM, ASTRA, ROSETTA, BALNEA): its oscillator, levels, couplings
 *   KNOB 1..4 the levels of the four zones (TIMBRE, MOTION, RHYTHM, SPACE, or the folio's own names)
 *   ALGORITHM the tempo (RHYTHM, the folios' steps and heart); with HOME held: how strongly the couplings act
 *   OCT- / OCT+ the octave (both held 5 s: update mode, main.c); SAVE keeps all of it
 *   GLO       the NETWORK view (BLE MIDI), connected as on HAWK CHUA's BLE MIDI page: KNOB 1 BLE MODE (OFF, DEVICE,
 *             HOST: turning it starts the radio), KNOB 2 SCAN, KNOB 3 the DEVICE, KNOB 4 LINK (connect / disconnect).
 *             GLO again: back. The radio is off at every power-on (builds without BLE say so) */
#define UI_VERSION FELUCCA_VERSION
#define UI_PALETTE 4u                    /* VIOLET (build/gen/ui_palettes.h) */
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
} settings_t;

static void character_load(uint32_t ch)          /* its levels (the knobs then change them) */
{
    uint32_t j;
    ch %= NCHAR;
    sys.character = (uint8_t)ch;
    for (j = 0; j < 4u; j++)
        sys.lvl[j] = CHARACTERS[ch].lvl[j];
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
    memset(&s, 0, sizeof s);
    if (st_load(OBJ_SETTINGS, &s, sizeof s) >= (int)__builtin_offsetof(settings_t, unused_node) && s.magic == SET_MAGIC) {
        uint32_t j;
        sys.octave = (int8_t)clamp(s.octave, OCT_MIN, OCT_MAX);
        character_load(s.character % NCHAR);
        sys.bpm = (uint8_t)clamp(s.bpm, 40, 240);
        sys.coupling = s.coupling & 127u;
        for (j = 0; j < 4u; j++)
            sys.lvl[j] = s.lvl[j] & 127u;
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
    }
    return st_save(OBJ_SETTINGS, &s, sizeof s);
}

/* ------------------------------------------------------------ screen --- */
static const char *const ZONE_NAME[ND] = {"PITCH", "TIMBRE", "MOTION", "RHYTHM", "SPACE"};
static const char *const ZONE_CELL[ND] = {"PITCH", "TIMBRE", "MOTION", "RHYTM", "SPACE"};   /* (what fits a cell) */
/* BALNEA (VOYNICH CODEX): its knobs are the body */
static const char *const BODY_NAME[ND] = {"PITCH", "SIZE", "THICK", "MERIDIAN", "TENSION"};
static const char *const BODY_CELL[ND] = {"PITCH", "SIZE", "THICK", "MERID", "TENSE"};
/* ASTRA (VOYNICH CODEX): KNOB 1 the entropy, KNOB 2 its drift */
static const char *const ASTRA_NAME[ND] = {"PITCH", "ENTROPY", "DRIFT", "RHYTHM", "SPACE"};
static const char *const ASTRA_CELL[ND] = {"PITCH", "ENTRO", "DRIFT", "RHYTM", "SPACE"};
/* ROSETTA (VOYNICH CODEX): the string's strike point, its mirror, its re-strike */
static const char *const STRING_NAME[ND] = {"PITCH", "POSITION", "MIRROR", "PLUCK", "SPACE"};
static const char *const STRING_CELL[ND] = {"PITCH", "POS", "MIRROR", "PLUCK", "SPACE"};
static const char *zone_name(uint32_t z)
{
    uint8_t o = CHARACTERS[sys.character % NCHAR].osc;
    return o == OSC_BALNEA ? BODY_NAME[z] : o == OSC_ASTRA ? ASTRA_NAME[z] : o == OSC_ROSETTA ? STRING_NAME[z] : ZONE_NAME[z];
}
static const char *zone_cell(uint32_t z)
{
    uint8_t o = CHARACTERS[sys.character % NCHAR].osc;
    return o == OSC_BALNEA ? BODY_CELL[z] : o == OSC_ASTRA ? ASTRA_CELL[z] : o == OSC_ROSETTA ? STRING_CELL[z] : ZONE_CELL[z];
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

static uint32_t top_key(void)                    /* what the top shows: redrawn when it changes */
{
    return sys.character | (uint32_t)sys.lvl[0] << 6 | (uint32_t)sys.lvl[1] << 13 |
           (uint32_t)sys.lvl[2] << 20 | (uint32_t)(sys.lvl[3] ^ sys.coupling) << 25;
}

static void draw_top(void)                       /* rows 0 .. 115 */
{
    const character_t *c = &CHARACTERS[sys.character % NCHAR];
    uint32_t z, i;
    char b[24], v[8];
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, "VOYNICH CODEX", T_MID);
    str_cpy(b, "FOLIO ", sizeof b);              /* (which of the four) */
    fmt_int(v, (int32_t)(sys.character % NCHAR) + 1);
    ui_cat(b, sizeof b, v);
    ui_cat(b, sizeof b, "/");
    fmt_int(v, (int32_t)NCHAR);
    ui_cat(b, sizeof b, v);
    cv_text_r(232, 4, &AF_S, b, T_THEME, T_BG);
    cv_text(ink_in(&AF_L, c->name, 240), 20, &AF_L, c->name, T_TEXT);
    for (i = 0; i < ND; i++)                     /* the couplings: an arc from cell i to cell j, its height the strength */
        for (z = 0; z < ND; z++) {
            int32_t w = c->cpl[i][z] * sys.coupling / 127, x0, x1, xm, h;
            if (i == z || !w)
                continue;
            x0 = (int32_t)i * 48 + 23;
            x1 = (int32_t)z * 48 + 23;
            xm = (x0 + x1) / 2;
            h = 6 + (w < 0 ? -w : w) / 4;
            cv_line(x0, 72, xm, 72 - h, w > 0 ? T_THEME : T_ACCENT);
            cv_line(xm, 72 - h, x1, 72, w > 0 ? T_THEME : T_ACCENT);
        }
    for (z = 0; z < ND; z++) {                   /* the five zones: a cell each, its level as a fill */
        int32_t x = (int32_t)z * 48, lv = z == D_PITCH ? 127 : sys.lvl[z - 1];
        cv_frame(x, 74, 47, 38, T_LINE);
        if (lv)
            cv_rect(x + 1, 74 + 37 - lv * 36 / 127, 45, lv * 36 / 127, T_SEL);
        cv_text(x + ink_in(&AF_S, zone_cell(z), 47), 78, &AF_S, zone_cell(z), lv ? T_TEXT : T_DIM);
        if (z != D_PITCH) {
            fmt_int(v, lv);
            cv_text(x + ink_in(&AF_S, v, 47), 94, &AF_S, v, T_TEXT);
        }
    }
    cv_blit(0, 0);
}

/* the voices, in the 240 x 78 above the text: every voice where it is (across SPACE, up PITCH, its size the level, a
 * ring TIMBRE). A snapshot of the audio side's voices: it moves on, the picture follows a frame later */
static void draw_voices(void)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++) {
        const voice_t *vo = &voice[k];
        int32_t x, y, r, e;
        if (vo->stage == ST_OFF)
            continue;
        e = vo->env >> 16;                       /* 0..256 */
        x = 6 + vo->dim[D_SPACE] * 228 / 127;
        y = 74 - ((int32_t)vo->note - 24) * 68 / 84;
        y = clamp(y, 4, 76);
        r = 1 + e * 5 / 256;
        cv_rect(x - r, y - r, 2 * r + 1, 2 * r + 1, vo->stage == ST_REL ? T_MID : T_ACCENT);
        if (vo->dim[D_TIMBRE] > 8) {
            int32_t q = r + 2 + vo->dim[D_TIMBRE] / 32;
            cv_frame(x - q, y - q, 2 * q + 1, 2 * q + 1, T_THEME);
        }
    }
}

static void draw_bottom(void)                    /* rows 116 .. 239 */
{
    char b[40], v[12];
    cv_begin(240, 124, T_BG);
    cv_rect(0, 0, 240, 1, T_LINE);
    draw_voices();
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
        shown_top = ~top_key();
        last = fm1_ms - 1000u;
    }
    if (fm1_ms - last < 33u)                     /* (~30 frames/s) */
        return;
    last = fm1_ms;
    if (sys.page == PAGE_NETWORK) {
        static uint32_t net_ms;
        if (shown_top != 0xFFFFFFFEu || fm1_ms - net_ms > 100u) {   /* (it changes by itself) */
            net_ms = fm1_ms;
            shown_top = 0xFFFFFFFEu;
            draw_network();
        }
    } else if (top_key() != shown_top) {
        shown_top = top_key();
        draw_top();
    }
    draw_bottom();
}

static void draw_splash(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 84, 240, &AF_L, "VOYNICH", T_THEME, 1);
    draw_text_box(0, 128, 240, &AF_S, "CODEX", T_MID, 1);
    draw_text_box(0, 216, 240, &AF_S, UI_VERSION, T_DIM, 1);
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
    if (synth_beat < 0x40000000u)                        /* ARP: the beat (RHYTHM's grid) */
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
static void ui_value(const char *name, int32_t v)
{
    char b[24], n[12];
    str_cpy(b, name, sizeof b);
    ui_cat(b, sizeof b, " ");
    fmt_int(n, v);
    ui_cat(b, sizeof b, n);
    ui_say(b);
}

static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0) | rm_btn, j;
    int32_t d;
    int home = (fm1_in.buttons & btn_bit(B_HOME)) != 0u;
    rm_btn = 0;
    if (pressed & btn_bit(B_GLO)) {
        sys.page = sys.page == PAGE_MORPHIC ? PAGE_NETWORK : PAGE_MORPHIC;
        ui_force = 1;
    }
    if (sys.page == PAGE_NETWORK) {              /* the NETWORK view: SELECT, PRESETS, PLAY, REC are its own */
        /* (as HAWK CHUA's BLE MIDI page, ui.c page 21: the same calls, the same answers) */
        if ((d = panel_enc(EN_K1)) != 0) {
            int32_t mode = clamp((int32_t)ble_app_mode() + d, BLE_APP_OFF, BLE_APP_HOST);
            int r = ble_app_set_mode((uint8_t)mode);
            ui_say(r ? "BLE MODE UNAVAILABLE" : mode == BLE_APP_OFF ? "BLE OFF" :
                   mode == BLE_APP_DEVICE ? "BLE DEVICE" : "BLE HOST");
        }
        if ((d = panel_enc(EN_K2)) != 0) {
            int r = ble_app_scan_start();
            ui_say(r == 0 ? "BLE SCANNING" : r == -2 ? "BLE: WAIT" :
                   r == -3 ? "BLE: DISCONNECT FIRST" : "BLE: SELECT HOST");
        }
        if ((d = panel_enc(EN_K3)) != 0) {
            uint8_t count = ble_app_scan_count();
            if (count) {
                net_cursor = (uint8_t)(((int32_t)net_cursor + d + 6 * count) % count);
                ui_say("BLE DEVICE SELECTED");
            } else
                ui_say("BLE: SCAN FIRST");
        }
        if ((d = panel_enc(EN_K4)) != 0) {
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
    if (sys.page == PAGE_MORPHIC && (d = panel_enc(EN_PRESET)) != 0) {
        character_load((uint32_t)((int32_t)sys.character + NCHAR * 8 + d) % NCHAR);
        ui_say(CHARACTERS[sys.character].name);
    }
    for (j = 0; j < 4u && sys.page == PAGE_MORPHIC; j++)
        if ((d = panel_enc(EN_K1 + j)) != 0) {
            sys.lvl[j] = (uint8_t)clamp(sys.lvl[j] + d * 2, 0, 127);
            if (j == 0u && CHARACTERS[sys.character % NCHAR].osc == OSC_ROSETTA) {   /* (the strike point: k/24) */
                char b[24], n[8];
                str_cpy(b, "POSITION ", sizeof b);
                fmt_int(n, (int32_t)rosetta_pos(sys.lvl[0]));
                ui_cat(b, sizeof b, n);
                ui_cat(b, sizeof b, "/24");
                ui_say(b);
            } else
                ui_value(zone_name(j + 1u), sys.lvl[j]);
        }
    if ((d = panel_enc(EN_ALGO)) != 0) {
        if (home) {
            sys.coupling = (uint8_t)clamp(sys.coupling + d * 2, 0, 127);
            ui_value("COUPLING", sys.coupling);
        } else {
            sys.bpm = (uint8_t)clamp(sys.bpm + d, 40, 240);
            ui_value("TEMPO", sys.bpm);
        }
    }
    if (pressed & btn_bit(B_OCTDN) && sys.octave > OCT_MIN)
        sys.octave--;
    if (pressed & btn_bit(B_OCTUP) && sys.octave < OCT_MAX)
        sys.octave++;
    if (pressed & btn_bit(B_SAVE))
        ui_say(!settings_save() ? "SAVED" : flash_ok ? "SAVE FAILED" : "NO FLASH");
}
