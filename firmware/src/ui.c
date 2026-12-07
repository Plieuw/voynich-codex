/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL basis: the screen, the LEDs, the buttons and the saved settings. Main loop only.
 *
 * The screen is one canvas (the design documents: no virtual buttons or menus), in two parts:
 *   top     the character, the mode, the five zones with their levels and the couplings between them (arcs)
 *   bottom  the constellation: every sounding voice where it is (across: SPACE, up: PITCH, size: its level, a ring:
 *           TIMBRE); then the note, octave, voices, tempo, the second core, the audio load, a status line
 * Controls:
 *   PRESETS   the character (Basis, Matrix, Organism, Pulse, Dream, Chaos, Resonance): levels, couplings, mode
 *   SELECT    the mode: MATRIX, MORPH, ECOSYSTEM
 *   KNOB 1..4 the levels of TIMBRE, MOTION, RHYTHM, SPACE
 *   ALGORITHM the tempo (RHYTHM); with HOME held: how strongly the couplings act
 *   HOME held + PRESETS  the play model (KEYS, ORBIT, MYCELIUM, FLUX, TOTEM: models.c)
 *   HOME held + SELECT   the visual world (CONSTELLATION, ORGANISM, TERRAIN)
 *   OCT- / OCT+ the octave (both held 5 s: update mode, main.c); SAVE keeps all of it
 *   GLO       the NETWORK view (BLE MIDI, the start of SYNAPTIC), connected as on HAWK CHUA's BLE MIDI page:
 *             KNOB 1 BLE MODE (OFF, DEVICE, HOST: turning it starts the radio), KNOB 2 SCAN, KNOB 3 the DEVICE,
 *             KNOB 4 LINK (connect / disconnect). GLO again: back. The radio is off at every power-on (builds without
 *             BLE say so)
 *   GLO 2x    the SYNAPTIC view: the other nodes and how they are reached (a line: direct; dotted: through others),
 *             PRESETS the peer, KNOB 1 MODE (PLAY, ECHO, CALL, MUTATION, GRAFT), KNOB 2 SEND, KNOB 3 RECEIVE (NONE,
 *             NOTES, LEVELS, ALL), KNOB 4 INFLUENCE (synnet.c)
 *   GLO 3x    the DIAG view: the hardware audit's numbers (KNOB 1 clears the peaks). GLO 4x: back */
#define UI_VERSION FELUCCA_VERSION
#define UI_PALETTE 4u                    /* VIOLET (build/gen/ui_palettes.h) */
#define SET_MAGIC 0x4C494D32u            /* "LIM2": v0.1 .. v0.2 (read, moved over) */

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
/* The saved state (Musical Memory MVP, blueprint §6): one versioned record, checked by a CRC, written only by SAVE
 * (main loop, never the audio side). Older records are read and moved over; a damaged one is ignored (the defaults
 * play). tests/ui_shot.c: round trip, a damaged CRC, an older version, a cut-off record, LIM2. */
#define SET_MAGIC3 0x4C494D33u           /* "LIM3" */
#define SET_VERSION 3u
typedef struct {
    uint32_t magic;
    uint16_t version, size;              /* SET_VERSION, sizeof: a later firmware reads what it knows */
    int8_t octave;
    uint8_t character, species_version, mode;
    uint8_t lvl[4];
    uint8_t bpm, coupling, model, world;
    uint16_t node_id, pad;
    uint32_t seed;
    uint32_t crc;                        /* CRC-32 of everything before it */
} settings_t;
typedef struct {                         /* LIM2 (v0.1 .. v0.2): read, never written */
    uint32_t magic;
    int8_t octave;
    uint8_t character, mode, bpm;
    uint8_t lvl[4];
    uint8_t coupling, pad[3];
    uint16_t node_id;                    /* (v0.2 only) */
    uint8_t model, world;                /* (v0.2 only) */
} settings2_t;
static uint32_t settings_from;           /* the record found at power-on: 0 none, 2 LIM2, 3 LIM3, 0xBAD damaged */
static uint32_t fl_jedec_id;             /* the flash chip's JEDEC ID (the DIAG view) */

static uint32_t crc32(const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *b++;
        for (k = 0; k < 8u; k++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static void character_load(uint32_t ch)          /* its levels and mode (the knobs then change them) */
{
    uint32_t j;
    ch %= NCHAR;
    sys.character = (uint8_t)ch;
    sys.mode = CHARACTERS[ch].mode;
    for (j = 0; j < 4u; j++)
        sys.lvl[j] = CHARACTERS[ch].lvl[j];
    if (CHARACTERS[ch].model_p1)                 /* (a species: its play model, its world, its seed) */
        sys.model = (uint8_t)(CHARACTERS[ch].model_p1 - 1u);
    if (CHARACTERS[ch].world_p1)
        sys.world = (uint8_t)(CHARACTERS[ch].world_p1 - 1u);
    sys.seed = CHARACTERS[ch].seed ? CHARACTERS[ch].seed : 0x9E3779B9u * (ch + 1u);
}

static void settings_boot(void)          /* power-on, before the audio */
{
    uint32_t f = irq_save();
    fl_jedec_id = FL_FAR(fl_jedec_ram)();
    flash_ok = fl_id_ok(fl_jedec_id);    /* (either flash chip the FM-1 ships with: fm1_flash.h) */
    if (fl_emulated())
        fm1_emu = 1;
    irq_restore(f);
    sys.octave = 0;                      /* the defaults (what plays when nothing good is saved) */
    sys.bpm = 120;
    sys.coupling = 100;
    sys.model = 0;
    sys.world = 0;
    character_load(0);
    settings_from = 0;
    syn_id = 0;
    if (flash_ok) {
        union { settings_t v3; settings2_t v2; uint8_t raw[64]; } r;
        int n;
        memset(&r, 0, sizeof r);
        n = st_load(OBJ_SETTINGS, &r, sizeof r);
        uint32_t want = 0;
        if (n >= (int)sizeof(settings_t) && r.v3.size >= sizeof(settings_t) && r.v3.size <= (uint32_t)n)
            memcpy(&want, r.raw + r.v3.size - 4u, 4);    /* (the CRC sits last; memcpy: any alignment) */
        if (n >= (int)sizeof(settings_t) && r.v3.magic == SET_MAGIC3 && r.v3.size >= sizeof(settings_t) &&
            r.v3.size <= (uint32_t)n && crc32(&r.v3, r.v3.size - 4u) == want) {
            /* (a later, longer record: its first fields are these) */
            uint32_t j;
            settings_from = 3;
            sys.octave = (int8_t)clamp(r.v3.octave, OCT_MIN, OCT_MAX);
            character_load(r.v3.character % NCHAR);
            sys.mode = (uint8_t)(r.v3.mode % NMODES);
            for (j = 0; j < 4u; j++)
                sys.lvl[j] = r.v3.lvl[j] & 127u;
            sys.bpm = (uint8_t)clamp(r.v3.bpm, 40, 240);
            sys.coupling = r.v3.coupling & 127u;
            sys.model = (uint8_t)(r.v3.model % NPM);
            sys.world = (uint8_t)(r.v3.world % 3u);
            syn_id = r.v3.node_id & 0x3FFFu;
            if (r.v3.seed)
                sys.seed = r.v3.seed;
        } else if (n >= 16 && r.v2.magic == SET_MAGIC) {   /* LIM2: moved over (no CRC to check: every field clamped) */
            uint32_t j;
            settings_from = 2;
            sys.octave = (int8_t)clamp(r.v2.octave, OCT_MIN, OCT_MAX);
            character_load(r.v2.character % NCHAR);
            sys.mode = (uint8_t)(r.v2.mode % NMODES);
            sys.bpm = (uint8_t)clamp(r.v2.bpm, 40, 240);
            sys.coupling = r.v2.coupling & 127u;
            for (j = 0; j < 4u; j++)
                sys.lvl[j] = r.v2.lvl[j] & 127u;
            if (n >= (int)sizeof(settings2_t)) {
                syn_id = r.v2.node_id & 0x3FFFu;
                sys.model = (uint8_t)(r.v2.model % NPM);
                sys.world = (uint8_t)(r.v2.world % 3u);
            }
        } else if (n > 0)
            settings_from = 0xBADu;              /* (damaged or unknown: the defaults play, the next SAVE replaces it) */
    }
    if (!syn_id) {                               /* a new node: an identity from the clock (kept by the next SAVE) */
        uint32_t t = fm1_ticks() * 2654435761u ^ fm1_ms * 40503u;
        syn_id = (uint16_t)(1u + (t >> 7) % 0x3FFEu);
    }
}

static int settings_save(void)           /* 0 = saved */
{
    settings_t s;
    uint32_t j;
    if (!flash_ok)
        return 1;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC3;
    s.version = SET_VERSION;
    s.size = sizeof s;
    s.octave = sys.octave;
    s.character = sys.character;
    s.species_version = SPECIES_VERSION;
    s.mode = sys.mode;
    for (j = 0; j < 4u; j++)
        s.lvl[j] = sys.lvl[j];
    s.bpm = sys.bpm;
    s.coupling = sys.coupling;
    s.model = sys.model;
    s.world = sys.world;
    s.node_id = syn_id;
    s.seed = sys.seed;
    s.crc = crc32(&s, sizeof s - 4u);
    return st_save(OBJ_SETTINGS, &s, sizeof s);
}

/* ------------------------------------------------------------ screen --- */
static const char *const ZONE_NAME[ND] = {"PITCH", "TIMBRE", "MOTION", "RHYTHM", "SPACE"};
static const char *const ZONE_CELL[ND] = {"PITCH", "TIMBRE", "MOTION", "RHYTM", "SPACE"};   /* (what fits a cell) */

static void note_name(char *b, uint32_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char v[8];
    str_cpy(b, NN[n % 12u], 8);
    fmt_int(v, (int32_t)(n / 12u) - 1);
    ui_cat(b, 8, v);
}

/* -------------------------------------------------------------- diag --- */
/* The DIAG view (GLO 3x): the hardware audit's numbers (docs/engineering/FM1_HARDWARE_PROFILE.md), read on the device.
 * Peaks since power-on; KNOB 1 clears them. Reading only: nothing here changes how anything runs. */
static void hex4(char *b, uint32_t v);
extern uint32_t _data_start[], _bss_end[], _pool_start[], _pool_end[];   /* (app.ld) */
#define _ustack_top _guard1                      /* (app.ld: the main stack ends where guard band 1 starts) */
#define STACK_MARK 0x5AA5C33Cu
static struct { uint32_t ui_us, ui_us_max, stack_painted; } diag;

static void diag_stack_paint(void)               /* main.c, first thing: the free part of the main stack marked */
{
    volatile uint32_t here = 0;
    uint32_t *p = (uint32_t *)((uintptr_t)_ustack_lo + 256u), *e = (uint32_t *)((uintptr_t)&here - 1024u);
    if ((uintptr_t)&here <= (uintptr_t)_ustack_lo || (uintptr_t)&here > (uintptr_t)_ustack_top)
        return;                                  /* (not on the main stack: nothing marked, the view says so) */
    while (p < e)
        *p++ = STACK_MARK;
    diag.stack_painted = 1;
}

static uint32_t diag_stack_used(void)            /* bytes of the main stack ever used (marks overwritten) */
{
    const uint32_t *p = (const uint32_t *)((uintptr_t)_ustack_lo + 256u);
    if (!diag.stack_painted)
        return 0;
    while ((uintptr_t)p < (uintptr_t)_ustack_top && *p == STACK_MARK)
        p++;
    return (uint32_t)((uintptr_t)_ustack_top - (uintptr_t)p);
}

static void diag_line(int32_t y, const char *a, int32_t v1, const char *b, int32_t v2, const char *c)
{
    char t[48], n[12];
    str_cpy(t, a, sizeof t);
    if (v1 >= 0) { fmt_int(n, v1); ui_cat(t, sizeof t, n); }
    ui_cat(t, sizeof t, b);
    if (v2 >= 0) { fmt_int(n, v2); ui_cat(t, sizeof t, n); }
    ui_cat(t, sizeof t, c);
    cv_text(6, y, &AF_S, t, T_TEXT);
}

static void draw_diag(void)                      /* the top, in the DIAG view: rows 0 .. 115 */
{
    char t[40], h[8];
    uint32_t half_us = HALF_FRAMES * 1000000u / 44118u;   /* (2,901 us: the time one half may take) */
    cv_begin(240, 116, T_BG);
    str_cpy(t, "DIAG  ", sizeof t);
    ui_cat(t, sizeof t, UI_VERSION);
    ui_cat(t, sizeof t, "  NODE ");
    hex4(h, syn_id);
    ui_cat(t, sizeof t, h);
    cv_text(6, 2, &AF_S, t, T_THEME);
    str_cpy(t, "FLASH ", sizeof t);
    hex4(h, fl_jedec_id >> 8);
    ui_cat(t, sizeof t, h);
    hex4(h, fl_jedec_id & 0xFFu);
    ui_cat(t, sizeof t, h + 2);
    ui_cat(t, sizeof t, flash_ok ? " OK  SAVED " : " ??  SAVED ");
    ui_cat(t, sizeof t, settings_from == 3u ? "LIM3" : settings_from == 2u ? "LIM2" : settings_from ? "BAD" : "NONE");
    cv_text(6, 16, &AF_S, t, T_TEXT);
    diag_line(30, "HALF ", (int32_t)felucca_dbg.last_us, " MAX ", (int32_t)felucca_dbg.max_us, "");
    {
        char u[12];
        str_cpy(t, " / ", sizeof t);
        fmt_int(u, (int32_t)half_us); ui_cat(t, sizeof t, u);
        ui_cat(t, sizeof t, " US  LATE ");
        fmt_int(u, (int32_t)felucca_dbg.late); ui_cat(t, sizeof t, u);
        cv_text(130, 30, &AF_S, t, T_MID);
    }
    diag_line(44, "CPU ", (int32_t)(sys.cpu_q8 * 100u / 256u), "%  PEAK ",
              (int32_t)(felucca_dbg.max_us * 100u / half_us), "%");
    diag_line(58, "VOICES ", sys.voices, " ALLOWED ", synth_max, "");
    {
        char u[12];
        str_cpy(t, "MIN ", sizeof t);
        fmt_int(u, synth_max_min); ui_cat(t, sizeof t, u);
        cv_text(170, 58, &AF_S, t, T_MID);
    }
#if FELUCCA_CPU2
    diag_line(72, fm1_c1_on ? "CORE 2 ON  WAIT " : fm1_c1_gave_up ? "CORE 2 GAVE UP  WAIT " : "CORE 2 OFF  WAIT ",
              (int32_t)(fm1_c1_wait_max / FM1_TICKS_PER_US), " US  STACK ", (int32_t)fm1_cpu1_stack_used(), "");
#else
    diag_line(72, "ONE CORE (BUILT WITHOUT CORE 2)", -1, "", -1, "");
#endif
    diag_line(86, "RAM ", (int32_t)((uintptr_t)_bss_end - (uintptr_t)_data_start) / 1024, "K+",
              (int32_t)((uintptr_t)_pool_end - (uintptr_t)_pool_start) / 1024, "K");
    {
        char u[12];
        str_cpy(t, "STACK ", sizeof t);
        if (diag.stack_painted) {
            fmt_int(u, (int32_t)diag_stack_used()); ui_cat(t, sizeof t, u);
            ui_cat(t, sizeof t, " B");
        } else
            ui_cat(t, sizeof t, "?");
        cv_text(120, 86, &AF_S, t, T_TEXT);
    }
    diag_line(100, "UI ", (int32_t)(diag.ui_us / 1000u), " MS  MAX ", (int32_t)(diag.ui_us_max / 1000u), " MS");
    {
        char u[12];
        str_cpy(t, "NET DROP ", sizeof t);
        fmt_int(u, (int32_t)(net_in_drop + net_out_drop + syn.drop)); ui_cat(t, sizeof t, u);
        cv_text(150, 100, &AF_S, t, T_MID);
    }
    cv_blit(0, 0);
}

static void diag_clear(void)                     /* KNOB 1 in the DIAG view: the peaks start again */
{
    felucca_dbg.max_us = 0;
    felucca_dbg.late = 0;
    diag.ui_us_max = 0;
    synth_max_min = synth_max;
#if FELUCCA_CPU2
    fm1_c1_wait_max = 0;
#endif
}

/* ----------------------------------------------------------- network --- */
enum { PAGE_MORPHIC, PAGE_NETWORK, PAGE_SYNAPTIC, PAGE_DIAG };
static uint8_t syn_sel;                          /* the peer the SYNAPTIC view points at (router slot) */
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
    cv_text(ink_in(&AF_S, "INSTALL LIMINAL-BLE.FWSC", 240), 64, &AF_S, "INSTALL LIMINAL-BLE.FWSC", T_MID);
    (void)st; (void)n; (void)i; (void)b;
#else
    {   /* the two nodes: this FM-1 and the peer, a line between them while connected (SYNAPTIC's map, at its start) */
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

static void hex4(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (12u - 4u * i)) & 15u];
    b[4] = 0;
}

static int syn_sel_valid(void)                   /* the pointed-at peer is live; else the first that is */
{
    uint32_t k;
    if (syn_sel < SN_PEERS && syn.peer[syn_sel].live)
        return 1;
    for (k = 0; k < SN_PEERS; k++)
        if (syn.peer[k].live) {
            syn_sel = (uint8_t)k;
            return 1;
        }
    return 0;
}

static void draw_synaptic(void)                  /* the top, in the SYNAPTIC view: rows 0 .. 115 */
{
    char b[24];
    uint32_t k, n = 0, live[SN_PEERS], i;
    int flash = fm1_ms - syn_flash_ms < 150u;
    cv_begin(240, 116, T_BG);
    cv_text(8, 4, &AF_S, "SYNAPTIC", T_MID);
    str_cpy(b, "NODE ", sizeof b);
    hex4(b + 5, syn_id);
    cv_text_r(232, 4, &AF_S, b, T_THEME, T_BG);
    for (k = 0; k < SN_PEERS; k++)
        if (syn.peer[k].live)
            live[n++] = k;
    cv_rect(16, 34, 10, 10, flash ? T_TEXT : T_ACCENT);   /* this node */
    for (i = 0; i < n; i++) {                    /* the peers, and how each is reached */
        const sn_peer_t *p = &syn.peer[live[i]];
        int32_t x = n == 1u ? 200 : 70 + (int32_t)(i * 150u / (n - 1u)), y = i & 1u ? 50 : 24, t, len;
        uint16_t c = live[i] == syn_sel ? T_THEME : T_MID;
        len = x - 26;
        for (t = 0; t < len; t++)                /* (direct: solid; through other nodes: dotted) */
            if (p->hops <= 1u || (t / 3) % 2 == 0)
                cv_pset(26 + t, 39 + (y + 5 - 39) * t / len, c);
        if (live[i] == syn_sel)
            cv_rect(x - 1, y - 1, 12, 12, T_SEL);
        cv_rect(x, y, 10, 10, c);
    }
    if (!n) {
        cv_text(ink_in(&AF_S, "NO PEERS: CONNECT BLE (GLO)", 240), 64, &AF_S, "NO PEERS: CONNECT BLE (GLO)", T_MID);
        cv_blit(0, 0);
        return;
    }
    (void)syn_sel_valid();
    {
        const sn_peer_t *p = &syn.peer[syn_sel];
        peer_cfg_t *c = syn_cfg(syn_sel);
        static const char *const LBL[4] = {"1 MODE", "2 SEND", "3 RECEIVE", "4 INFL."};
        char val[4][16];
        str_cpy(b, "PEER ", sizeof b);
        hex4(b + 5, p->id);
        ui_cat(b, sizeof b, "  ");
        ui_cat(b, sizeof b, p->ncaps ? CHARACTERS[p->caps[0] % NCHAR].name : "?");
        ui_cat(b, sizeof b, p->hops > 1u ? "  (RELAYED)" : "");
        cv_text(8, 62, &AF_S, b, T_TEXT);
        str_cpy(val[0], IM_NAME[c->mode % NIM], 16);
        str_cpy(val[1], SEND_NAME[c->send % NSEND], 16);
        str_cpy(val[2], SEND_NAME[c->recv % NSEND], 16);
        fmt_int(val[3], c->influence);
        for (i = 0; i < 4u; i++) {
            int32_t x = (int32_t)(i * 60u);
            cv_text(x + 4, 80, &AF_S, LBL[i] + 2, T_MID);
            cv_text(x + 4, 94, &AF_S, val[i], T_TEXT);
        }
    }
    cv_blit(0, 0);
}

static uint32_t top_key(void)                    /* what the top shows: redrawn when it changes */
{
    uint32_t h = 2166136261u, v[9] = {sys.character, sys.model, sys.mode, sys.lvl[0], sys.lvl[1], sys.lvl[2],
                                      sys.lvl[3], sys.coupling, sys.world}, i;
    for (i = 0; i < 9u; i++)
        h = (h ^ v[i]) * 16777619u;
    return h;
}

static void draw_top(void)                       /* rows 0 .. 115 */
{
    const character_t *c = &CHARACTERS[sys.character % NCHAR];
    uint32_t z, i;
    char b[24], v[8];
    cv_begin(240, 116, T_BG);
    {
        char hd[24] = "LIMINAL  ";
        ui_cat(hd, sizeof hd, PM_NAME[sys.model % NPM]);
        cv_text(8, 4, &AF_S, hd, T_MID);
    }
    cv_text_r(232, 4, &AF_S, MODE_NAME[sys.mode % NMODES], T_THEME, T_BG);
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
        cv_text(x + ink_in(&AF_S, ZONE_CELL[z], 47), 78, &AF_S, ZONE_CELL[z], lv ? T_TEXT : T_DIM);
        if (z != D_PITCH) {
            fmt_int(v, lv);
            cv_text(x + ink_in(&AF_S, v, 47), 94, &AF_S, v, T_TEXT);
        }
    }
    (void)b;
    cv_blit(0, 0);
}

/* the visual worlds (the first design document): the sounding voices, drawn three ways, in the 240 x 78 above the
 * text. A snapshot of the audio side's voices: it moves on, the picture follows a frame later */
static const char *const WORLD_NAME[3] = {"CONSTELLATION", "ORGANISM", "TERRAIN"};

static void world_constellation(void)            /* every voice where it is: across SPACE, up PITCH, a ring TIMBRE */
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

static void world_organism(void)                 /* one living body: each voice a lobe (its note the count, TIMBRE the
                                                  * depth), breathing with MOTION, leaning with SPACE */
{
    int32_t px = 0, py = 0, x0 = 0, y0 = 0, a, cx = 120, lean = 0, n = 0;
    uint32_t k, t = fm1_ms;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF) {
            lean += voice[k].dim[D_SPACE] - 64;
            n++;
        }
    if (n)
        cx += lean / n / 2;
    for (a = 0; a <= 64; a++) {
        uint32_t th = (uint32_t)a << 26;         /* (a 64th of the round) */
        int32_t r = 14 * 256 + (int32_t)(sine_at(th * 3u + t * 150000u) >> 8) * 5;   /* (it breathes by itself) */
        int32_t x, y;
        for (k = 0; k < NVOICE; k++) {
            const voice_t *vo = &voice[k];
            if (vo->stage == ST_OFF)
                continue;
            r += (int32_t)((int64_t)sine_at(th * (2u + vo->note % 5u) + t * (40000u + vo->dim[D_MOTION] * 4000u)) *
                           (vo->env >> 16) * (8 + vo->dim[D_TIMBRE] / 8) >> 15) / 2;
            r += (int32_t)(vo->env >> 19);       /* (each voice makes it bigger too) */
        }
        r = clamp(r, 4 * 256, 36 * 256);
        x = cx + (int32_t)((int64_t)sine_at(th + 0x40000000u) * r >> 23);
        y = 40 + (int32_t)((int64_t)sine_at(th) * r >> 23) * 9 / 10;
        if (a) {
            cv_line(px, py, x, y, n ? T_THEME : T_MID);
            if (n && (a & 3) == 0)
                cv_line(cx, 40, x, y, T_TINT);   /* (its inside: faint spokes) */
        } else {
            x0 = x;
            y0 = y;
        }
        px = x;
        py = y;
    }
    cv_line(px, py, x0, y0, n ? T_THEME : T_MID);
    cv_rect(cx - 2, 38, 5, 5, n ? T_ACCENT : T_DIM);
}

static void world_terrain(void)                  /* the notes as places: the keyboard's range across, each voice a hill
                                                  * (its height the level, its width TIMBRE); the keys held marked */
{
    int32_t x, lo = KEY_BASE_NOTE + 12 * sys.octave, hi = lo + (int32_t)NKEYS - 1;
    uint32_t k;
    for (x = 0; x < 240; x += 2) {
        int32_t h = 0, nx = lo * 16 + x * (hi - lo) * 16 / 239;   /* (the note at x, x 16) */
        for (k = 0; k < NVOICE; k++) {
            const voice_t *vo = &voice[k];
            int32_t d, w;
            if (vo->stage == ST_OFF)
                continue;
            d = nx - vo->note * 16;
            d = d < 0 ? -d : d;
            w = 24 + vo->dim[D_TIMBRE];          /* (a brighter note a wider hill) */
            if (d < w)
                h += (int32_t)(vo->env >> 18) * (w - d) / w;   /* (env 0..64) */
        }
        h = clamp(h, 0, 70);
        if (h)
            cv_rect(x, 76 - h, 2, h, T_SEL);
        cv_pset(x, 76 - h, T_THEME);
        cv_pset(x + 1, 76 - h, T_THEME);
    }
    for (k = 0; k < NKEYS; k++)                  /* the keys held, below */
        if (fm1_in.notes >> k & 1u) {
            int32_t kx = (int32_t)k * 239 / (int32_t)(NKEYS - 1u);
            cv_rect(kx - 1, 77, 3, 3, T_ACCENT);
        }
}

static void draw_bottom(void)                    /* rows 116 .. 239 */
{
    char b[40], v[12];
    cv_begin(240, 124, T_BG);
    cv_rect(0, 0, 240, 1, T_LINE);
    if (sys.world == 1u)
        world_organism();
    else if (sys.world == 2u)
        world_terrain();
    else
        world_constellation();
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
    if (sys.page == PAGE_NETWORK || sys.page == PAGE_SYNAPTIC || sys.page == PAGE_DIAG) {
        static uint32_t net_ms;
        if (shown_top != 0xFFFFFFFEu - sys.page || fm1_ms - net_ms > 100u) {   /* (it changes by itself) */
            net_ms = fm1_ms;
            shown_top = 0xFFFFFFFEu - sys.page;
            if (sys.page == PAGE_NETWORK)
                draw_network();
            else if (sys.page == PAGE_SYNAPTIC)
                draw_synaptic();
            else
                draw_diag();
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
    draw_text_box(0, 84, 240, &AF_L, "LIMINAL", T_THEME, 1);
    draw_text_box(0, 128, 240, &AF_S, "MORPHIC KEYBOARD", T_MID, 1);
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
        if ((notes >> i) & 1u || totem_on[i])  /* (TOTEM: its objects stay lit) */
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
    if (synth_beat < 0x40000000u)                        /* ARP: the beat (RHYTHM's grid); SEQ with it: COLLECTIVE */
        led_on(nl, panel.btn[syn_led ? B_SEQ : B_ARP]);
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
        sys.page = sys.page == PAGE_MORPHIC ? PAGE_NETWORK : sys.page == PAGE_NETWORK ? PAGE_SYNAPTIC :
                   sys.page == PAGE_SYNAPTIC ? PAGE_DIAG : PAGE_MORPHIC;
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
    if (sys.page == PAGE_DIAG && panel_enc(EN_K1) != 0) {
        diag_clear();
        ui_say("PEAKS CLEARED");
    }
    if (sys.page == PAGE_SYNAPTIC) {             /* the SYNAPTIC view: the peer and its settings */
        if ((d = panel_enc(EN_PRESET)) != 0 && syn_sel_valid()) {
            uint32_t k = syn_sel, t;
            for (t = 0; t < SN_PEERS; t++) {     /* (the next live one, that way round) */
                k = (k + (d > 0 ? 1u : SN_PEERS - 1u)) % SN_PEERS;
                if (syn.peer[k].live)
                    break;
            }
            syn_sel = (uint8_t)k;
        }
        if (syn_sel_valid()) {
            peer_cfg_t *c = syn_cfg(syn_sel);
            if ((d = panel_enc(EN_K1)) != 0) {
                c->mode = (uint8_t)clamp(c->mode + d, 0, NIM - 1);
                ui_say(IM_NAME[c->mode]);
            }
            if ((d = panel_enc(EN_K2)) != 0)
                c->send = (uint8_t)clamp(c->send + d, 0, NSEND - 1);
            if ((d = panel_enc(EN_K3)) != 0)
                c->recv = (uint8_t)clamp(c->recv + d, 0, NSEND - 1);
            if ((d = panel_enc(EN_K4)) != 0)
                c->influence = (uint8_t)clamp(c->influence + d * 2, 0, 127);
        }
    }
    if (sys.page == PAGE_MORPHIC && home && (d = panel_enc(EN_PRESET)) != 0) {   /* HOME + PRESETS: the play model */
        sys.model = (uint8_t)((sys.model + NPM * 8 + d) % NPM);
        ui_say(PM_NAME[sys.model]);
    }
    if (sys.page == PAGE_MORPHIC && home && (d = panel_enc(EN_SELECT)) != 0) {   /* HOME + SELECT: the visual world */
        sys.world = (uint8_t)((sys.world + 3 * 8 + d) % 3);
        ui_say(WORLD_NAME[sys.world]);
    }
    if (sys.page == PAGE_MORPHIC && (d = panel_enc(EN_PRESET)) != 0) {
        character_load((uint32_t)((int32_t)sys.character + NCHAR * 8 + d) % NCHAR);
        ui_say(CHARACTERS[sys.character].name);
    }
    if (sys.page != PAGE_NETWORK && (d = panel_enc(EN_SELECT)) != 0) {   /* (the mode: also from SYNAPTIC) */
        sys.mode = (uint8_t)((sys.mode + NMODES * 8 + d) % NMODES);
        ui_say(MODE_NAME[sys.mode]);
    }
    for (j = 0; j < 4u && sys.page == PAGE_MORPHIC; j++)
        if ((d = panel_enc(EN_K1 + j)) != 0) {
            sys.lvl[j] = (uint8_t)clamp(sys.lvl[j] + d * 2, 0, 127);
            ui_value(ZONE_NAME[j + 1u], sys.lvl[j]);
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
