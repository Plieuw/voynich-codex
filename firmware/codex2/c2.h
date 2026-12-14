/* SPDX-License-Identifier: GPL-3.0-only */
/* CODEX 2: the sound engine (docs/CODEX2_CONCEPT.md). One translation unit with c2_models.c and c2_voice.c.
 *
 * Rules kept throughout (learnt in CODEX 1):
 *  - the sample path only multiplies, adds and shifts: no division (the PI32v2 divider; no 64-bit division at all);
 *    what needs one is worked out once a block;
 *  - every knob is smoothed once a block (~10 ms); every gain a model or a stage applies is glided per sample;
 *  - resonators round towards zero (no limit cycles: CODEX 1's MODAL buzzed for ever);
 *  - every state is reset by c2_reset() and at a note's start, so runs repeat bit for bit; the voices can be rendered
 *    in any split between the two cores and sum to the same. */
#ifndef C2_H
#define C2_H
#include <stdint.h>

#define C2_CTL 32u                               /* a block */
#define C2_NV 8u                                 /* voices */
#define C2_NG 8u                                 /* a model's glided gains */
#define C2_NMODE 16u                             /* the modal bank's modes */
#define C2_DL 2048u                              /* a voice's delay line (HARP, TUBE): down to ~22 Hz */
#define C2_NB 4u                                 /* HYDROPHONE's bubbles */
#define C2_NLANE 8u                              /* modulation lanes */

/* the modulation's sources and destinations */
enum { C2_SRC_NONE, C2_SRC_LFO1, C2_SRC_LFO2, C2_SRC_SLOPE, C2_SRC_VELOCITY, C2_SRC_PITCH, C2_SRC_BEAT, C2_SRC_RANDOM, C2_NSRC };
enum { C2_DST_K1, C2_DST_K2, C2_DST_K3, C2_DST_K4, C2_DST_CUTOFF, C2_DST_RESO, C2_DST_FOLD, C2_DST_FX1, C2_DST_FX2,
       C2_DST_FXMIX, C2_DST_ROOM, C2_DST_DRIVE, C2_DST_PITCH, C2_DST_VOLUME, C2_NDST };
enum { C2_PLAY_OFF, C2_PLAY_ARP, C2_PLAY_SEQ, C2_NPLAY };
enum { C2_SLOPE_GATE, C2_SLOPE_TRIG, C2_SLOPE_CYCLE, C2_SLOPE_FOLLOW, C2_NSLOPE };

/* the twelve models in five families (SNAAR ADEM SLAG GOLF SPECTRUM) */
enum { C2_ROSETTA, C2_HARP, C2_TUBE, C2_HYDRO, C2_MODAL, C2_MEMBRANE, C2_BALNEA, C2_ORBIT, C2_FOLD, C2_ZODIAC,
       C2_HERBARIUM, C2_ASTRA, C2_NMODEL };

enum { C2_FX_OFF, C2_FX_ECHO, C2_FX_TAPE, C2_FX_CHORUS, C2_FX_HARM, C2_FX_SHIMMER, C2_FX_GRAINS, C2_FX_RESON,
       C2_FX_REVERSE, C2_NFX };
#define C2_NROOM 4u

/* the sum: MATERIE, RUIMTE, OOR, UIT (0..127 each) */
typedef struct {
    uint8_t drive, tone;                         /* MATERIE (TONE 64: flat) */
    uint8_t fx, fxk[4];                          /* the FX and its knobs (MIX first) */
    uint8_t room, rk[4];                         /* the room: MIX SIZE DECAY DAMP */
    uint8_t ear[2];                              /* BINAURAL: BEAT (0 off), FOCUS (127: all) */
    uint8_t volume, expr;                        /* UIT: VOLUME (100 unity), MIDI EXPRESSION */
} c2_mix_t;

/* the sound: everything a preset holds for the voices (0..127 each) */
typedef struct {
    uint8_t model, knob[4];
    uint8_t adsr[4];                             /* ATTACK DECAY SUSTAIN RELEASE */
    uint8_t vca[4];                              /* LEVEL CURVE VELOCITY SPREAD (the voices' places left .. right) */
    uint8_t fold[3];                             /* DRIVE BIAS MIX (MIX 0: no fold, no work) */
    uint8_t filt[4];                             /* CUTOFF RESONANCE MORPH (LP BP HP) KEYTRACK */
    uint8_t lfo[2][2];                           /* two LFOs: RATE (on the beat), SHAPE */
    uint8_t slope[3];                            /* the SLOPE: MODE (GATE TRIGGER CYCLE FOLLOW), RISE, FALL */
    uint8_t lane[C2_NLANE][3];                   /* eight lanes: SOURCE (0 none), DESTINATION, AMOUNT (64: none) */
    uint8_t play[5];                             /* the player: MODE (OFF ARP SEQ), RATE, then ARP: ORDER RANGE GATE,
                                                  * SEQ: FORM STEPS DENSITY */
} c2_sound_t;

enum { C2_OFF, C2_ATK, C2_DEC, C2_SUS, C2_REL };

typedef struct {
    uint8_t stage, note, vel, model;
    uint32_t age;                                /* note-ons counted when it started (the oldest goes first) */
    uint32_t inc, inc0;                          /* the note's phase step now (bent), and its own */
    uint32_t ph[4];                              /* phases */
    int32_t env;                                 /* Q24 */
    int32_t g[C2_NG];                            /* the model's gains now (glided towards the block's) */
    int32_t s[16];                               /* the model's own small state */
    int32_t y1[C2_NMODE], y2[C2_NMODE];          /* the modal bank */
    int32_t mb[C2_NMODE], mr[C2_NMODE], mx[C2_NMODE];   /* its coefficients (2 r cos w, r^2: Q29) and inputs (Q15) */
    uint32_t bi[C2_NB];                          /* HYDROPHONE: the bubbles' steps, */
    int32_t ba[C2_NB];                           /* their amplitudes */
    uint32_t rnd;
    int32_t edge;                                /* the soft edge (a one-pole at ~12 kHz) */
    int32_t f1, f2;                              /* the filter */
    int32_t fa[3];                               /* its coefficients now, Q16 */
    int16_t dl[C2_DL];                           /* the delay line */
    uint32_t dw;
} c2_voice_t;

typedef struct {
    c2_sound_t snd;
    c2_mix_t mix;
    int32_t ks[4];                               /* the model's knobs smoothed, Q16 (0 .. 127 << 16) */
    uint32_t bpm, beat, beats;                   /* the tempo; the beat's phase (2^32 a beat) and beats counted */
    uint8_t mem[4], nmem;                        /* the last four notes played (HERBARIUM) */
    uint32_t starts;                             /* note-ons counted */
    uint32_t clock;                              /* samples since the start */
    uint32_t ext_inc;                            /* an external MIDI clock's beat step a sample (0: the tempo's own) */
    uint8_t beat_hold;                           /* the beat is not restarted by a first note (a player, a clock) */
    int16_t mod[C2_NDST];                        /* the lanes' sum per destination (knob units, Q8) */
    int32_t src[C2_NSRC];                        /* the sources now (Q15) */
    uint32_t bend;                               /* the pitch now: x (Q16): MIDI bend and the PITCH lane */
    int16_t pb;                                  /* MIDI pitch bend (Q8 semitones, +-2) */
    uint8_t last_note, last_vel;
    uint32_t budget, cost_used;                  /* the voices' budget (cost units) and what plays */
    /* the block's shared values (c2_block_begin) */
    uint32_t atk, dec, rel;                      /* the envelope's steps (Q16 coefficients; attack: Q24 a sample) */
    int32_t sus;                                 /* Q24 */
    int32_t gain;                                /* VCA LEVEL x the model's trim, Q12 */
    int32_t curve, velo;                         /* VCA CURVE and VELOCITY, Q15 */
    int32_t fold_g, fold_b, fold_mix;            /* the fold: drive Q8, bias (a phase), mix Q15 */
    uint32_t cut;                                /* the filter's cutoff index Q8 (0 .. 255 << 8) */
    int32_t fk;                                  /* its damping k, Q16 */
    int32_t morph;                               /* LP -> BP -> HP, Q15 */
    c2_voice_t v[C2_NV];
} c2_engine_t;

extern c2_engine_t c2;

void c2_reset(void);                             /* silence, every state from the start */
void c2_note_on(uint32_t note, uint32_t vel);
void c2_note_off(uint32_t note);
void c2_block_begin(uint32_t n);                 /* the block's shared values (core 0, before the voices) */
void c2_render(uint32_t mask, int32_t *l, int32_t *r, uint32_t n);   /* the voices in mask, added into l, r */
void c2_block_end(uint32_t n);                   /* the beat moves on (core 0, after the voices) */
uint32_t c2_model_cost(uint32_t model);          /* a voice's cost in units (CODEX 2's budget) */
void c2_mod_block(uint32_t n);                   /* the modulation (core 0, before c2_block_begin) */
void c2_play_key(uint32_t note, uint32_t vel, int on);   /* a key (the keyboard, MIDI): to the player or a voice */
void c2_play_loop(void);                         /* PLAY: the LOOP on (from the next beat) or off */
void c2_play_block(uint32_t n);                  /* the player (core 0, first in the block) */
void c2_midi_byte(uint32_t src, uint8_t b);      /* MIDI in, a byte at a time (src 0..3: USB TRS BLE other) */
void c2_midi_block(void);                        /* once a block: a stopped clock let go */
void c2_midi_channel(uint32_t ch);               /* 0 all, 1..16 */
void c2_play_sustain(int down);
void c2_play_restart(void);
uint32_t c2_play_looping(void);                  /* 0 off, 1 waiting for its beat, 2 running */
void c2_mod_reset(void);
void c2_play_reset(void);
void c2_midi_reset(void);
uint32_t c2_midi_wheel(void);
void c2_sum_reset(void);                         /* the sum's memories and states from the start */
void c2_sum_block(int32_t *l, int32_t *r, int16_t *out, uint32_t n);   /* l, r (the voices) -> out (16-bit pairs) */
extern const char *const C2_MODEL_NAME[C2_NMODEL];
extern const char *const C2_FX_NAME[C2_NFX];
extern const char *const C2_FX_KNOB[C2_NFX][4];
extern const char *const C2_ROOM_NAME[C2_NROOM];
extern const char *const C2_ROOM_KNOB[4];
extern const char *const C2_EAR_KNOB[2];
extern const char *const C2_SRC_NAME[C2_NSRC];
extern const char *const C2_DST_NAME[C2_NDST];
extern void (*c2_program)(uint32_t n);           /* MIDI program change: the presets (set by the firmware) */
extern const char *const C2_KNOB_NAME[C2_NMODEL][4];

#endif
