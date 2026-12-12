/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stdio.h>
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t sine_at(uint32_t phase) { (void)phase; return 0; }
#include "../firmware/src/dsp_prim.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "blep_test:%d: %s FAIL\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    uint32_t inc = 0x01000000u; /* 1/256 turn */
    int32_t a, b, c;
    CHECK(pr_polyblep_q15(0, 0) == -32767);
    CHECK(pr_polyblep_q15(16384, 1024) == 0);

    /* A 50% pulse is centred and both edges are corrected. */
    CHECK(pr_pulse(0, inc, 16384) == 0);
    CHECK(pr_pulse(0x80000000u, inc, 16384) == 0);
    a = pr_pulse(0x10000000u, inc, 16384);
    b = pr_pulse(0x90000000u, inc, 16384);
    CHECK(a > 30000);
    CHECK(b < -30000);
    CHECK(pr_sq(0, inc) == pr_pulse(0, inc, 16384));

    /* One-shot phase-reset residual starts at half the jump and decays to zero. */
    a = pr_blep_step_q15(0, inc * 2u, 12000);
    b = pr_blep_step_q15(inc, inc * 2u, 12000);
    c = pr_blep_step_q15(inc * 2u, inc * 2u, 12000);
    CHECK(a < 0 && a > -7000);
    CHECK(b < 0 && b > a);
    CHECK(c == 0);
    puts("BLEP: ramp/pulse edges and one-shot sync residual ok");
    return 0;
}
