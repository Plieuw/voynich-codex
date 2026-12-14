/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX (LIMINAL's basis): what the main loop and the audio interrupt share. Single writer per field:
 *   main loop writes:  octave, master_q12, batt_raw, cpu2, page, character, lvl, bpm, coupling
 *   audio ISR writes:  last_note, last_vel, voices, cpu_q8, ev_count; and MIDI CC 16..24 (keys.c) lvl, fx, fx_algo:
 *                      single bytes, a knob turned at the same moment may lose one step
 * Keep it small: every field here is a promise between two threads. */
enum { SEQ_CODEX, SEQ_CUBE, SEQ_TONNETZ, NSEQ };   /* the SEQ's engines (keys.c) */
enum { ARP_CIRCLE, ARP_DUAL, NARP };               /* the ARP's */
static volatile struct {
    int8_t octave;               /* OCT- / OCT+: -3..+3 */
    uint16_t master_q12;         /* MASTER pot: 0..4096 */
    uint8_t last_note, last_vel; /* the last note started (keys or MIDI); 0xFF = none yet */
    uint8_t voices;              /* voices sounding */
    uint32_t cpu_q8;             /* audio load, 256 = 100 % */
    int32_t batt_raw;            /* battery ADC, smoothed (main loop) */
    uint8_t cpu2;                /* the second core: 1 on (always started at power-on), 0 when it stopped answering */
    uint8_t page;                /* ui.c: the screen's page (the folio, or NETWORK) */
    uint32_t ev_count;           /* events.c: events dispatched since power-on (the screen shows it moving) */
    uint8_t midi_trs, midi_usb;  /* keys.c: TRS in on; USB 0 off 1 in 2 out 3 both */
    uint8_t midi_rx, midi_tx;    /* keys.c: RX channel 0 omni, 1..16; TX channel 0..15 */
    uint8_t midi_expr;           /* keys.c: BLE / MIDI CC 11 expression, 0..127; final output level */
    uint8_t hand_on, hand_cc[2], hand_inv;   /* ui.c hand_service: the HAND controller, two MIDI CCs (v0.3.7; 120: the model's own) */
    uint8_t character;           /* synth.c: the playing folio (CHARACTERS[], PRESETS) */
    uint8_t lvl[4];              /* synth.c: the zone levels TIMBRE MOTION RHYTHM SPACE, 0..127 (KNOB 1..4) */
    uint8_t bpm;                 /* synth.c: the RHYTHM zone's tempo, 40..240 (ALGORITHM) */
    uint8_t bpm_ext;             /* keys.c: the tempo an external MIDI clock gives (0: none); it has the say over bpm
                                  * (the user, 11 Dec; v0.3.1) */
    uint8_t clk_src;             /* keys.c: where that clock comes from: 0 none, 1 USB, 2 TRS, 3 BLE */
    uint8_t coupling;            /* synth.c: how strongly the folio's couplings act, 0..127 (HOME + ALGORITHM) */
    uint8_t adsr[4];             /* synth.c: the envelope A D S R, 0..127 (the ADSR page) */
    uint8_t vca[4];              /* synth.c: LEVEL CURVE VELO DRIVE, 0..127 (the VCA page) */
    uint8_t lfo[4];              /* synth.c: RATE DEPTH SPREAD SHAPE, 0..127 (the LFO page: on the folio's knobs) */
    uint8_t arp[4];              /* keys.c: MODE RATE RANGE GATE, 0..127 (the ARP page; MODE 0..15: off) */
    uint8_t seq[4];              /* keys.c: STEPS RATE ACCENT VARIATION, 0..127 (the SEQ page; STEPS 0: off) */
    uint8_t seq_algo;            /* keys.c: the SEQ's engine: CODEX, CUBE DANCE, TONNETZ (ALGORITHM on its page; v0.2.9) */
    uint8_t arp_algo;            /* keys.c: the ARP's engine: CIRCLE, DUAL (negative harmony) (v0.2.9) */
    uint8_t slope[4];            /* synth.c: the SLOPE (a second envelope, Serge-like): RISE FALL DEPTH DEST (v0.3.0) */
    uint8_t slope_algo;          /* synth.c: GATE TRIGGER CYCLE FOLLOW (ALGORITHM on its page) */
    uint8_t bin[4];              /* synth.c: BINAURAL (the EAR, v0.5.3): BEAT (0 off; the tempo x 1/8 .. 16), FOCUS, -, - */
    uint8_t fx_algo;             /* fx.c: the hybrid playing (FX_*; 0: off; the FX page: PRESETS) */
    uint8_t fx[4];               /* FX controls: MIX, then the three effect-specific parameters */
    uint8_t rev_algo;            /* fx.c: the second, serial reverb layer (REV_*; always one of four spaces) */
    uint8_t rev[4];              /* fx.c: DRY/WET SIZE DECAY/SHIMMER DAMPING, 0..127 */
    uint8_t fold[4];             /* FOLD controls: DRY DRIVE BIAS TYPE, each 0..127 */
    uint8_t filt_world;          /* filter.c: the filter world (FW_*; 0 off; the FILTER page: PRESETS) */
    uint8_t filt[4];             /* filter.c: its four knobs, 0..127 */
    uint8_t org[4];              /* filter.c: ORGANISM FEEDBACK VCM CROSS HARMONIC, 0..127 (the first three 0: off) */
    uint8_t patch;               /* patches.c: the last composed sound chosen with PRESETS (0..127) */
    uint8_t matrix[12];           /* four modulation lanes: source, destination, signed depth (64 = zero) */
    uint8_t matrix_logic[6];      /* HOME LOGIC: profile, inversion/output flags, four selectable input sources */
    int16_t player_seq_mod, player_arp_mod, player_logic_mod; /* live bipolar player control sources */
} sys = {.octave = 0, .master_q12 = 2048, .last_note = 0xFF, .cpu2 = 1, .bpm = 128, .coupling = 100,
         .lvl = {0, 0, 0, 64},
         .adsr = {10, 40, 127, 80}, .vca = {100, 64, 100, 0}, .lfo = {40, 0, 32, 0}, .arp = {0, 60, 0, 80},
         .seq = {0, 60, 40, 20}, .slope = {20, 60, 64, 0}, .fx_algo = 0, .fx = {64, 50, 50, 50}, .rev_algo = 0, .rev = {0, 64, 72, 64}, .fold = {127, 30, 64, 0}, .filt_world = 0, .filt = {90, 30, 0, 40}, .org = {0, 0, 0, 40},
         .midi_trs = 1, .midi_usb = 3, .midi_rx = 0, .midi_tx = 0, .midi_expr = 127, .hand_cc = {120, 120},
         .matrix = {0, 0, 64, 1, 3, 64, 2, 6, 64, 3, 11, 64}, .matrix_logic = {0, 0, 0, 1, 2, 3}};
