/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: PRESETS, 128 composed sounds (the user's wish, 8 Dec). A sound sets the model and its four knobs,
 * ADSR, VCA, LFO, FOLD, the filter world and its knobs, the ORGANISM and the FX hybrid and its knobs; since v0.3.0
 * (the user's wish, 11 Dec) also the reverb layer, the SLOPE and the players (SEQ and ARP, their engines and knobs):
 * some sounds play by themselves once a key is held. The tempo and the octave stay as they are. The table: patches.h, written by tools/gen_patches.py.
 * Main loop only (ui.c, keys.c's MIDI program change). */
typedef struct {
    const char *name;
    uint8_t model, lvl[4], adsr[4], vca[4], lfo[4], fold[4], world, filt[4], org[4], fx_algo, fx[4];
    uint8_t rev_algo, rev[4], slope_algo, slope[4], seq_algo, seq[4], arp_algo, arp[4];   /* (v0.3.0) */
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
        sys.fx[j] = p->fx[(j + 3u) & 3u] & 127u;
        sys.rev[j] = p->rev[j] & 127u;
        sys.slope[j] = p->slope[j] & 127u;
        sys.seq[j] = p->seq[j] & 127u;
        sys.arp[j] = p->arp[j] & 127u;
    }
    sys.rev_algo = (uint8_t)(p->rev_algo % NREV);
    sys.slope_algo = (uint8_t)(p->slope_algo % NSLOPE);
    sys.seq_algo = (uint8_t)(p->seq_algo % NSEQ);
    sys.arp_algo = (uint8_t)(p->arp_algo % NARP);
    /* Preset data keeps its legacy order: TYPE, DRIVE, BIAS, MIX.
     * The live controls are DRY, DRIVE, BIAS, TYPE. */
    {
        uint32_t old_fold = (uint32_t)(p->fold[0] & 127u) * 11u / 128u;
        sys.fold[0] = old_fold == 0u ? 0u : (p->fold[3] & 127u);
        sys.fold[1] = p->fold[1] & 127u;
        sys.fold[2] = p->fold[2] & 127u;
        sys.fold[3] = old_fold == 0u ? 0u : (uint8_t)(((old_fold - 1u) * 128u + 64u) / NFOLD);
    }
    sys.filt_world = (uint8_t)(p->world % NFW);
    sys.fx_algo = (uint8_t)(p->fx_algo % NFX);
    sys.patch = (uint8_t)(n % NPATCH);
}
