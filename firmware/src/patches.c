/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: PRESETS, 128 composed sounds (the user's wish, 8 Dec). A sound sets the model and its four knobs,
 * ADSR, VCA, LFO, FOLD, the filter world and its knobs, the ORGANISM and the FX hybrid and its knobs; the player
 * (ARP, SEQ), the tempo and the octave stay as they are. The table: patches.h, written by tools/gen_patches.py.
 * Main loop only (ui.c, keys.c's MIDI program change). */
typedef struct {
    const char *name;
    uint8_t model, lvl[4], adsr[4], vca[4], lfo[4], fold[4], world, filt[4], org[4], fx_algo, fx[4];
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
        sys.fold[j] = p->fold[j] & 127u;
        sys.filt[j] = p->filt[j] & 127u;
        sys.org[j] = p->org[j] & 127u;
        sys.fx[j] = p->fx[j] & 127u;
    }
    /* Older patches used selector slot 0 as FOLD OFF. Keep those sounds dry now
     * that every selectable slot is a real fold; remap the remaining ten slots. */
    {
        uint32_t old_fold = (uint32_t)(p->fold[0] & 127u) * 11u / 128u;
        if (old_fold == 0u)
            sys.fold[3] = 0;
        else
            sys.fold[0] = (uint8_t)(((old_fold - 1u) * 128u + 64u) / 10u);
    }
    sys.filt_world = (uint8_t)(p->world % NFW);
    sys.fx_algo = (uint8_t)(p->fx_algo % NFX);
    sys.patch = (uint8_t)(n % NPATCH);
}
