/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the level of each of the 128 composed sounds (a held C4, then a C-major chord), printed as
 * "n level rail name" (the louder of the attack's part and the held part) for tools/gen_patches.py --levels. Build: gcc -O2 -w tests/patch_levels.c -lm -pthread */
#define main liminal_main
#include "liminal_test.c"
#undef main
int main(void)
{
    uint32_t n, b, i;
    for (n = 0; n < NPATCH; n++) {
        int64_t e = 0, e1 = 0;
        uint32_t rail = 0, cnt = 0, cnt1 = 0;
        reset();
        patch_apply(n);
        sys.vca[0] = 100;                        /* (measured at unity: gen_patches.py sets LEVEL from this) */
        synth_note_on(60, 100, ZONE_ALL);
        synth_note_on(64, 90, ZONE_ALL);
        synth_note_on(67, 90, ZONE_ALL);
        for (b = 0; b < 2400u; b++) {            /* (~1.7 s; the first 0.5 s not counted: attacks, the FX fading in) */
            synth_render(buf, CTL);
            if (b >= 40u && b < 900u)            /* (the attack's part: plucks are heard there) */
                for (i = 0; i < 2u * CTL; i++, cnt1++)
                    e1 += buf[i] < 0 ? -buf[i] : buf[i];
            if (b < 700u)
                continue;
            for (i = 0; i < 2u * CTL; i++) {
                e += buf[i] < 0 ? -buf[i] : buf[i];
                rail += buf[i] >= 32767 || buf[i] <= -32767;
                cnt++;
            }
        }
        e /= cnt;
        e1 /= cnt1;
        printf("%u %lld %u %s\n", n, (long long)(e > e1 ? e : e1), rail, PATCHES[n].name);   /* (the louder part) */
    }
    return 0;
}
