/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: PRESETS, 128 composed sounds (the user's wish, 8 Dec). A sound sets the model and its four knobs,
 * ADSR, VCA, LFO, FOLD, the filter world and its knobs, the ORGANISM and the FX hybrid and its knobs; since v0.3.0
 * (the user's wish, 11 Dec) also the reverb layer, the SLOPE and the players (SEQ and ARP, their engines and knobs):
 * some sounds play by themselves once a key is held; since v0.3.7 the VOYNICH MATRIX and its LOGIC, every value as
 * its page shows it (the user: every sound can be made again on the instrument itself). The tempo and the octave stay as they are. The table: patches.h, written by tools/gen_patches.py.
 * Main loop only (ui.c, keys.c's MIDI program change). */
typedef struct {
    const char *name;
    uint8_t model, lvl[4], adsr[4], vca[4], lfo[4], fold[4], world, filt[4], org[4], fx_algo, fx[4];
    uint8_t rev_algo, rev[4], slope_algo, slope[4], seq_algo, seq[4], arp_algo, arp[4];   /* (v0.3.0) */
    uint8_t matrix[12], logic[6];                /* the VOYNICH MATRIX's four lanes and its LOGIC (v0.3.7) */
} patch_t;
#include "patches.h"
#define NPATCH 128u

static void patch_apply(uint32_t n)
{
    const patch_t *p = &PATCHES[n % NPATCH];
    uint32_t j;
    sys.character = (uint8_t)(p->model % NCHAR);
    for (j = 0; j < 4u; j++) {
        sys.lvl[j] = p->lvl[j] & 127u;
        sys.adsr[j] = p->adsr[j] & 127u;
        sys.vca[j] = p->vca[j] & 127u;
        sys.lfo[j] = p->lfo[j] & 127u;
        sys.filt[j] = p->filt[j] & 127u;
        sys.org[j] = p->org[j] & 127u;
        sys.fx[j] = p->fx[j] & 127u;              /* (v0.3.7: stored as the page shows them, MIX first) */
        sys.fold[j] = p->fold[j] & 127u;          /* (DRY DRIVE BIAS TYPE, as the page) */
        sys.rev[j] = p->rev[j] & 127u;
        sys.slope[j] = p->slope[j] & 127u;
        sys.seq[j] = p->seq[j] & 127u;
        sys.arp[j] = p->arp[j] & 127u;
    }
    sys.rev_algo = (uint8_t)(p->rev_algo % NREV);
    sys.slope_algo = (uint8_t)(p->slope_algo % NSLOPE);
    sys.seq_algo = (uint8_t)(p->seq_algo % NSEQ);
    sys.arp_algo = (uint8_t)(p->arp_algo % NARP);
    for (j = 0; j < 12u; j++)                    /* the MATRIX: source 0..10, destination 0..12, depth 0..127 */
        sys.matrix[j] = (uint8_t)(j % 3u == 0u ? p->matrix[j] % 11u : j % 3u == 1u ? p->matrix[j] % 13u : p->matrix[j] & 127u);
    sys.matrix_logic[0] = (uint8_t)(p->logic[0] % 46u);
    sys.matrix_logic[1] = (uint8_t)(p->logic[1] & 31u);
    for (j = 2; j < 6u; j++)
        sys.matrix_logic[j] = (uint8_t)(p->logic[j] & 7u);
    sys.filt_world = (uint8_t)(p->world % NFW);
    sys.fx_algo = (uint8_t)(p->fx_algo % NFX);
    sys.patch = (uint8_t)(n % NPATCH);
}
