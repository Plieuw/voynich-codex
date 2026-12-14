/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the drawings of the nineteen models of v0.1.4 (osc_models.c) and of the FOLD module, each after its
 * own folio; no numbers, every knob a place in the drawing (K1..K4: sys.lvl[0..3]). Main loop only (folio_ui.c).
 * Botanical and rosette folios retain their individual manuscript silhouettes; their depth is formed by the drawing,
 * not by a generic overlay. */

/* a leaf: from (x, y) at angle ang, L long, w its half width (of L, Q15), Q4 */
static uint16_t fu_leaf_wash_c;                  /* (0: the green wash; else this colour: blue petals) */
static void fu_leaf(int32_t x, int32_t y, uint32_t ang, int32_t L, int32_t w, uint16_t c)
{
    int32_t dx = fu_cos(ang, L), dy = fu_sin(ang, L), nx = -dy * w >> 15, ny = dx * w >> 15, u, f;
    int32_t ax = x, ay = y, bx = x, by = y;
    uint16_t wash = fu_leaf_wash_c ? fu_leaf_wash_c : fu_green_wash();
    for (f = -3; f <= 3; f++) {                  /* (the green wash: strokes along the leaf, inside its edges) */
        int32_t px = x, py = y;
        for (u = 1; u <= 6; u++) {
            int32_t sn = fu_sin((uint32_t)u * 0x15555555u, 32767) * f / 4;
            int32_t cx = x + dx * u / 6 + (int32_t)((int64_t)nx * sn >> 15), cy = y + dy * u / 6 + (int32_t)((int64_t)ny * sn >> 15);
            fu_line(px, py, cx, cy, wash);
            px = cx;
            py = cy;                             /* (each stroke from where the last ended: the wash joins up) */
        }
    }
    for (u = 1; u <= 6; u++) {
        int32_t s = fu_sin((uint32_t)u * 0x15555555u, 32767), cx = x + dx * u / 6, cy = y + dy * u / 6;
        int32_t ex = cx + (nx * s >> 15), ey = cy + (ny * s >> 15), fx = cx - (nx * s >> 15), fy = cy - (ny * s >> 15);
        fu_line(ax, ay, ex, ey, c);
        fu_line(bx, by, fx, fy, c);
        ax = ex; ay = ey; bx = fx; by = fy;
    }
}
static const voice_t *fu_loudest(void)           /* (the loudest voice, or none) */
{
    int32_t sum, loud;
    fu_voices(&sum, &loud);
    return loud >= 0 ? &voice[loud] : 0;
}
static int32_t fu_lvl(const voice_t *v) { return v ? v->env >> 16 : 0; }   /* (0..256) */
static void fu_ground(int32_t y)
{
    int32_t k;
    for (k = 0; k < 240; k += 12)
        fu_line(k << 4, (y << 4) + fu_sin((uint32_t)k * 0x05000000u, 24), (k + 12) << 4,
                (y << 4) + fu_sin((uint32_t)(k + 12) * 0x05000000u, 24), T_DIM);
}
static void fu_voice_dots(int32_t cx, int32_t cy, int32_t R, uint32_t t)   /* (the voices round a circle, Q4) */
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF) {
            uint32_t a = (uint32_t)voice[k].note * 0x0AAAAAAAu + t * 300000u;
            fu_dot((cx + fu_cos(a, R)) >> 4, (cy + fu_sin(a, R)) >> 4, 1 + (voice[k].env >> 16) * 3 / 256, T_ACCENT);
        }
}

/* PHYLLOTAXIS FOLD (f17v): the leaves round the stem, a whorl a fold stage; SYMMETRY the two sides, LEAF SPACING the
 * angle from leaf to leaf, CROSS-MOD makes each leaf stir the next */
static void mo_phyllo(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t n = 2 + sys.lvl[0] * 5 / 127, k, lv = fu_lvl(v);
    int32_t cx = 120 << 4, base = 214 << 4, crown = 34 << 4;
    uint32_t phase_a = t * 70000u;
    uint32_t phase_b = t * 230000u;
    uint32_t turn = phase_a + phase_b / 7u + t * (uint32_t)(70000 + sys.lvl[3] * 1800);
    /* f49v: a phyllotactic stem grows from a seed, with paired leaves following a
       golden-angle spiral. Each leaf is a separate living fold, not a radial fan. */
    fu_wash(120, 122, 18 + lv / 48, 76, fu_green_wash());
    for (k = 0; k < 7; k++) {
        int32_t y = 206 - k * 25, r = 5 + k * 5;
        fu_ellipse(cx + fu_sin(turn + (uint32_t)k * 0x24924924u, r << 4), y << 4,
                   (r + 3) << 4, (3 + k) << 4, 18, T_DIM);
    }
    fu_line(cx - 8, base, cx - 3, crown, T_THEME);
    fu_line(cx + 8, base, cx + 3, crown, T_THEME);
    for (k = 0; k < n * 2; k++) {
        uint32_t a = turn + (uint32_t)k * 0x9E3779B9u;
        int32_t y = 196 - k * 154 / (n * 2), side = (k & 1) ? -1 : 1;
        int32_t reach = 18 + sys.lvl[1] * 30 / 127 + lv / 32;
        int32_t sway = fu_sin(a * 3u + phase_b, 3 + sys.lvl[3] / 24);
        int32_t x0 = 120 + sway, x1 = x0 + side * reach;
        int32_t tipx = x1 + fu_cos(a, 8 << 4) / 16, tipy = y - 8 - sys.lvl[2] / 32;
        fu_line(x0 << 4, y << 4, x1 << 4, (y - 5) << 4, T_THEME);
        fu_line(x1 << 4, (y - 5) << 4, tipx << 4, tipy << 4, T_MID);
        fu_leaf(x1 << 4, (y - 5) << 4,
                (side > 0 ? 0xF0000000u : 0x90000000u) + (phase_b >> 2),
                (reach + 8) << 4, 22000 + sys.lvl[1] * 80, (k & 1) ? T_MID : T_ACCENT);
        fu_line(tipx << 4, tipy << 4, (x0 + side * 4) << 4, (y - 2) << 4, T_TINT);
    }
    fu_wash(120, 30, 7 + lv / 40, 10 + lv / 32, fu_green_wash());
    fu_ellipse(120 << 4, 30 << 4, (7 + lv / 40) << 4, (10 + lv / 32) << 4, 18, T_ACCENT);
    fu_voice_dots(120 << 4, 198 << 4, 16 << 4, t);
}

/* ROOT DISTORTION (f49r): a great tuber; its roots bend with CURVATURE, the upper and lower ones grow with
 * POS / NEG FOLD, ROOT MOD lets them writhe, SATURATION swells the tuber */
static void mo_rootd(uint32_t t)
{
    uint32_t phase_a = t * 70000u, phase_b = t * 230000u;
    int32_t k, cx = 120 << 4, cy = 104 << 4, sw = 22 + sys.lvl[3] / 6, lv = fu_lvl(fu_loudest());
    fu_wash(120, 104, sw + lv / 40, sw * 3 / 4, fu_green_wash());
    fu_ellipse(cx, cy, (sw + lv / 40) << 4, (sw * 3 / 4) << 4, 24, T_ACCENT);
    fu_ellipse(cx, cy, (sw - 6) << 4, (sw * 3 / 4 - 5) << 4, 20, T_THEME);
    for (k = 0; k < 11; k++) {
        int32_t up = k < 4, len = up ? 20 + sys.lvl[1] * 60 / 127 : 30 + (127 - sys.lvl[1]) * 70 / 127, s;
        uint32_t a = up ? 0xC0000000u + (uint32_t)(k - 1) * 0x0E000000u : 0x18000000u + (uint32_t)(k - 4) * 0x14000000u;
        int32_t px = cx + fu_cos(a, sw << 4), py = cy + fu_sin(a, (sw * 3 / 4) << 4);
        for (s = 1; s <= 8; s++) {
            int32_t taper = len * (9 - s) / 8;
            int32_t bend = sys.lvl[0] * s / 3 + fu_sin(phase_a + (uint32_t)k * 0x2C000000u + phase_b * (uint32_t)s / 8u + (uint32_t)s * 0x10000000u,
                                                       sys.lvl[2] / 3);
            uint32_t b = a + (uint32_t)(bend * (k & 1 ? 1 : -1)) * 11930464u;
            int32_t x = px + fu_cos(b, taper * 3), y = py + fu_sin(b, taper * 3);
            /* The roots narrow as they leave the tuber: a page-specific cone, not a screen overlay. */
            x = cx + (x - cx) * (256 - s * 17) / 256;
            fu_line(px, py, x, y, s < 3 ? T_THEME : T_MID);
            if (s == 4 && (k & 1u) == 0u)
                fu_glyph((x >> 4) - 2, (y >> 4), (uint32_t)(k * 3 + 2), T_DIM);
            px = x;
            py = y;
        }
    }
}

/* BLOOM MULTIPLIER (f9v): a flower seen from above, a ring of petals a stage, opening at each note (the bloom) as
 * far as BLOOM DEPTH, SPREAD the petals' width, BLOOM TIME how slowly they close */
static void mo_bloom(uint32_t t)
{
    /* f9v, as the herbal pages draw a plant: a bulbous root under the ground line, a crown of broad washed leaves at
     * its foot, a stem rising with two side shoots ending in buds, and at the top the flower: a cup (calyx) and a fan
     * of blue petals. STAGES the rows of petals in the fan, BLOOM DEPTH how far they open at each note, SPREAD their
     * width, BLOOM TIME how slowly they close again. Still, apart from a slow sway */
    const voice_t *v = fu_loudest();
    int32_t rows = 1 + sys.lvl[0] * 3 / 127, b = v ? v->bloom : 0, r, k, hx, hy = 78, gy = 196;
    int32_t open = 30 + (b >> 9) * sys.lvl[1] / 127 + fu_lvl(v) / 12;   /* (~30 .. ~110: how far open) */
    int32_t sway = fu_sin(t * 6000u, 4 << 4);
    hx = 120 + (sway >> 4);
    /* the root: a tuber below the ground line, rootlets from it */
    fu_wash(120, gy + 14, 14, 9, ux_mix(T_BG, T_THEME, 22));
    fu_ellipse(120 << 4, (gy + 14) << 4, 14 << 4, 9 << 4, 24, T_THEME);
    for (k = 0; k < 5; k++)
        fu_line((112 + k * 4) << 4, (gy + 21) << 4, (104 + k * 8) << 4, (gy + 36) << 4, T_MID);
    fu_ground(gy);
    /* the crown of leaves at the foot: broad, washed green */
    for (k = 0; k < 4; k++) {
        static const uint32_t ANG[4] = {0x9C000000u, 0xB6000000u, 0xCA000000u, 0xE4000000u};
        fu_leaf(120 << 4, (gy - 2) << 4, ANG[k], (44 - (k == 1 || k == 2 ? 8 : 0)) << 4, 12000, T_THEME);
    }
    /* the stem, curving with the sway; two side shoots with buds */
    {
        int32_t i, px = 120 << 4, py = (gy - 4) << 4;
        for (i = 1; i <= 12; i++) {
            int32_t y = gy - 4 - i * (gy - 4 - hy - 12) / 12, x = (120 << 4) + sway * i * i / 144;
            fu_line(px, py, x, y << 4, T_THEME);
            fu_line(px + 16, py, x + 16, y << 4, T_THEME);
            if (i == 5 || i == 8) {              /* a side shoot and its bud */
                int32_t side = i == 5 ? -1 : 1, bx = (x >> 4) + side * 22, by = y - 14;
                fu_line(x, y << 4, bx << 4, by << 4, T_THEME);
                fu_wash(bx, by - 3, 3, 5, fu_green_wash());
                fu_ellipse(bx << 4, (by - 3) << 4, 3 << 4, 5 << 4, 12, T_THEME);
                fu_leaf(x, y << 4, side > 0 ? 0xF0000000u : 0x90000000u, 16 << 4, 9000, T_THEME);
            }
            px = x;
            py = y << 4;
        }
    }
    /* the flower: a fan of blue petals rising out of the cup, the rows behind each other, open with the bloom */
    fu_leaf_wash_c = ux_mix(T_BG, FU_BLUE, 48);
    for (r = rows; r >= 1; r--) {
        int32_t np = 5 + r * 2, L = (18 + r * 12) * open / 70;
        for (k = 0; k < np; k++) {                /* (from left to right across the top half) */
            uint32_t a = 0x88000000u + (uint32_t)k * (0x70000000u / (uint32_t)(np - 1)) + (uint32_t)(r & 1) * 0x04000000u;
            fu_leaf(hx << 4, hy << 4, a, L << 4, 5000 + sys.lvl[2] * 70, r == 1 ? T_ACCENT : T_THEME);
        }
    }
    fu_leaf_wash_c = 0;
    {   /* the cup under the fan */
        int32_t i, px = (hx - 14) << 4, py = hy << 4;
        fu_wash(hx, hy + 3, 13, 7, fu_green_wash());
        for (i = 1; i <= 8; i++) {
            uint32_t a = (uint32_t)i * 0x10000000u;   /* (half a turn: the bowl) */
            int32_t x = (hx << 4) - fu_cos(a, 14 << 4), y = (hy << 4) + fu_sin(a, 10 << 4);
            fu_line(px, py, x, y, T_THEME);
            px = x;
            py = y;
        }
        fu_line((hx - 14) << 4, hy << 4, (hx + 14) << 4, hy << 4, T_THEME);
    }
    fu_voice_dots(hx << 4, (hy + 4) << 4, 6 << 4, t);
}

/* CHEBYSHEV BLOOM (f53r): eight pairs of leaves up the stem, each a polynomial's weight as the synth makes it
 * (HARMONICS falling off, ODD / EVEN the even ones); FOLD serrates their edges, BLOOM the flower at the top */
static void mo_cheby(uint32_t t)
{
    /* f53r: eight pairs of leaves up the stem, each a polynomial's weight as the synth makes it (HARMONICS falling
     * off, ODD / EVEN the even ones); FOLD widens and points them, BLOOM the flower at the top. They sway slowly */
    const voice_t *v = fu_loudest();
    int32_t w = 32767, tilt = 9000 + sys.lvl[0] * 180, n, by = 216, fold = sys.lvl[2], k;
    uint32_t sway = t * 9000u;
    fu_ground(by);
    fu_line(120 << 4, by << 4, 120 << 4, 44 << 4, T_THEME);
    fu_line(121 << 4, by << 4, 121 << 4, 44 << 4, T_THEME);
    for (n = 0; n < 8; n++) {
        int32_t a = (n & 1) ? w * sys.lvl[1] / 127 : w, L = 12 + (a * 50 >> 15), y = by - 18 - n * 20, side;
        w = w * tilt >> 15;
        for (side = 0; side < 2; side++) {
            uint32_t ang = (side ? 0x98000000u : 0xE8000000u) +
                           (uint32_t)fu_sin(sway + (uint32_t)n * 0x20000000u, 4) * 11930464u;   /* (a few degrees) */
            fu_leaf(120 << 4, y << 4, ang, L << 4, 6000 + fold * 60, n & 1 ? T_MID : T_THEME);
        }
    }
    {
        int32_t b = v ? v->bloom : 0, R = 6 + (b >> 12) * sys.lvl[3] / 127 + fu_lvl(v) / 64;
        for (k = 0; k < 8; k++)
            fu_leaf(120 << 4, 40 << 4, (uint32_t)k * 0x20000000u + sway / 2u, (R + 4) << 4, 9000, T_ACCENT);
    }
}

/* ROOT CHAOS (f49v): two roots twisting round each other as the two oscillators drive each other; COUPLING draws
 * them together, RATIO their twist, FEEDBACK makes them knot, TAME smooths them */
static void mo_rchaos(uint32_t t)
{
    uint32_t phase_a = t * 170000u, phase_b = t * 290000u;
    int32_t i, k, ratio = 1 + sys.lvl[1] / 32, coupling = sys.lvl[0];
    int32_t feedback = sys.lvl[2], tame = sys.lvl[3], px[2] = {0,0}, py[2] = {0,0};
    /* f49r: two root systems grow down from a shared crown. Their coupling is
       the woven bridge; feedback sends smaller roots back toward the source. */
    fu_wash(120, 48, 24 + feedback / 10, 14, fu_green_wash());
    fu_ellipse(120 << 4, 48 << 4, (24 + feedback / 10) << 4, 14 << 4, 28, T_THEME);
    for (i = 0; i <= 56; i++) {
        uint32_t ph = (uint32_t)i * 0x04924924u + phase_a + phase_b / 5u;
        int32_t y = 64 + i * 160 / 56, span = 8 + i * 70 / 56;
        for (k = 0; k < 2; k++) {
            int32_t side = k ? 1 : -1;
            int32_t wave = fu_sin(ph * (uint32_t)(k ? ratio : 1) + (uint32_t)k * 0x40000000u + (k ? phase_b : phase_a),
                                  3 + coupling / 12);
            int32_t twist = fu_sin(ph * 5u + (uint32_t)k * 0x80000000u + (k ? phase_a : phase_b),
                                   (127 - tame) * 18 / 127);   /* (bounded: it stays on its page) */
            int32_t x = 120 + side * span + wave + twist;
            if (i) fu_line(px[k], py[k], x << 4, y << 4, k ? T_ACCENT : T_THEME);
            px[k] = x << 4; py[k] = y << 4;
            if (i > 4 && i < 53 && i % 7 == (uint32_t)k) {
                int32_t bx = x + side * (8 + feedback / 12);
                int32_t by = y + 7 + (int32_t)(fu_sin(ph * 3u, 4));
                fu_line(x << 4, y << 4, bx << 4, by << 4, T_TINT);
                fu_dot(bx, by, 1 + (feedback > 90), T_MID);
                if (feedback > 72)
                    fu_line(bx << 4, by << 4, (120 + side * (span / 2)) << 4, (y + 15) << 4, T_DIM);
            }
        }
        if (coupling > 24 && i % 4 == 0) {
            int32_t mid = fu_sin(ph * 2u, coupling / 8);
            fu_line(px[0], py[0], 120 << 4, (y + mid) << 4, T_TINT);
            fu_line(120 << 4, (y + mid) << 4, px[1], py[1], T_TINT);
        }
    }
    /* The lower roots meet in a quiet shared reservoir. */
    fu_ellipse(120 << 4, 218 << 4, (12 + feedback / 8) << 4, 7 << 4, 22, T_MID);
    fu_voice_dots(120 << 4, 218 << 4, 12 << 4, t);
}

/* ASTRA DUAL PHASE (f68r): two orbits, a star on each turning at RATIO to the other; their line the phase crossing.
 * PHASE DISTORTION bends the orbits by their difference, SYNC ticks the outer one, CROSS-PM spins rays off them */
static void mo_dual(uint32_t t)
{
    int32_t k, ppx = 0, ppy = 0, pd = sys.lvl[1] / 8;
    uint32_t a = t * 700000u;
    uint32_t b = t * (uint32_t)(700000u + sys.lvl[0] * 5000u), i;
    for (k = 0; k < 2; k++) {
        ppx = ppy = 0;                         /* each orbit starts independently; never bridge their endpoints */
        for (i = 0; i <= 64u; i++) {
            uint32_t th = i * 0x04000000u;
            int32_t r = ((k ? 80 : 48) << 4) + fu_sin(th * 2u + (b - a) + a / 7u, pd << 4);
            int32_t x = 120 * 16 + fu_cos(th, r), y = 120 * 16 + (fu_sin(th, r) * (k ? 11 : 13) / 16);
            if (i)
                fu_line(ppx, ppy, x, y, k ? T_THEME : T_MID);
            ppx = x;
            ppy = y;
        }
    }
    if (sys.lvl[2])
        for (i = 0; i < 1u + (uint32_t)sys.lvl[2] / 8u; i++) {
            uint32_t th = i * (0xFFFFFFFFu / (1u + (uint32_t)sys.lvl[2] / 8u));
            fu_line(120 * 16 + fu_cos(th, 84 << 4), 120 * 16 + fu_sin(th, 84 << 4), 120 * 16 + fu_cos(th, 90 << 4),
                    120 * 16 + fu_sin(th, 90 << 4), T_TINT);
        }
    {
        int32_t ax = 120 * 16 + fu_cos(a, 48 << 4), ay = 120 * 16 + fu_sin(a, 48 << 4) * 13 / 16;
        int32_t bx = 120 * 16 + fu_cos(b, 80 << 4), byy = 120 * 16 + fu_sin(b, 80 << 4) * 11 / 16;
        fu_line(ax, ay, bx, byy, T_ACCENT);
        for (k = 0; k < sys.lvl[3] / 20; k++) {
            uint32_t r = (uint32_t)k * 0x2AAAAAAAu + t * 900000u;
            fu_line(ax, ay, ax + fu_cos(r, 10 << 4), ay + fu_sin(r, 10 << 4), T_MID);
            fu_line(bx, byy, bx + fu_cos(r, 10 << 4), byy + fu_sin(r, 10 << 4), T_MID);
        }
        fu_dot(ax >> 4, ay >> 4, 3, T_ACCENT);
        fu_dot(bx >> 4, byy >> 4, 3, T_ACCENT);
    }
    fu_ellipse(120 << 4, 120 << 4, 8 << 4, 8 << 4, 14, T_ACCENT);
    
    fu_voice_dots(120 << 4, 120 << 4, 104 << 4, t);
}

/* ORBITAL FM (f69r): a sun, a planet on its orbit, a moon round the planet: the moon's loops the RATIO, its distance
 * the INDEX, DRIFT turns the loops, FEEDBACK roughens the path */
static void mo_orbfm(uint32_t t)
{
    uint32_t phase_a = t * 500000u, phase_b = t * 310000u;
    int32_t i, ppx = 0, ppy = 0, idx = 6 + sys.lvl[1] * 30 / 127, ratio = 2 + sys.lvl[0] * 10 / 127;
    uint32_t drift = phase_b + phase_a * (uint32_t)(sys.lvl[2] + 1) / 16u;
    for (i = 0; i <= 160; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 160u);
        int32_t r = (62 << 4) + fu_sin(th * 13u, sys.lvl[3] / 8 << 4);
        int32_t x = 120 * 16 + fu_cos(th, r) + fu_cos(th * (uint32_t)ratio + drift, idx << 4);
        int32_t y = 120 * 16 + (fu_sin(th, r) + fu_sin(th * (uint32_t)ratio + drift, idx << 4)) * 3 / 4;
        if (i)
            fu_line(ppx, ppy, x, y, T_THEME);
        ppx = x;
        ppy = y;
    }
    {
        uint32_t p = phase_a;
        int32_t x = 120 * 16 + fu_cos(p, 62 << 4), y = 120 * 16 + fu_sin(p, 62 << 4);
        fu_ellipse(x, y, idx << 4, idx << 4, 20, T_TINT);
        fu_dot(x >> 4, y >> 4, 4, T_MID);
        fu_dot((x + fu_cos(p * (uint32_t)ratio + drift, idx << 4)) >> 4, (y + fu_sin(p * (uint32_t)ratio + drift, idx << 4)) >> 4,
               2, T_ACCENT);
    }
    fu_ellipse(120 << 4, 120 << 4, 14 << 4, 14 << 4, 20, T_ACCENT);
    for (i = 0; i < 12; i++)
        fu_line(120 * 16 + fu_cos((uint32_t)i * 0x15555555u, 17 << 4), 120 * 16 + fu_sin((uint32_t)i * 0x15555555u, 17 << 4),
                120 * 16 + fu_cos((uint32_t)i * 0x15555555u, 23 << 4), 120 * 16 + fu_sin((uint32_t)i * 0x15555555u, 23 << 4),
                T_ACCENT);
    
    fu_voice_dots(120 << 4, 120 << 4, 100 << 4, t);
}

/* ZODIAC RINGMOD (f71r): the wheel of twelve, its eight figures the ratios stepped through (the one sounding lit,
 * as the synth counts); SCALE moves them off the even ring, RING .. AM the centre, SIDEBAND a needle up or down */
static void mo_zodiac(uint32_t t)
{
    const voice_t *v = fu_loudest();
    uint32_t phase_a = t * 120000u, phase_b = t * 280000u;
    uint32_t steps8 = RHYTHM_STEPS[(uint32_t)sys.lvl[2] * 6u / 128u], pos, i;
    pos = sys.lvl[2] ? beat_count * steps8 + (uint32_t)(((uint64_t)synth_beat * steps8) >> 32) : 0u;
    pos = (pos + (v ? v->note % 8u : 0u)) & 7u;
    /* f71r: twelve uneven stations around a turning central seal, not a modern clock face. */
    fu_ellipse(120 << 4, 120 << 4, 105 << 4, 96 << 4, 72, T_THEME);
    fu_ellipse(120 << 4, 120 << 4, 96 << 4, 88 << 4, 72, T_TINT);
    for (i = 0; i < 12u; i++) {
        uint32_t th = i * 0x15555555u + 0xC0000000u + phase_a / 12u + phase_b / 23u;
        int32_t drift = (int32_t)(fu_hash(i * 97u) % 17u) - 8;
        int32_t r = 76 + drift + (int32_t)sys.lvl[0] * ((int32_t)(i % 3u) - 1) / 10;
        int32_t x = 120 * 16 + fu_cos(th, r << 4);
        int32_t y = 120 * 16 + fu_sin(th, (r * 3 / 4) << 4);
        uint16_t c = i == (pos * 12u / 8u) && v ? T_ACCENT : T_THEME;
        int32_t sz = 5 + (int32_t)(fu_hash(i * 31u) % 3u);
        fu_ellipse(x, y, (sz + 2) << 4, (sz + 2) << 4, 16, c);
        fu_ellipse(x, y, sz << 4, (sz * 2 / 3 + 1) << 4, 12, T_MID);
        fu_line(x, y + (sz << 4), x + fu_cos(th + 0x40000000u, 5 << 4), y + (sz + 8) * 16, c);
        fu_line(x, y + (sz * 2) * 16, x - fu_cos(th, 6 << 4), y + (sz * 2 + 5) * 16, c);
        fu_leaf(x, y - (sz + 3) * 16, th + 0x40000000u, (10 + sys.lvl[1] / 18) << 4, 1800, T_TINT);
        /* radial spokes bend slightly with the ring-mod depth */
        fu_line(120 * 16 + fu_cos(th, 58 << 4), 120 * 16 + fu_sin(th, 46 << 4),
                x - fu_cos(th, (sz + 3) << 4), y - fu_sin(th, (sz + 3) << 4), T_DIM);
    }
    {
        int32_t R = 9 + sys.lvl[1] / 7, depth = 4 + sys.lvl[2] / 10;
        uint32_t nd = 0x80000000u + (uint32_t)sys.lvl[3] * (0x80000000u / 127u) + 0x40000000u + phase_b + phase_a / 5u;
        int32_t px = 0, py = 0;
        for (i = 0; i <= 48u; i++) {
            uint32_t th = i * 0x05555555u;
            int32_t rr = R + fu_sin(th * 3u + t * 280000u, depth);
            int32_t x = 120 * 16 + fu_cos(th + nd, rr << 4);
            int32_t y = 120 * 16 + fu_sin(th, (rr * 3 / 4) << 4);
            if (i) fu_line(px, py, x, y, T_ACCENT);
            px = x; py = y;
        }
        fu_ellipse(120 << 4, 120 << 4, (R + 5) << 4, (R + 2) << 4, 28, T_MID);
        fu_dot((120 * 16 + fu_cos(nd, 34 << 4)) >> 4, (120 * 16 + fu_sin(nd, 26 << 4)) >> 4, 2, T_ACCENT);
    }
    (void)t;
}

static void mo_vector(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t row, i, g = 2 + sys.lvl[1] / 24, ratio = 1 + sys.lvl[0] / 32;
    uint32_t phase_a = t * 50000u;
    uint32_t phase_b = t * 310000u;
    for (row = 0; row < 11; row++) {
        int32_t ppx = 0, ppy = 0, y0 = 30 + row * 18;
        int32_t span = 34 + row * 17;
        uint32_t row_a = phase_a + (uint32_t)row * 0x071C71C7u;
        uint32_t row_b = phase_b + (uint32_t)row * 0x13579BDFu;
        for (i = 0; i <= 40; i++) {
            uint32_t branch = (uint32_t)i * 0x03000000u;
            int32_t x = 120 - span + i * (2 * span) / 40;
            int32_t carrier = fu_sin(row_a + branch * (uint32_t)g + t * (uint32_t)(50000 + sys.lvl[3] * 6000), 32767);
            int32_t cross = fu_sin(row_b + branch * (uint32_t)ratio + row_a, 32767);
            int32_t bend = (carrier * cross) >> 15;
            int32_t y = y0 * 16 + fu_sin(branch * (uint32_t)g + (uint32_t)(bend + 32768) * 32768u, 7 << 4);
            if (i)
                fu_line(ppx, ppy, x << 4, y, row & 1 ? T_MID : T_THEME);
            ppx = x << 4;
            ppy = y;
        }
    }
    {
        uint32_t p = phase_a + t * 600000u;
        uint32_t q = phase_b + p * (uint32_t)ratio;
        int32_t w = 30 + sys.lvl[2] * 70 / 127;
        int32_t x = 120 * 16 + fu_sin(p + (q >> 2), w << 4);
        int32_t y = 120 * 16 + fu_sin(q + phase_b, w << 4);
        fu_ellipse(x, y, 7 << 4, 7 << 4, 14, T_ACCENT);
        fu_dot(x >> 4, y >> 4, 2 + fu_lvl(v) / 80, T_ACCENT);
    }
}

/* ROSETTA HARMONIC FOLD (the middle rosette): sixteen petals, the partials, their length each one's amplitude folded
 * (FOLD), turned by its PHASE OFFSET, SYMMETRY the even ones; REFOLD the rim folding round them */
static void mo_hfold(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t n, k3 = sys.lvl[2], i, ppx = 0, ppy = 0, lv = fu_lvl(v);
    int32_t g = 256 + sys.lvl[0] * 24;
    uint32_t phase_a = t * 30000u;
    uint32_t phase_b = t * 210000u;
    for (n = 0; n < 16; n++) {
        int32_t a = 32767 / (n + 1) * ((n & 1) ? k3 : 127 - k3 / 2) / 127, f = pf_sine(a, g);
        int32_t L = 18 + ((f < 0 ? -f : f) * 58 >> 15);
        uint32_t branch = (uint32_t)n * 0x10000000u;
        uint32_t th = branch + phase_a + phase_b * (uint32_t)(n + 1) / 16u +
                      (uint32_t)(n * n) * (uint32_t)sys.lvl[1] * 8388607u;
        int32_t depth = 23000 + fu_sin(th + phase_b, 9000), petal = L * depth / 32767;
        fu_leaf(120 << 4, 120 << 4, th, petal << 4, 3800, f < 0 ? T_MID : T_THEME);
    }
    for (i = 0; i <= 96; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 96u);
        uint32_t fold_phase = th * 16u + phase_a + (phase_b >> 2);
        int32_t cross = fu_sin(fold_phase, 20000);
        int32_t r = (90 << 4) + (pf_sine(cross, 256 + sys.lvl[3] * 16) * (6 + lv / 32) >> 11);
        int32_t x = 120 * 16 + fu_cos(th + phase_a, r), y = 120 * 16 + fu_sin(th + phase_a, r);
        if (i)
            fu_line(ppx, ppy, x, y, T_ACCENT);
        ppx = x;
        ppy = y;
    }
    fu_ellipse(120 << 4, 120 << 4, 10 << 4, 10 << 4, 16, T_ACCENT);
    for (i = 0; i < 8; i++) {
        uint32_t th = (uint32_t)i * 0x20000000u + 0x10000000u + phase_a + (phase_b >> 1);
        int32_t x = 120 + fu_cos(th, 98 << 4) / 16, y = 120 + fu_sin(th, 98 << 4) / 16;
        fu_line(x << 4, y << 4, (x + fu_cos(th + phase_b, 5 << 4) / 16) << 4,
                (y + fu_sin(th + phase_b, 5 << 4) / 16) << 4, T_TINT);
    }
}

/* ROSETTA CROSS-MOD: a ring of eight manuscript medallions. Each sounding medallion sends a directed
 * thread to the selected neighbour; the offset is the same voice-ring SPREAD used by the DSP. */
static void mo_xmod(uint32_t t)
{
    int32_t k, i, offset = 1 + sys.lvl[2] * (NVOICE - 1) / 127;
    int32_t X[NVOICE], Y[NVOICE];
    for (k = 0; k < (int32_t)NVOICE; k++) {
        uint32_t th = (uint32_t)k * (0xFFFFFFFFu / NVOICE) +
                      (voice[k].stage != ST_OFF ? voice[k].pa : t * 42000u);
        X[k] = 120 * 16 + fu_cos(th, 72 << 4);
        Y[k] = 120 * 16 + fu_sin(th, 72 << 4) * 3 / 4;
    }

    /* The outer ring is the manuscript's binding: quiet links show the possible paths. */
    for (k = 0; k < (int32_t)NVOICE; k++) {
        int32_t next = (k + 1) % (int32_t)NVOICE;
        fu_line(X[k], Y[k], X[next], Y[next], T_TINT);
    }

    /* SPREAD chooses the neighbour; the moving bead follows the source's live B phase. */
    for (k = 0; k < (int32_t)NVOICE; k++) {
        int32_t peer = (k + offset) % (int32_t)NVOICE;
        int32_t on = voice[k].stage != ST_OFF;
        if (on) {
            uint32_t phase = voice[k].pb + t * (uint32_t)(180000u + sys.lvl[0] * 9000u);
            int32_t x = X[k] + (X[peer] - X[k]) * 3 / 4;
            int32_t y = Y[k] + (Y[peer] - Y[k]) * 3 / 4;
            int32_t travel = (int32_t)(phase >> 24 & 255u);
            fu_line(X[k], Y[k], X[peer], Y[peer], sys.lvl[0] > 8 ? T_ACCENT : T_MID);
            fu_dot((X[k] + ((X[peer] - X[k]) * travel / 255)) >> 4,
                   (Y[k] + ((Y[peer] - Y[k]) * travel / 255)) >> 4,
                   2, T_ACCENT);
            fu_dot(x >> 4, y >> 4, 1, T_TINT);
        }
    }

    /* Each active voice keeps its own feedback orbit: A sets its rotation, B bends its return. */
    for (k = 0; k < (int32_t)NVOICE; k++) {
        int32_t on = voice[k].stage != ST_OFF, ppx = X[k], ppy = Y[k];
        fu_ellipse(X[k], Y[k], 18 << 4, 18 << 4, 20, on ? T_THEME : T_DIM);
        fu_ellipse(X[k], Y[k], (4 + sys.lvl[3] / 12) << 4, (4 + sys.lvl[3] / 12) << 4,
                   12, on ? T_MID : T_DIM);
        if (on)
            for (i = 1; i <= 12; i++) {
                uint32_t th = voice[k].pa + (uint32_t)i * (uint32_t)(sys.lvl[1] + 20) * 0x00C00000u +
                              voice[k].pb * (uint32_t)(sys.lvl[1] + 1) / 128u;
                int32_t r = i * 12;
                int32_t x = X[k] + fu_cos(th, r), y = Y[k] + fu_sin(th + voice[k].pb, r);
                fu_line(ppx, ppy, x, y, T_ACCENT);
                ppx = x;
                ppy = y;
            }
    }

    /* The centre is the shared phase well; FEEDBACK opens its aperture and TONE its rim. */
    fu_ellipse(120 << 4, 120 << 4, (12 + sys.lvl[3] / 8 + sys.lvl[1] / 24) << 4,
               (12 + sys.lvl[3] / 8) << 4, 24, T_ACCENT);
    fu_ellipse(120 << 4, 120 << 4, (5 + sys.lvl[1] / 28) << 4, (5 + sys.lvl[1] / 28) << 4, 16, T_MID);
}

/* MODAL ARCHITECTURE (the towers): eight towers, their heights the modes as the synth sets them (STRUCTURE: harmonic,
 * bar, bell), rings round their tops ringing with the modes; COUPLING bridges, DECAY their glow, EXCITATION the
 * ground they are struck from */
static void mo_modal(uint32_t t)
{
    const voice_t *v = fu_loudest();
    uint32_t phase_a = t * 150000u, phase_b = t * 260000u;
    int32_t st = sys.lvl[0] * 2, from = st < 128 ? 0 : 1, f = st < 128 ? st * 2 : (st - 128) * 2, n, by = 210;
    int32_t tx[8], ty[8];
    for (n = 0; n < 8; n++) {
        int32_t r = MODAL_R[from][n] + ((MODAL_R[from + 1][n] - MODAL_R[from][n]) * f >> 8);   /* x 256 */
        int32_t h = 20 + r * 150 / 8159 + (r < 2048 ? r / 40 : 0);
        int32_t x = 120 + (22 + n * 28 - 120) * (by - h / 3) / by, e = 0;
        if (v) {
            e = (v->ms[2 * n] >> 14) + (fu_sin(phase_a + (uint32_t)n * 0x20000000u + phase_b, 3) >> 1);
            e = clamp(e < 0 ? -e : e, 0, 12);
        }
        tx[n] = x;
        ty[n] = by - h;
        fu_line((x - 6) << 4, by << 4, (x - 5) << 4, ty[n] << 4, T_THEME);
        fu_line((x + 6) << 4, by << 4, (x + 5) << 4, ty[n] << 4, T_THEME);
        fu_line((x - 7) << 4, ty[n] << 4, (x + 7) << 4, ty[n] << 4, T_THEME);
        fu_ellipse(x << 4, (ty[n] - 6) << 4, (7 + e) << 4, (3 + e / 3) << 4, 14, e > 2 ? T_ACCENT : T_MID);
        if (sys.lvl[2] > 40)
            fu_line(x << 4, (ty[n] + 6) << 4, x << 4, (by - 4) << 4, sys.lvl[2] > 90 ? T_MID : T_TINT);
    }
    for (n = 0; n + 1 < 8 && sys.lvl[1] > 10; n++) {
        int32_t y = (ty[n] > ty[n + 1] ? ty[n] : ty[n + 1]) + 12;
        fu_line((tx[n] + 6) << 4, y << 4, (tx[n + 1] - 6) << 4, y << 4, sys.lvl[1] > 70 ? T_THEME : T_TINT);
    }
    if (sys.lvl[1] > 96) {                       /* the delayed return: mode 8 flows back to mode 1 */
        int32_t px = 0, py = 0, energy = 0, phase;
        if (v) {
            energy = v->modal_return;
            energy = clamp(energy < 0 ? -energy : energy, 0, 1 << 20) >> 16;
            energy = clamp(energy, 0, 8);
        }
        for (n = 0; n <= 8; n++) {
            int32_t x = (22 + n * 28) << 4;
            int32_t y = (24 << 4) + fu_sin((uint32_t)n * 0x20000000u + phase_a + phase_b / 5u, 8 << 4);
            if (n)
                fu_line(px, py, x, y, T_ACCENT);
            px = x;
            py = y;
        }
        phase = (int32_t)((t >> 7) & 7u);   /* (calm: a step every ~0.1 s, not every frame) */
        px = (22 + phase * 28) << 4;
        py = (24 << 4) + fu_sin((uint32_t)phase * 0x20000000u + t * 1500000u, 8 << 4);
        if (energy)
            fu_ellipse(px, py, (2 + energy) << 4, (2 + energy) << 4, 14, T_ACCENT);
        else
            fu_ellipse(px, py, 2 << 4, 2 << 4, 10, T_MID);
    }
    
    for (n = 0; n < 240; n += 6)                 /* the ground: struck harder, jagged */
        fu_line(n << 4, (by << 4) + fu_sin((uint32_t)n * 0x09000000u + t * 3000u, sys.lvl[3] / 8 << 4), (n + 6) << 4,
                (by << 4) + fu_sin((uint32_t)(n + 6) * 0x09000000u + t * 3000u, sys.lvl[3] / 8 << 4), T_MID);
}

/* FRACTAL PHASE (f86v): circles in circles, DEPTH the levels, SCALE the step between them, AMOUNT how far each
 * pushes its children out of round, EVOLVE their slow turning */
static void fu_bent_ring(int32_t cx, int32_t cy, int32_t r, uint32_t lobes, int32_t amt, uint32_t ph, uint32_t n,
                         uint16_t c)
{   /* a closed ring (Q4), bent by AMOUNT into lobes: phase distortion drawn; the last point meets the first */
    uint32_t i, step = 0xFFFFFFFFu / n;
    int32_t sx = 0, sy = 0, px = 0, py = 0;
    for (i = 0; i < n; i++) {
        uint32_t th = i * step;
        int32_t rr = r + (int32_t)((int64_t)r * amt * sine_at(th * lobes + ph) >> 24);
        int32_t x = cx + fu_cos(th, rr), y = cy + fu_sin(th, rr);
        if (i)
            fu_line(px, py, x, y, c);
        else {
            sx = x;
            sy = y;
        }
        px = x;
        py = y;
    }
    fu_line(px, py, sx, sy, c);
}
static void fu_fractal(int32_t cx, int32_t cy, int32_t r, int32_t lvl, uint32_t ph, int32_t f8)
{
    int32_t k, amt = sys.lvl[1];                 /* (AMOUNT: up to 1/4 of the radius in and out) */
    uint32_t lobes = 3u + (uint32_t)lvl;
    fu_bent_ring(cx, cy, r, lobes, amt, ph, r > 600 ? 48u : 24u, lvl ? T_THEME : T_MID);
    if (lvl <= 0 || r < 80)
        return;
    for (k = 0; k < 6; k++) {                    /* six children, strictly inside their parent */
        int32_t rr = r * f8 >> 8, d = r * (512 - amt) / 512 - rr * (512 + amt) / 512;   /* (inside, bends and all) */
        uint32_t a = (uint32_t)k * 0x2AAAAAAAu + ph / 3u;
        fu_fractal(cx + fu_cos(a, d), cy + fu_sin(a, d), rr, lvl - 1, 0u - ph * 2u + (uint32_t)k * 0x15555555u, f8);
    }
}
static void mo_fractal(uint32_t t)
{
    /* f86v: rings within rings, each bent by the one above it, turning slowly the other way. DEPTH the levels,
     * AMOUNT the bend, EVOLVE the turning, SCALE the step from ring to ring (2, golden, 3) */
    int32_t depth = sys.lvl[0] * 2 / 127, f8 = sys.lvl[3] < 43 ? 76 : sys.lvl[3] < 86 ? 66 : 56;
    uint32_t ph = t * (uint32_t)(2000 + sys.lvl[2] * 90);
    fu_fractal(120 << 4, 120 << 4, 92 << 4, depth + 1, ph, f8);
    fu_voice_dots(120 << 4, 120 << 4, 100 << 4, t);
}

/* HYDROPHONE (f76v): a pool, its water: PRESSURE the bubbles rising, RESONANCE the rings on the surface, FLUID how it
 * moves, COUPLING the tube to a second pool; the figures in it the voices */
static void mo_hydro(uint32_t t)
{
    uint32_t phase_a = t * 80000u, phase_b = t * 240000u;
    int32_t i, k, R = 28 + sys.lvl[1] / 7, ppx = 0, ppy = 0;
    /* f18: a deep spring and its smaller satellite basin, joined by a living neck. */
    fu_wash(91, 137, 74, 42, fu_water_wash());
    fu_wash(202, 72, 28, 17, fu_water_wash());
    fu_ellipse(91 << 4, 137 << 4, 74 << 4, 42 << 4, 48, T_THEME);
    fu_ellipse(202 << 4, 72 << 4, 28 << 4, 17 << 4, 24, T_THEME);
    for (i = 0; i <= 20; i++) {
        int32_t x = 145 + i * 2, y = 111 - i * 2;
        int32_t swell = fu_sin((uint32_t)i * 0x0CCCCCCCu + phase_a + phase_b / 9u, 3 + sys.lvl[2] / 20);
        int32_t half = 2 + (20 - i) * (2 + sys.lvl[3] / 30) / 20;
        int32_t cy = (y + swell) << 4;
        if (i) {
            fu_line(ppx, ppy, (x << 4), cy - (half << 4), T_MID);
            fu_line((ppx), ppy + (half << 4), x << 4, cy + (half << 4), T_MID);
        }
        ppx = x << 4; ppy = cy - (half << 4);
    }
    for (i = 0; i <= 48; i++) {
        int32_t x = 24 + i * 134 / 48, edge = i < 24 ? i : 48 - i;
        int32_t y = 125 * 16 + fu_sin((uint32_t)i * 0x08888888u + phase_b + phase_a / 7u, (2 + edge / 8 + sys.lvl[2] / 36) << 4);
        if (i) fu_line(ppx, ppy, x << 4, y, T_ACCENT);
        ppx = x << 4; ppy = y;
    }
    for (k = 1; k <= 1 + sys.lvl[1] / 30; k++)
        fu_ellipse(91 << 4, 137 << 4, (R * k / 3) << 4, (R * k / 5) << 4, 28, T_TINT);
    /* Spring bubbles rise in an offset helix; active voices seed the water. */
    for (k = 0; k < 5 + sys.lvl[0] / 9; k++) {
        uint32_t h = fu_hash((uint32_t)k * 131u);
        int32_t x = 54 + (int32_t)(h % 78u) + fu_sin(t * 240000u + h, 5);
        int32_t y = 176 - (int32_t)((t / (8u + h % 8u) + h) % 70u);
        fu_ellipse(x << 4, y << 4, (1 + (k & 1)) << 4, (2 + (k & 1)) << 4, 10, T_MID);
    }
    for (k = 0; k < (int32_t)NVOICE; k++) if (voice[k].stage != ST_OFF) {
        uint32_t a = (voice[k].stage != ST_OFF ? voice[k].pa : phase_a) + phase_b / 4u + (uint32_t)k * 0x28000000u;
        int32_t x = 91 + fu_cos(a, 34), y = 137 + fu_sin(a, 17);
        fu_dot(x, y, 2 + (voice[k].env >> 22), T_ACCENT);
    }
}
static void mo_tube(uint32_t t)
{
    uint32_t phase_a = t * 70000u, phase_b = t * 210000u;
    int32_t k, i, joins = sys.lvl[1] / 22;
    /* f19: three independent winding vessels, braided but never collapsed into a single mesh. */
    fu_wash(27, 120, 23, 33 + sys.lvl[3] / 12, fu_water_wash());
    fu_wash(213, 120, 23, 33, fu_water_wash());
    fu_ellipse(27 << 4, 120 << 4, 23 << 4, (33 + sys.lvl[3] / 12) << 4, 28, T_ACCENT);
    fu_ellipse(213 << 4, 120 << 4, 23 << 4, 33 << 4, 28, T_THEME);
    for (k = 0; k < 3; k++) {
        int32_t wind = 2 + k * 2 + sys.lvl[0] * (k + 1) / 48;
        int32_t px[2] = {52 << 4,52 << 4}, py[2] = {(94 + k * 25) << 4,(108 + k * 25) << 4};
        for (i = 1; i <= 48; i++) {
            int32_t u = i * 138 / 48;
            int32_t x = (52 + u) << 4;
            int32_t centre = ((101 + k * 25) << 4) + fu_sin((uint32_t)i * (uint32_t)wind * 0x05555555u + phase_a + phase_b / (uint32_t)(k + 2), (8 + k * 3) << 4);
            int32_t half = 3 + (sys.lvl[3] * i * (48 - i) / (127 * 24)) + 2 * k;
            int32_t y0 = centre - (half << 4), y1 = centre + (half << 4);
            fu_line(px[0], py[0], x, y0, k == 1 ? T_MID : T_THEME);
            fu_line(px[1], py[1], x, y1, k == 1 ? T_MID : T_THEME);
            px[0] = x; py[0] = y0; px[1] = x; py[1] = y1;
        }
        {
            uint32_t p = phase_b + phase_a * (uint32_t)(k + 1) / 3u;
            int32_t u = 24 + fu_sin(p, 24 * (64 + sys.lvl[2] / 2) / 128);
            int32_t x = (52 + u * 138 / 48) << 4;
            int32_t y = ((101 + k * 25) << 4) + fu_sin((uint32_t)u * (uint32_t)wind * 0x05555555u + t * 70000u, (8 + k * 3) << 4);
            fu_dot(x >> 4, y >> 4, 2, T_ACCENT);
        }
    }
    for (i = 1; i <= joins; i++) {
        int32_t x = 52 + i * 138 / (joins + 1);
        int32_t bend = fu_sin(t * 350000u + (uint32_t)i * 0x30000000u, 8);
        fu_line(x << 4, (96 + bend) << 4, (x + 5) << 4, (144 - bend) << 4, T_TINT);
        fu_dot(x + 2, 120, 1, T_ACCENT);
    }
    fu_voice_dots(27 << 4, 120 << 4, 13 << 4, t);
    fu_voice_dots(213 << 4, 120 << 4, 13 << 4, t + 0x80000000u);
}
static void mo_mpulse(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t i, ppx = 0, ppy = 0, ring = v && v->ms[6] > 0;
    uint32_t pc = v ? v->pc : t * 400000u;
    uint32_t phase_a = t * 190000u, phase_b = t * 330000u;
    /* f20: two unequal orbital chambers, pinched at a shared pulse well. */
    for (i = 0; i <= 112; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 112u) + phase_a + phase_b / 4u;
        int32_t sn = fu_sin(th, 1 << 4);
        int32_t x = 120 * 16 + fu_sin(th, 90 << 4);
        int32_t y = 120 * 16 + fu_sin(th * 2u, 43 << 4) * 3 / 4 + fu_sin(th, 9 << 4);
        if (i) fu_line(ppx, ppy, x, y, T_THEME);
        ppx = x; ppy = y; (void)sn;
    }
    /* A second, offset current gives the orbit a living double contour. */
    ppx = ppy = 0;
    for (i = 0; i <= 112; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 112u) + 0x18000000u + phase_b + phase_a / 3u;
        int32_t x = 120 * 16 + fu_sin(th, 82 << 4);
        int32_t y = 120 * 16 + fu_sin(th * 2u, 37 << 4) * 3 / 4;
        if (i) fu_line(ppx, ppy, x, y, T_TINT);
        ppx = x; ppy = y;
    }
    {
        uint32_t p2 = phase_b + (uint32_t)sys.lvl[3] * (0x80000000u / 127u) + pc / 5u;
        int32_t x1 = 120 * 16 + fu_sin(pc, 90 << 4), y1 = 120 * 16 + fu_sin(pc * 2u, 43 << 4) * 3 / 4;
        int32_t x2 = 120 * 16 + fu_sin(p2, 82 << 4), y2 = 120 * 16 + fu_sin(p2 * 2u, 37 << 4) * 3 / 4;
        fu_dot(x1 >> 4, y1 >> 4, 4, T_ACCENT);
        fu_dot(x2 >> 4, y2 >> 4, 3, T_MID);
        fu_line(120 << 4, 120 << 4, x1, y1, T_TINT);
        fu_line(120 << 4, 120 << 4, x2, y2, T_TINT);
    }
    for (i = 1; i <= 1 + sys.lvl[2] / 28; i++)
        fu_ellipse(120 << 4, 120 << 4, (i * 7 + (ring ? sys.lvl[1] / 14 : 0)) << 4, (i * 5 + 2) << 4, 24, ring ? T_ACCENT : T_TINT);
    fu_voice_dots(120 << 4, 120 << 4, 104 << 4, t);
}
static void mo_complex(uint32_t t)
{
    uint32_t phase_a = t * 400000u, phase_b = t * 290000u;
    int32_t k, i, g = 256 + sys.lvl[2] * 20, ratio = 1 + sys.lvl[0] / 24, m = sys.lvl[3] * 6 / 127;
    for (k = 0; k < 2; k++) {
        int32_t cx = k ? 158 : 82, ppx = 0, ppy = 0;
        fu_ellipse(cx << 4, 104 << 4, 68 << 4, 68 << 4, 48, T_THEME);
        for (i = 0; i <= 32; i++) {
            uint32_t ph = (uint32_t)i * 0x08000000u * (uint32_t)(k ? ratio : 1) + (k ? phase_b : phase_a) + (k ? phase_a / 5u : phase_b / 7u);
            int32_t x = (cx - 48 + i * 96 / 32) << 4, y = (104 << 4) + (pf_sine(sine_at(ph), g) * (22 << 4) >> 15);
            if (i)
                fu_line(ppx, ppy, x, y, k ? T_MID : T_ACCENT);
            ppx = x;
            ppy = y;
        }
    }
    for (k = 0; k < 1 + sys.lvl[1] / 32; k++) {  /* the arrows A <-> B */
        int32_t y = 64 + k * 10;
        fu_line(104 << 4, y << 4, 136 << 4, y << 4, T_MID);
        fu_line(136 << 4, y << 4, 131 << 4, (y - 3) << 4, T_MID);
        fu_line(104 << 4, (y + 80) << 4, 136 << 4, (y + 80) << 4, T_MID);
        fu_line(104 << 4, (y + 80) << 4, 109 << 4, (y + 77) << 4, T_MID);
    }
    for (k = 0; k < 7; k++) {                    /* the lens opens into seven tapered, living output leaves */
        uint32_t th = 0x20000000u + (uint32_t)k * 0x0AAAAAAAu + phase_a / 8u + phase_b / 11u;
        int32_t x = 120 * 16 + fu_cos(th, 92 << 4), y = 110 * 16 + fu_sin(th, 92 << 4) / 2 + (60 << 4);
        int32_t px = 120 << 4, py = 145 << 4, s;
        for (s = 1; s <= 6; s++) {
            int32_t u = s * 32767 / 6;
            int32_t bend = fu_sin(phase_b + (uint32_t)k * 0x28000000u + phase_a / 9u, 5 + sys.lvl[1] / 8);
            int32_t nx = (120 << 4) + (x - (120 << 4)) * u / 32767 + bend * s / 6;
            int32_t ny = (145 << 4) + (y - (145 << 4)) * u / 32767;
            fu_line(px, py, nx, ny, k == m ? T_ACCENT : T_TINT);
            px = nx;
            py = ny;
        }
        fu_leaf(x, y, th, (6 + sys.lvl[2] / 24) << 4, 2400, k == m ? T_ACCENT : T_THEME);
        fu_ellipse(x, y, 5 << 4, 5 << 4, 16, k == m ? T_ACCENT : T_TINT);
        if (k == m)
            fu_dot(x >> 4, y >> 4, 2, T_ACCENT);
    }
    fu_voice_dots(120 << 4, 104 << 4, 20 << 4, t);
}

/* the FOLD module (EDIT): the fold's curve as a vine across a frame; the wave going in below, the folded one above.
 * TYPE the curve, DRIVE how often it turns back, BIAS shifts it, MIX between the straight line and the curve */
/* FOLD atlas: each of the ten Serge/Buchla-derived curves has its own living folio.
 * The selected curve is always active; MIX blends it with the unshaped source. */
/* (and three more views, SELECT on the FOLD page: four linked folios, selected with SELECT while FOLD is open.
 * TRANSFER shows the nonlinear curve; ORBIT shows this note's phase-locked waveform;
 * RECTIFY compares the two rectifier laws; PATCH shows the modular signal path. */
static uint8_t fold_view;
static const char *const FOLD_VIEW_NAME[4] = {"TRANSFER CURVE", "PHASE ORBIT", "RECTIFIER PAIR", "PATCH BAY"};
static void folio_fold_view_step(int32_t d)
{
    fold_view = (uint8_t)(((int32_t)fold_view + d + 16) & 3);
}
static void mod_fold(uint32_t t)
{
    uint32_t type = (sys.fold[3] & 127u) * NFOLD / 128u, i;
    int32_t g = 256 + (int32_t)(sys.fold[1] & 127u) * 28;
    int32_t bias = ((int32_t)(sys.fold[2] & 127u) - 64) * 512;
    int32_t mix = (int32_t)(sys.fold[0] & 127u) * 258;
    int32_t ppx = 0, ppy = 0, x0 = 0, qx = 0, qy = 0, dc = 0;
    int32_t cx = 120 << 4, cy = 120 << 4;
    if (fold_view == 0u) {                       /* the atlas: each curve its own page */
        /* Distinct page anatomy: these are not ten recolours of one graph. */
        switch (type) {
        case FOLD_SINE: /* SINE: a continuous resonant shell */
            for (i=0;i<7;i++) fu_ellipse(cx,cy,(24+i*12)<<4,(12+i*15)<<4,40,T_TINT);
            break;
        case FOLD_LOCKHART: /* LOCKHART: soft lobes, like paired leaves */
            for (i=0;i<6;i++) { uint32_t a=i*0x2AAAAAAAu+t*90000u; fu_leaf(cx+fu_cos(a,34<<4),cy+fu_sin(a,34<<4),a,48<<4,9000,T_THEME); }
            break;
        case FOLD_BUCHLA: /* BUCHLA: parallel fold stages */
            for (i=0;i<6;i++) { int32_t y=42+(int32_t)i*27; fu_line(24<<4,y<<4,216<<4,y<<4,T_DIM); fu_ellipse(cx,y<<4,(18+i*5)<<4,7<<4,24,T_TINT); }
            break;
        case FOLD_SERGE: /* SERGE: two living streams meet, fold and separate into sidebands */
            for (i=0;i<5;i++) {
                int32_t y=48+(int32_t)i*36, sway=fu_sin(t*70000u+i*0x33333333u,8<<4);
                int32_t lx=(22<<4)+sway, rx=(218<<4)-sway;
                fu_line(lx,y<<4,120<<4,(y+18)<<4,T_TINT);
                fu_line(120<<4,(y+18)<<4,rx,(y+36)<<4,T_THEME);
                fu_ellipse((58+(int32_t)i*4)<<4,(y+8)<<4,(16+i*2)<<4,5<<4,16,T_MID);
                fu_ellipse((182-(int32_t)i*4)<<4,(y+28)<<4,(16+i*2)<<4,5<<4,16,T_MID);
            }
            fu_ellipse(cx,cy,30<<4,18<<4,24,T_ACCENT);
            fu_dot(120,120,3,T_THEME);
            break;
        case FOLD_WRAP: /* WRAP: periodic return paths */
            for (i=0;i<8;i++) fu_ellipse(cx,cy,(18+i*11)<<4,(18+i*11)<<4,28,i&1?T_THEME:T_TINT);
            break;
        case FOLD_PHASE: /* PHASE: a rotating phase wheel */
            for (i=0;i<12;i++) { uint32_t a=i*0x15555555u+t*130000u; fu_line(cx,cy,cx+fu_cos(a,100<<4),cy+fu_sin(a,100<<4),T_TINT); fu_dot((cx+fu_cos(a,100<<4))>>4,(cy+fu_sin(a,100<<4))>>4,2,T_ACCENT); }
            break;
        case FOLD_ASYM: /* ASYMMETRIC: upper and lower halves diverge */
            fu_line(18<<4,cy,222<<4,cy,T_ACCENT); fu_ellipse(cx,84<<4,92<<4,48<<4,36,T_THEME); fu_ellipse(cx,164<<4,58<<4,32<<4,36,T_TINT);
            break;
        case FOLD_SPECTRAL: /* SPECTRAL: harmonic partials in separate bands */
            for (i=1;i<=12;i++) { int32_t h=8+(int32_t)i*7; fu_line((120-(int32_t)i*8)<<4,(210-h*2)<<4,(120+(int32_t)i*8)<<4,(210-h*2)<<4,T_TINT); fu_ellipse(cx,(210-h*2)<<4,(i*5)<<4,(h/2)<<4,18,T_THEME); }
            break;
        case FOLD_CROSS: /* CROSS: A and B braid across one another */
            for (i=0;i<5;i++) { uint32_t a=t*170000u+i*0x33333333u; fu_ellipse(cx,cy,(42+i*13)<<4,(18+i*8)<<4,36,T_THEME); fu_line(22<<4,(50+i*28)<<4,218<<4,(190-(int32_t)i*28)<<4,T_ACCENT); (void)a; }
            break;
        default: /* FEEDBACK: a recursive spiral returning to its source */
            for (i=1;i<=48;i++) { uint32_t a=i*0x05555555u+t*170000u; int32_t r=2+(int32_t)i*2; int32_t x=cx+fu_cos(a,r<<4),y=cy+fu_sin(a,(r*3/4)<<4); if(i>1) fu_line(ppx,ppy,x,y,T_ACCENT); ppx=x; ppy=y; }
            break;
        }
    } else if (fold_view == 1u) {                /* ORBIT: oscillator phase, raw and folded */
        int32_t ix = 0, iy = 0, ox = 0, oy = 0;
        for (i = 0; i <= 64u; i++) {
            uint32_t ph = i * 0x04000000u;
            int32_t x = sine_at(ph), y = type ? pf_fold(type, x, g, bias, 0, 0, &x0, &dc) : x;
            int32_t px = (32 + (int32_t)i * 176 / 64) << 4;
            int32_t py = (92 << 4) - (x * (38 << 4) >> 15);
            int32_t qy = (178 << 4) - ((x + (int32_t)((int64_t)(y - x) * mix >> 15)) * (38 << 4) >> 15);
            if (i) { fu_line(ix, iy, px, py, T_MID); fu_line(ox, oy, px, qy, T_ACCENT); }
            ix = px; iy = py; ox = px; oy = qy;
        }
        fu_ellipse(120 << 4, 92 << 4, 90 << 4, 42 << 4, 48, T_DIM);
        fu_ellipse(120 << 4, 178 << 4, 90 << 4, 42 << 4, 48, T_DIM);
    } else if (fold_view == 2u) {                /* RECTIFIER: half-wave and full-wave in separate streams */
        int32_t half_dc = 0, full_dc = 0, hx = 0, hy = 0, fx = 0, fy = 0;
        for (i = 0; i <= 64u; i++) {
            int32_t x = sine_at(i * 0x04000000u);
            int32_t h = pf_rectify(x, 0u, &half_dc), f = pf_rectify(x, 1u, &full_dc);
            int32_t px = (32 + (int32_t)i * 176 / 64) << 4;
            int32_t py = (82 << 4) - (h * (34 << 4) >> 15);
            int32_t qy = (174 << 4) - (f * (34 << 4) >> 15);
            if (i) { fu_line(hx, hy, px, py, T_ACCENT); fu_line(fx, fy, px, qy, T_THEME); }
            hx = px; hy = py; fx = px; fy = qy;
        }
        fu_ellipse(120 << 4, 82 << 4, 90 << 4, 38 << 4, 48, T_DIM);
        fu_ellipse(120 << 4, 174 << 4, 90 << 4, 38 << 4, 48, T_DIM);
    } else {                                    /* PATCH: one branching manuscript conduit with three returns */
        static const int16_t px[5] = {24, 68, 116, 164, 216};
        static const int16_t py[5] = {112, 76, 112, 76, 112};
        static const char *const node[5] = {"OSC", "FOLD", "X-MOD", "FILTER", "FX"};
        uint32_t k, j;
        /* A single stem passes through five illustrated organs; the signal is the stem,
           not five detached menu buttons. */
        for (k = 0; k < 4u; k++) {
            int32_t x0=px[k], y0=py[k], x1=px[k+1u], y1=py[k+1u];
            fu_line(x0<<4,y0<<4,x1<<4,y1<<4,T_TINT);
            fu_line(x0<<4,(y0+5)<<4,x1<<4,(y1+5)<<4,T_MID);
        }
        for (k = 0; k < 5u; k++) {
            int32_t x=px[k], y=py[k], r=k==1u?24:19;
            fu_ellipse(x<<4,y<<4,r<<4,(r*3/4)<<4,28,k==1u?T_THEME:T_TINT);
            fu_ellipse(x<<4,y<<4,(r/2)<<4,(r/3)<<4,20,T_MID);
            for (j=0;j<4u;j++) {
                int32_t yy=y+(j&1u?1:-1)*(r/2);
                fu_leaf((x+(j<2u?-1:1)*r/2)<<4,yy<<4,j*0x40000000u+t*18000u,8<<4,5000,T_THEME);
            }
            fu_dot(x,y,k==1u?3:2,k==1u?T_ACCENT:T_THEME);
            cv_text(x-text_w(&AF_S,node[k])/2,y+r+7,&AF_S,node[k],T_TEXT);
        }
        /* The return paths are roots that rejoin the stem at their true destinations. */
        fu_line(68<<4,76<<4,68<<4,34<<4,T_MID);
        fu_line(68<<4,34<<4,116<<4,34<<4,T_MID);
        fu_line(116<<4,34<<4,116<<4,88<<4,T_MID);
        fu_line(164<<4,76<<4,164<<4,22<<4,T_ACCENT);
        fu_line(164<<4,22<<4,116<<4,22<<4,T_ACCENT);
        fu_line(116<<4,22<<4,116<<4,88<<4,T_ACCENT);
        fu_line(164<<4,112<<4,164<<4,188<<4,T_DIM);
        fu_line(164<<4,188<<4,116<<4,188<<4,T_DIM);
        fu_line(116<<4,188<<4,116<<4,136<<4,T_DIM);
        cv_text(16,210,&AF_S,"ROOT / CROSSING / RETURN",T_MID);
        for (k=0;k<6u;k++) {
            uint32_t a=t*130000u+k*0x2AAAAAAAu;
            int32_t x=120+fu_cos(a,68), y=120+fu_sin(a,34);
            fu_dot(x,y,1+(k&1u),T_ACCENT);
        }
    }
    if (fold_view == 0u) {
        /* Every folio carries its own transfer curve; the incoming and shaped waves remain visible. */
        for (i=0;i<=64u;i++) {
            int32_t x=-32767+(int32_t)i*1023, y=pf_fold(type,x,g,bias,fu_sin(t*500000u,20000),0,&x0,&dc);
            y=x+(int32_t)((int64_t)(clamp(y,-32767,32767)-x)*mix>>15);
            { int32_t px=(120<<4)+x*(82<<4)/32767, py=(120<<4)-y*(82<<4)/32767;
              if(i) fu_line(qx,qy,px,py,T_ACCENT);
              qx=px; qy=py; }
        }
        /* live input/output traces, with the selected character in the page itself */
        for(i=0;i<=48u;i++) {
            uint32_t ph=i*0x05555555u+t*300000u;
            int32_t x=sine_at(ph), y=pf_fold(type,x,g,bias,fu_sin(ph*2u,18000),0,&x0,&dc);
            y=x+(int32_t)((int64_t)(clamp(y,-32767,32767)-x)*mix>>15);
            { int32_t px=(40+(int32_t)i*160/48)<<4, py=(214<<4)-(x*(7<<4)>>15);
              int32_t oy=(26<<4)-(y*(7<<4)>>15);
              if(i) fu_line(ppx,ppy,px,py,T_MID);
              fu_line(px,oy,px+(2<<4),oy,T_THEME); ppx=px; ppy=py; }
        }
    }
}
/* ================================================================ the FILTER (SCL) ===
 * The five worlds after the bathing pages; the knobs (sys.filt) as water: flow, pressure, outlets, reservoirs */
static int32_t fi_k(uint32_t j) { return sys.filt[j & 3u] & 127u; }
static void fu_water(int32_t x0, int32_t x1, int32_t y, int32_t amp, uint32_t speed, uint32_t t, uint16_t c)
{
    int32_t x, ppx = x0 << 4, ppy = y << 4;
    for (x = x0 + 6; x <= x1; x += 6) {
        int32_t yy = (y << 4) + fu_sin((uint32_t)x * 0x06000000u + t * speed, amp << 4);
        fu_line(ppx, ppy, x << 4, yy, c);
        ppx = x << 4;
        ppy = yy;
    }
}
/* LIVING (f75r): a stream into two basins; the flow the cutoff (the water's speed), the pressure rings in the
 * basins (singing at the top), MODE which of the three outlets runs, ENV the stream's swell with the voices */
static void fw_living(uint32_t t)
{
    int32_t k, flow = fi_k(0), press = fi_k(1), mode = fi_k(2), env = fi_k(3);
    int32_t cx = 120, throat = 7 + flow / 12, swell = 24 + press / 5;
    /* f75r: one living vessel divides into two resonant chambers, then rejoins.
       Cutoff opens the throat, resonance swells the chambers, ENV moves the tide. */
    fu_wash(120, 132, 82, 70, fu_water_wash());
    fu_ellipse(120 << 4, 132 << 4, 82 << 4, 70 << 4, 48, T_THEME);
    for (k = 0; k <= 18; k++) {
        int32_t y = 52 + k * 8;
        int32_t w = throat + (swell * k / 18);
        int32_t wob = fu_sin(t * (210000u + (uint32_t)flow * 7000u) + (uint32_t)k * 0x15555555u,
                             2 + env / 24);
        int32_t x = cx + wob;
        if (k) {
            fu_line((cx - w) << 4, (y - 8) << 4, (x - w - 3) << 4, y << 4, T_THEME);
            fu_line((cx + w) << 4, (y - 8) << 4, (x + w + 3) << 4, y << 4, T_THEME);
        }
    }
    for (k = 0; k < 2; k++) {
        int32_t side = k ? 1 : -1;
        int32_t x = 120 + side * (34 + press / 8);
        int32_t y = 132 + side * 4;
        int32_t radius = 23 + press / 7 + (env > 70 ? fu_sin(t * 1900000u + (uint32_t)k * 0x80000000u, 4) : 0);
        fu_ellipse(x << 4, y << 4, (radius + 8) << 4, (radius / 2 + 8) << 4, 24, T_MID);
        fu_ellipse(x << 4, y << 4, radius << 4, (radius / 2) << 4, 40, T_THEME);
        fu_water(x - radius, x + radius, y + (mode > 64 ? 4 : 0), 1 + flow / 48,
                 260000u + (uint32_t)k * 190000u, t, T_ACCENT);
        for (int32_t q = 1; q <= press / 30; q++)
            fu_ellipse(x << 4, y << 4, (radius + q * 5) << 4, (radius / 2 + q * 3) << 4,
                       18, q & 1 ? T_TINT : T_DIM);
    }
    /* The two streams meet again below the chambers. */
    for (k = 0; k < 9; k++) {
        int32_t x = 74 + k * 11;
        int32_t y = 192 + fu_sin((uint32_t)k * 0x1C71C71Cu + t * 280000u, 3 + flow / 28);
        if (k) fu_line((x - 11) << 4, (y - 2) << 4, x << 4, y << 4, mode > 64 ? T_ACCENT : T_TINT);
    }
    fu_voice_dots(120 << 4, 218 << 4, 12 << 4, t);
}
/* PIPE (f79r): two pipes, their lengths the TUNE (a fifth apart), joined at crossings (COUPLING), drops running and
 * coming back (FEEDBACK), darker with DAMP */
static void fw_pipe(uint32_t t)
{
    int32_t k, len = 60 + fi_k(0) * 120 / 127, fb = (int32_t)fi_k(1) - 64, cp = fi_k(2) / 26;
    int32_t left = 120 - len / 2;
    /* f79r: paired living ducts, their mouths turned toward one another. */
    for (k = 0; k < 2; k++) {
        int32_t L = k ? len * 2 / 3 : len, y = 76 + k * 72, x0 = 120 - L / 2;
        int32_t bend = 5 + fi_k(3) / 12, i, px = x0, py = y - 8;
        for (i = 1; i <= 20; i++) {
            int32_t x = x0 + L * i / 20;
            int32_t yy = y - 8 + fu_sin((uint32_t)i * 0x08000000u + t * 170000u + (uint32_t)k * 0x80000000u, bend);
            fu_line(px << 4, py << 4, x << 4, yy << 4, T_THEME);
            fu_line(px << 4, (py + 16) << 4, x << 4, (yy + 16) << 4, T_THEME);
            px = x; py = yy;
        }
        fu_ellipse(x0 << 4, y << 4, 6 << 4, 10 << 4, 14, T_MID);
        fu_ellipse((x0 + L) << 4, y << 4, 6 << 4, 10 << 4, 14, T_MID);
        {
            int32_t travel = fu_sin(t * (uint32_t)(550000 + k * 210000), L / 2 * (fb < 0 ? -fb : fb) / 64);
            int32_t yy = y + (fb < 0 ? fu_sin(t * 2100000u, 5 << 4) >> 4 : 0);
            fu_dot(120 + travel, yy, 2 + fi_k(3) / 48, fi_k(3) > 64 ? T_MID : T_ACCENT);
        }
    }
    for (k = 1; k <= cp; k++) {
        int32_t x = left + k * len / (cp + 1);
        int32_t sway = fu_sin(t * 800000u + (uint32_t)k * 0x40000000u, 5 << 4) >> 4;
        fu_line(x << 4, (84 + sway) << 4, (x + 5) << 4, (140 - sway) << 4, T_TINT);
        fu_dot(x + 2, 112 + sway, 1, T_ACCENT);
    }
    /* A lower return current closes the resonant path. */
    for (k = 0; k < 12; k++) {
        int32_t x = 86 + k * 68 / 11;
        int32_t y = 166 + fu_sin((uint32_t)k * 0x0AAAAAAAu + t * 260000u, 4 << 4) / 16;
        fu_line(x << 4, (y - 5) << 4, (x + 4) << 4, (y + 5) << 4, fb > 0 ? T_ACCENT : T_MID);
    }
    fu_voice_dots(120 << 4, 205 << 4, 16 << 4, t);
}
static void fw_cascade(uint32_t t)
{
    int32_t k, ord = 1 + fi_k(3) * 3 / 127, lv = fu_lvl(fu_loudest()) * fi_k(2) / 127;
    /* f76v: four descending reservoirs form one connected cascade. */
    for (k = 0; k < 4; k++) {
        int32_t x = 14 + k * 56, y = 44 + k * 39, on = k < ord;
        int32_t lvl = clamp(4 + fi_k(0) / 7 + k * fi_k(1) / 34 + lv / 22, 2, 27);
        int32_t i, px = x, py = y;
        for (i = 1; i <= 8; i++) {
            int32_t xx = x + 43 * i / 8;
            int32_t phase = (uint32_t)i * 0x10000000u + t * 170000u + (uint32_t)k * 0x40000000u;
            int32_t yy = y + 28 + fu_sin(phase, 2 << 4) / 16;
            int32_t bow = fu_sin((uint32_t)i * 0x08000000u, 3 << 4) / 16;
            fu_line(px << 4, py << 4, xx << 4, (yy + bow) << 4, on ? T_THEME : T_DIM);
            fu_line(px << 4, (py - 5) << 4, xx << 4, (yy - 5 + bow) << 4, on ? T_TINT : T_DIM);
            px = xx; py = yy + bow;
        }
        fu_ellipse((x + 21) << 4, (y + 28) << 4, 23 << 4, 5 << 4, 18, on ? T_MID : T_DIM);
        if (on) {
            fu_rect(x + 2, y + 28 - lvl, 40, lvl, fu_water_wash());
            for (i = 0; i < 3; i++) {
                int32_t yy = y + 27 - lvl + i * (2 + fi_k(1) / 64);
                fu_water(x + 4 + i * 2, x + 39 - i * 2, yy, 1 + fi_k(1) / 56,
                         310000u + (uint32_t)k * 73000u + (uint32_t)i * 90000u, t, i ? T_TINT : T_ACCENT);
            }
            if (k + 1 < ord) {
                int32_t ex = x + 48, ey = y + 24 - lvl, q, qx = ex, qy = ey;
                for (q = 1; q <= 5; q++) {
                    int32_t xx = ex + 9 * q / 5;
                    int32_t yy = ey + (19 * q / 5) + fu_sin((uint32_t)q * 0x33333333u + t * 210000u, 3);
                    fu_line(qx << 4, qy << 4, xx << 4, yy << 4, T_THEME);
                    fu_line((qx + 3) << 4, qy << 4, (xx + 3) << 4, yy << 4, T_TINT);
                    qx = xx; qy = yy;
                }
                fu_dot(ex + 5 + (int32_t)(t / 200u % 7u), ey + 12 + (int32_t)(t / 200u % 8u), 1, T_ACCENT);
            }
        }
    }
}
static void fw_formant(uint32_t t)
{
    int32_t x, j, ppx = 0, ppy = 0, ppxb = 0, ppyb = 0, pos = fi_k(0) * 4 * 256 / 127 + fu_sin(t * (uint32_t)(20000 + fi_k(2) * 6000), fi_k(2) * 2);
    int32_t i0, fr, sz = 154 + fi_k(1) * 256 / 127, w = 40 - fi_k(3) / 4, hx[3];
    pos = clamp(pos, 0, 4 * 256 - 1);
    i0 = pos >> 8; fr = pos & 255;
    for (j = 0; j < 3; j++) {
        int32_t hz = VOWEL[i0][j] + ((VOWEL[i0 + 1 < 5 ? i0 + 1 : 4][j] - VOWEL[i0][j]) * fr >> 8);
        hx[j] = 28 + clamp(hz * sz / 256, 100, 4800) * 184 / 4800;
    }
    /* f76r: a single vocal vessel with three resonant chambers, not a plotted spectrum. */
    for (x = 20; x <= 220; x += 4) {
        int32_t ytop = 78, ybot = 170, d, swell = 0;
        for (j = 0; j < 3; j++) {
            d = x - hx[j]; if (d < 0) d = -d;
            if (d < w) swell += (24 - j * 5) * (w - d) * (w - d) / (w * w);
        }
        ytop += swell;
        ybot -= swell / 3;
        ytop += fu_sin(t * (180000u + (uint32_t)fi_k(2) * 9000u) + (uint32_t)x * (UINT32_MAX / 128u + 1u), 2 + fi_k(3) / 40);
        if (x > 20) {
            fu_line(ppx, ppy, x << 4, ytop << 4, T_THEME);
            fu_line(ppxb, ppyb, x << 4, ybot << 4, T_THEME);
        }
        ppx = x << 4; ppy = ytop << 4; ppxb = x << 4; ppyb = ybot << 4;
    }
    for (j = 0; j < 3; j++) {
        int32_t rx = 8 + fi_k(3) / 18, ry = 10 + fi_k(1) / 24;
        fu_ellipse(hx[j] << 4, (124 + j * 4) << 4, rx << 4, ry << 4, 20, T_MID);
        fu_ellipse(hx[j] << 4, (124 + j * 4) << 4, (rx / 2 + 1) << 4, (ry / 2 + 1) << 4, 14, T_ACCENT);
        fu_line(hx[j] << 4, 146 << 4, hx[j] << 4, 164 << 4, T_TINT);
    }
    /* The throat narrows toward the mouth; its opening follows the selected vowel. */
    fu_ellipse(120 << 4, 70 << 4, (10 + fi_k(0) / 9) << 4, 7 << 4, 20, T_ACCENT);
    fu_line(120 << 4, 77 << 4, 120 << 4, 96 << 4, T_MID);
    fu_voice_dots(120 << 4, 202 << 4, 18 << 4, t);
}
static void fw_collective(uint32_t t)
{
    int32_t i, active = 0, coupling = fi_k(2), resonance = fi_k(1), mix = fi_k(3);
    int32_t px[NVOICE], py[NVOICE];
    /* f78v: voices become a single resonant organism. Unequal chambers are
       joined by capillaries; each active note excites its own moving ring. */
    fu_wash(120, 126, 104, 70, fu_water_wash());
    fu_ellipse(120 << 4, 126 << 4, 104 << 4, 70 << 4, 58, T_THEME);
    for (i = 0; i < (int32_t)NVOICE; i++) {
        if (voice[i].stage == ST_OFF) { px[i] = -1; py[i] = -1; continue; }
        {
            uint32_t a = (uint32_t)voice[i].note * 0x03555555u + t * (uint32_t)(180000u + mix * 9000u);
            int32_t r = 28 + (voice[i].note % 17) * 3;
            px[i] = 120 + (fu_cos(a, r << 4) >> 4);
            py[i] = 126 + (fu_sin(a, (r * 2 / 3) << 4) >> 4);
            active++;
        }
    }
    for (i = 0; i < (int32_t)NVOICE; i++) if (px[i] >= 0) {
        int32_t j;
        for (j = i + 1; j < (int32_t)NVOICE; j++) if (px[j] >= 0) {
            int32_t dx = px[j] - px[i], dy = py[j] - py[i];
            if (dx * dx + dy * dy < (70 + coupling) * (70 + coupling)) {
                int32_t bend = fu_sin(t * 300000u + (uint32_t)(i * 13 + j) * 0x08000000u, 3 + coupling / 20);
                fu_line(px[i] << 4, (py[i] + bend) << 4, px[j] << 4, (py[j] - bend) << 4,
                        coupling > 40 ? T_TINT : T_DIM);
            }
        }
        {
            int32_t r = 4 + resonance / 18 + (voice[i].env >> 17);
            fu_ellipse(px[i] << 4, py[i] << 4, (r + 8) << 4, (r / 2 + 5) << 4, 18, T_MID);
            fu_ellipse(px[i] << 4, py[i] << 4, r << 4, (r / 2 + 1) << 4, 12, T_ACCENT);
            if (mix > 48)
                fu_ellipse(px[i] << 4, py[i] << 4, (r + mix / 8) << 4, (r / 2 + mix / 16) << 4, 22, T_TINT);
        }
    }
    if (!active) {
        for (i = 0; i < 5; i++)
            fu_ellipse(120 << 4, 126 << 4, (18 + i * (8 + resonance / 32)) << 4,
                       (10 + i * 4) << 4, 20, i ? T_TINT : T_MID);
    }
    fu_ellipse(120 << 4, 126 << 4, (8 + active * 2) << 4, (5 + active) << 4, 18, T_ACCENT);
}
/* OILS (f88r): three apothecary vessels; viscosity fills the glass, heat raises the meniscus,
 * infusion joins the vessels, and flow sends slow drops along the connecting channels. */
static void fw_oils(uint32_t t)
{
    int32_t i, viscosity = fi_k(0), heat = fi_k(1), infusion = fi_k(2), flow = fi_k(3);
    int32_t width = 15 + viscosity / 16, level = 158 - heat / 3;
    fu_wash(120, 132, 112, 82, fu_water_wash());
    for (i = 0; i < 3; i++) {
        int32_t x = 48 + i * 72, y = 124 + (i == 1 ? -5 : 4);
        int32_t w = width + (i == 1 ? 3 : 0), h = 43 + viscosity / 9;
        int32_t neck = 7 + heat / 24, fill = level + (i - 1) * (8 + infusion / 8);
        fu_line((x - neck) << 4, (y - h) << 4, (x - neck) << 4, (y - h - 25) << 4, T_THEME);
        fu_line((x + neck) << 4, (y - h) << 4, (x + neck) << 4, (y - h - 25) << 4, T_THEME);
        fu_ellipse(x << 4, (y - h) << 4, neck << 4, 4 << 4, 18, T_MID);
        fu_line((x - w) << 4, (y - h) << 4, (x - w - 3) << 4, y << 4, T_THEME);
        fu_line((x + w) << 4, (y - h) << 4, (x + w + 3) << 4, y << 4, T_THEME);
        fu_ellipse(x << 4, y << 4, (w + 3) << 4, h << 4, 30, T_THEME);
        fu_ellipse(x << 4, (y + 3) << 4, w << 4, (h - 5) << 4, 22, T_TINT);
        fu_water(x - w + 3, x + w - 3, fill, 1 + flow / 45,
                 210000u + (uint32_t)i * 170000u + (uint32_t)flow * 900u, t, T_ACCENT);
        fu_dot(x + fu_sin(t * (170000u + (uint32_t)flow * 9000u) + (uint32_t)i * 0x55555555u, w / 2),
               fill - 7 - (int32_t)(t / (18u + flow / 4u) % 17u), 1 + heat / 80, T_ACCENT);
        if (i < 2) {
            int32_t bridge_y = 63 + i * 9;
            fu_line((x + neck) << 4, (y - h - 19) << 4, (x + 36) << 4, bridge_y << 4, T_MID);
            fu_line((x + 36) << 4, bridge_y << 4, (x + 47) << 4, (bridge_y + 5) << 4, T_THEME);
            if (infusion > 12)
                fu_dot(x + 35 + (int32_t)(t / (32u + flow / 3u) % 28u), bridge_y + 3, 1, T_ACCENT);
        }
        /* tiny root-like ingredient fragments beneath each vessel */
        fu_line((x - 7) << 4, 184 << 4, (x - 13 - viscosity / 20) << 4, 202 << 4, T_TINT);
        fu_line(x << 4, 184 << 4, (x + 3) << 4, 207 << 4, T_MID);
        fu_line((x + 6) << 4, 184 << 4, (x + 15 + viscosity / 20) << 4, 198 << 4, T_TINT);
    }
    fu_voice_dots(120 << 4, 220 << 4, 13 << 4, t);
}
/* OINTMENTS (f99r): a broad, dense jar; the four strokes are body, tack, smear and melt.
 * The returning line is deliberately slow, like a material that keeps the trace of its passage. */
static void fw_ointments(uint32_t t)
{
    int32_t body = fi_k(0), tack = fi_k(1), smear = fi_k(2), melt = fi_k(3);
    int32_t w = 49 + body / 4, h = 30 + body / 7, rim = 7 + tack / 18, k;
    int32_t surface = 127 - melt / 3;
    fu_wash(120, 143, 24 + body / 8, 70, fu_water_wash());
    fu_ellipse(120 << 4, 174 << 4, (w + 10) << 4, 17 << 4, 38, T_MID);
    fu_line((120 - w) << 4, 138 << 4, (120 - w + 7) << 4, 184 << 4, T_THEME);
    fu_line((120 + w) << 4, 138 << 4, (120 + w - 7) << 4, 184 << 4, T_THEME);
    fu_ellipse(120 << 4, 138 << 4, w << 4, rim << 4, 28, T_THEME);
    fu_ellipse(120 << 4, (surface + 36) << 4, (w - 7) << 4, (h / 3) << 4, 28, T_ACCENT);
    for (k = 0; k < 5; k++) {
        int32_t yy = surface + k * (2 + tack / 64);
        int32_t inset = 10 + k * (2 + body / 48);
        fu_water(120 - w + inset, 120 + w - inset, yy, 1 + tack / 38,
                 80000u + (uint32_t)k * 44000u + (uint32_t)melt * 2400u, t,
                 k & 1 ? T_TINT : T_ACCENT);
    }
    /* A broad spreading stroke leaves nested, uneven edges. */
    for (k = 0; k < 4; k++) {
        int32_t x0 = 120 - 18 - k * 5, y0 = 123 - k * 3;
        int32_t x1 = 120 + 46 + smear / 3 - k * 4, y1 = 106 + k * 4;
        int32_t bend = fu_sin(t * (90000u + (uint32_t)tack * 2500u) + (uint32_t)k * 0x40000000u,
                              2 + smear / 32);
        fu_line(x0 << 4, (y0 + bend) << 4, x1 << 4, (y1 - bend) << 4, k ? T_TINT : T_THEME);
    }
    /* slow hanging threads gather back toward the jar */
    for (k = 0; k < 3; k++) {
        int32_t x = 83 + k * 34 + fu_sin(t * 70000u + (uint32_t)k * 0x55555555u, 3 + melt / 24);
        fu_line(x << 4, 112 << 4, (x + 2 + tack / 36) << 4, 129 << 4, T_MID);
        fu_dot(x + 2, 130 + (int32_t)(t / (50u + melt) % 8u), 1, T_ACCENT);
    }
    fu_voice_dots(120 << 4, 218 << 4, 13 << 4, t);
}
/* SMOKE (f89r): the pharmaceutical plant fragments become three moving plumes.
 * Ash sets their centre, each plume's width is spread, drift separates the paths,
 * and density gathers more fine filaments around the central current. */
static void fw_smoke(uint32_t t)
{
    int32_t plume = fi_k(1), drift = fi_k(2), density = fi_k(3), i, j;
    fu_ellipse(120 << 4, 202 << 4, 42 << 4, 15 << 4, 24, T_THEME);
    fu_ellipse(120 << 4, 194 << 4, 28 << 4, 8 << 4, 20, T_MID);
    fu_line(92 << 4, 198 << 4, 99 << 4, 211 << 4, T_THEME);
    fu_line(148 << 4, 198 << 4, 141 << 4, 211 << 4, T_THEME);
    for (j = 0; j < 3; j++) {
        int32_t px = 120 + (j - 1) * (10 + plume / 10), py = 190;
        uint16_t ink = j == 1 ? T_ACCENT : T_TINT;
        for (i = 1; i <= 18; i++) {
            int32_t y = 190 - i * 8;
            uint32_t phase = t * (90000u + (uint32_t)drift * 2600u) +
                             (uint32_t)i * 0x15555555u + (uint32_t)j * 0x55555555u;
            int32_t x = 120 + (j - 1) * (10 + plume / 10) +
                        fu_sin(phase, 3 + plume / 16 + i * drift / 90);
            if (i > 1) {
                fu_line(px << 4, py << 4, x << 4, y << 4, ink);
                if (density > 40)
                    fu_line((px + 3 + density / 35) << 4, (py + 1) << 4,
                            (x + 3 + density / 35) << 4, (y + 1) << 4, T_MID);
            }
            if ((i + (uint32_t)j) % 4u == 0u)
                fu_dot(x, y, 1 + density / 100, T_ACCENT);
            px = x; py = y;
        }
    }
    /* the fine, dispersed edge of the plume */
    for (i = 0; i < 9; i++) {
        uint32_t phase = t * (60000u + (uint32_t)drift * 1800u) + (uint32_t)i * 0x1C71C71Cu;
        int32_t x = 120 + fu_sin(phase, 22 + plume / 3);
        int32_t y = 70 + (int32_t)(i * 13);
        fu_dot(x, y, 1, density > 64 ? T_TINT : T_DIM);
    }
    fu_voice_dots(120 << 4, 220 << 4, 15 << 4, t);
}
static void filt_scene(uint32_t t)
{
    switch (sys.filt_world % NFW) {
    case FW_LIVING: fw_living(t); break;
    case FW_PIPE: fw_pipe(t); break;
    case FW_CASCADE: fw_cascade(t); break;
    case FW_FORMANT: fw_formant(t); break;
    case FW_COLLECTIVE: fw_collective(t); break;
    case FW_OILS: fw_oils(t); break;
    case FW_OINTMENTS: fw_ointments(t); break;
    case FW_SMOKE: fw_smoke(t); break;
    default: {                                   /* FILTER OFF: the five, dim, round a pool */
        int32_t k;
        for (k = 0; k < 5; k++) {
            uint32_t a = (uint32_t)k * 0x33333333u - 0x40000000u;
            fu_ellipse(120 * 16 + fu_cos(a, 70 << 4), 120 * 16 + fu_sin(a, 70 << 4), 22 << 4, 12 << 4, 20, T_TINT);
            fu_line(120 << 4, 120 << 4, 120 * 16 + fu_cos(a, 48 << 4), 120 * 16 + fu_sin(a, 48 << 4), T_DIM);
        }
        fu_ellipse(120 << 4, 120 << 4, 18 << 4, 10 << 4, 20, T_MID);
        break;
    }
    }
}
/* ORGANISM (f84r): a body; two hearts (the oscillators), two basins (filters A and B) joined to them; the vessel back from
 * the basins to the hearts is FEEDBACK, the hearts' pulse reaching into basin B is VCM, the bridge between the basins
 * CROSS, B's ripples its HARMONIC */
static void mod_organ(uint32_t t)
{
    int32_t fb = sys.org[0] & 127u, vcm = sys.org[1] & 127u, cr = sys.org[2] & 127u;
    int32_t h = 1 + (sys.org[3] & 127u) * 7 / 127, k, lv = fu_lvl(fu_loudest());
    int32_t beat = fu_sin(t * 3000000u, 3 + lv / 48);
    /* f39 / f84r: one asymmetric body. Two hearts feed two living basins;
       the upper return vessel is the feedback organ, not a decorative loop. */
    fu_ellipse(84 << 4, 56 << 4, (17 + beat) << 4, (14 + beat) << 4, 28, T_ACCENT);
    fu_ellipse(156 << 4, 62 << 4, (14 - beat) << 4, (18 - beat) << 4, 28, T_ACCENT);
    fu_wash(67, 164, 43, 25, fu_water_wash());
    fu_wash(174, 166, 42, 24, fu_water_wash());
    fu_ellipse(67 << 4, 164 << 4, 43 << 4, 25 << 4, 36, T_THEME);
    fu_ellipse(174 << 4, 166 << 4, 42 << 4, 24 << 4, 36, T_THEME);
    /* paired arteries curve from the hearts into the basins */
    for (k = 0; k < 18; k++) {
        int32_t u = k * 16, x1 = 84 + (67 - 84) * u / 272, y1 = 70 + 68 * u / 272;
        int32_t x2 = 156 + (174 - 156) * u / 272, y2 = 80 + 58 * u / 272;
        int32_t sway = fu_sin(t * 240000u + (uint32_t)k * 0x18000000u, 3);
        if (k) {
            fu_line((x1 - sway) << 4, (y1 - 4) << 4, (x1 - sway) << 4, (y1 + 4) << 4, T_MID);
            fu_line((x2 + sway) << 4, (y2 - 4) << 4, (x2 + sway) << 4, (y2 + 4) << 4, vcm ? T_ACCENT : T_TINT);
        }
    }
    for (k = 0; k < 1 + vcm / 28; k++) {
        uint32_t p = t * 280000u + (uint32_t)k * 0x38000000u;
        int32_t u = (int32_t)(p >> 24) & 255;
        fu_dot(156 + (174 - 156) * u / 255, 80 + (58 * u / 255), 1 + (k & 1), T_ACCENT);
    }
    /* Cross-coupling is a pair of curved capillaries between the basins. */
    if (cr) for (k = 0; k < 9; k++) {
        int32_t y = 145 + k * 5, bow = fu_sin((uint32_t)k * 0x20000000u + t * 180000u, 3 + cr / 28);
        fu_line(108 << 4, (y - bow) << 4, 132 << 4, (y + bow) << 4, T_ACCENT);
    }
    /* Feedback returns from the right basin, arches around the body and enters the first heart. */
    if (fb) {
        int32_t px = 205 << 4, py = 164 << 4;
        for (k = 1; k <= 28; k++) {
            uint32_t u = (uint32_t)k * 0x04000000u;
            int32_t x = 120 * 16 + fu_cos(0x80000000u + u, 86 << 4);
            int32_t y = 112 * 16 + fu_sin(0x80000000u + u, 78 << 4) - k * 24;
            fu_line(px, py, x, y, fb > 64 ? T_ACCENT : T_MID);
            px = x; py = y;
        }
        fu_line(px, py, 84 << 4, 40 << 4, fb > 64 ? T_ACCENT : T_MID);
    }
    for (k = 1; k <= h; k++) {
        int32_t rx = k * (3 + lv / 48), ry = k * 2;
        fu_ellipse(174 << 4, 166 << 4, rx << 4, ry << 4, 20, T_TINT);
    }
    fu_voice_dots(67 << 4, 164 << 4, 13 << 4, t);
    fu_voice_dots(174 << 4, 166 << 4, 13 << 4, t + 0x80000000u);
}

/* ANIMISTIC (f88r): paired living oscillators exchange phase and nonlinear energy. */
static void mo_animistic(uint32_t t)
{
    int32_t k;
    for(k=0;k<9;k++){
        uint32_t a=t*(9000u+(uint32_t)sys.lvl[1]*90u)*(uint32_t)(k+1)/3u+(uint32_t)k*0x1C71C71Cu;   /* (slow orbits) */
        int32_t x=120+(int32_t)fu_cos(a,(24+k*8)<<4)/16;
        int32_t y=112+(int32_t)fu_sin(a,(18+k*7)<<4)/16;
        fu_ellipse(x<<4,y<<4,(10+k*4)<<4,(6+k*3)<<4,24,k&1?T_THEME:T_TINT);
        fu_line(120<<4,112<<4,x<<4,y<<4,T_MID);
    }
    fu_ellipse(120<<4,112<<4,(18+sys.lvl[0]/3)<<4,(18+sys.lvl[2]/4)<<4,36,T_ACCENT);
    fu_voice_dots(120<<4,112<<4,12<<4,t);
}
/* TRIPTYCH (f85v): three independent harmonic organisms braided at a shared center. */
static void mo_triptych(uint32_t t)
{
    int32_t k;
    for(k=0;k<3;k++){
        uint32_t a=t*(9000u+(uint32_t)sys.lvl[k]*120u)+(uint32_t)k*0x55555555u;
        int32_t x=120*16+fu_cos(a,78<<4), y=112*16+fu_sin(a,72<<4);
        fu_ellipse(x,y,(16+k*5)<<4,(25+k*4)<<4,32,k==1?T_ACCENT:T_THEME);
        fu_line(120<<4,112<<4,x,y,T_TINT);
        fu_dot(x>>4,y>>4,3,k==1?T_ACCENT:T_TINT);
    }
    for(k=0;k<7;k++) fu_ellipse(120<<4,112<<4,(12+k*13)<<4,(8+k*10)<<4,22,T_MID);
    fu_voice_dots(120<<4,112<<4,9<<4,t);
}
/* MEDICINE (pharmaceutical folios f88r-f102v): three vessels hold the three Serge wave-multiplier
 * stages. POTENCY opens their rims, DOSE deepens the contents, BLEND joins the streams, VIAL RATIO
 * changes the spacing between vessels. This is a new interpretation of the manuscript's pharmacy imagery. */
static void mo_medicine(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t centres[3] = {48, 120, 192}, k, level = fu_lvl(v);
    int32_t potency = sys.lvl[0], dose = sys.lvl[1], blend = sys.lvl[2], ratio = sys.lvl[3];
    for (k = 0; k < 3; k++) {
        int32_t x = centres[k], h = 42 + (k == 1 ? ratio / 4 : ratio / 8);
        int32_t fill = clamp(8 + dose * (k + 1) / 5 + (level * (blend + 1) >> 10), 8, 2 * h - 8);
        int32_t neck = 5 + potency / 18 + (k == 2 ? ratio / 24 : 0);
        fu_wash(x, 133, 18 + k * 2, h, fu_water_wash());
        fu_line((x - neck) << 4, (76 - k * 2) << 4, (x - neck) << 4, 91 << 4, T_THEME);
        fu_line((x + neck) << 4, (76 - k * 2) << 4, (x + neck) << 4, 91 << 4, T_THEME);
        fu_ellipse(x << 4, 75 << 4, (neck + 3) << 4, 3 << 4, 18, T_MID);
        fu_line((x - 13) << 4, 91 << 4, (x - 19) << 4, 111 << 4, T_THEME);
        fu_line((x + 13) << 4, 91 << 4, (x + 19) << 4, 111 << 4, T_THEME);
        fu_ellipse(x << 4, 133 << 4, (19 + k * 2) << 4, h << 4, 32, k == 1 ? T_ACCENT : T_THEME);
        fu_ellipse(x << 4, (175 - fill) << 4, (12 + k * 2) << 4, (3 + fill / 5) << 4, 18, T_MID);
        if (blend) {
            int32_t j;
            for (j = 0; j < 1 + blend / 32; j++)
                fu_ellipse(x << 4, (132 - j * 7) << 4, (8 + j * 3) << 4, (3 + j) << 4, 14, T_TINT);
        }
        fu_dot(x, 175 - fill / 2, 1 + potency / 50, T_ACCENT);
    }
    for (k = 0; k < 2; k++) {
        int32_t x0 = centres[k] + 20, x1 = centres[k + 1] - 20, j, px = 0, py = 0;
        for (j = 0; j <= 12; j++) {
            int32_t x = x0 + (x1 - x0) * j / 12;
            int32_t y = 133 + fu_sin(t * (120000u + (uint32_t)ratio * 900u) +
                                     (uint32_t)j * 0x15555555u + (uint32_t)k * 0x40000000u,
                                     3 + dose / 18);
            if (j) fu_line(px << 4, py << 4, x << 4, y << 4, blend > 48 ? T_ACCENT : T_TINT);
            px = x; py = y;
        }
    }
    fu_voice_dots(120 << 4, 204 << 4, (12 + blend / 5) << 4, t);
}

/* RELIGION (cosmological rosette folios f85v-f86r): a central source, three unequal orbits,
 * eight outer roundels and a changing halo. This is an original ritual/cosmological reading,
 * not a claim that the undeciphered manuscript contains a religious section. */
static void mo_religion(uint32_t t)
{
    uint32_t pa = t * 170000u, pb = t * 230000u;
    int32_t k, halo = 12 + sys.lvl[2] / 3, choir = sys.lvl[1], ret = sys.lvl[3];
    for (k = 0; k < 3; k++) {
        int32_t rx = 34 + k * (18 + sys.lvl[0] / 12), ry = 25 + k * 13;
        int32_t i, px = 0, py = 0;
        uint32_t phase = pa + (k == 1 ? pb : pb / (uint32_t)(k + 2)) +
                         t * (uint32_t)(18000 + choir * 900 + k * 12000);
        for (i = 0; i <= 56; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 56u) + phase;
            int32_t swell = fu_sin(a * (uint32_t)(2 + k), (2 + halo / 8) << 4);
            int32_t x = (120 << 4) + fu_cos(a, (rx << 4) + swell);
            int32_t y = (116 << 4) + fu_sin(a, (ry << 4) + swell / 2);
            if (i) fu_line(px, py, x, y, k == 1 ? T_ACCENT : T_THEME);
            px = x; py = y;
        }
    }
    for (k = 0; k < 8; k++) {
        uint32_t a = (uint32_t)k * 0x20000000u + pa / 3u + pb / 7u;
        int32_t x = 120 + fu_cos(a, 91 + ret / 5), y = 116 + fu_sin(a, 82 + ret / 7);
        fu_line(120 << 4, 116 << 4, x << 4, y << 4, T_TINT);
        fu_ellipse(x << 4, y << 4, (7 + halo / 8) << 4, (7 + halo / 8) << 4, 18, k == 0 ? T_ACCENT : T_MID);
        fu_dot(x, y, 1 + choir / 48, T_TEXT);
    }
    for (k = 1; k <= 1 + ret / 32; k++)
        fu_ellipse(120 << 4, 116 << 4, (halo + k * 9) << 4, (halo / 2 + k * 7) << 4, 20, T_TINT);
    fu_ellipse(120 << 4, 116 << 4, (8 + choir / 16) << 4, (8 + choir / 16) << 4, 22, T_ACCENT);
    fu_voice_dots(120 << 4, 116 << 4, (18 + ret / 2) << 4, t);
}

/* FOLD CASCADE (f17v): each leaf-shaped stage folds the previous stage's return. */
static void mo_cascade(uint32_t t)
{
    /* FOLD CASCADE (f79r): basins stepping down the page, each a fold stage, the water spilling from one into the
     * next; KNOB 1 how many, KNOB 2 how the water ripples, KNOB 3 how fast it runs, KNOB 4 the plants' lean */
    int32_t k, stages = 1 + (sys.lvl[0] & 127u) * 3 / 127, rip = 1 + (sys.lvl[1] & 127u) / 32;
    uint32_t run = t * (uint32_t)(3000 + (sys.lvl[2] & 127u) * 60);
    for (k = 0; k < stages; k++) {
        int32_t x = 62 + k * 40, y = 64 + k * 46, rx = 40 - k * 3, ry = 12;
        fu_wash(x, y, rx, ry, fu_water_wash());
        fu_ellipse(x << 4, y << 4, rx << 4, ry << 4, 28, k == stages - 1 ? T_ACCENT : T_THEME);
        fu_line((x - rx) << 4, y << 4, (x - rx + 4) << 4, (y + 16) << 4, T_THEME);   /* the basin's walls */
        fu_line((x + rx) << 4, y << 4, (x + rx - 4) << 4, (y + 16) << 4, T_THEME);
        fu_line((x - rx + 4) << 4, (y + 16) << 4, (x + rx - 4) << 4, (y + 16) << 4, T_THEME);
        {   /* its surface */
            int32_t u, px = 0, py = 0;
            for (u = 0; u <= 8; u++) {
                int32_t xx = (x - rx + 6 + u * (2 * rx - 12) / 8) << 4,
                        yy = (y << 4) + fu_sin(run + (uint32_t)(u + k * 3) * 0x20000000u, rip << 4);
                if (u)
                    fu_line(px, py, xx, yy, T_MID);
                px = xx;
                py = yy;
            }
        }
        if (k + 1 < stages) {                    /* the spill into the next basin */
            int32_t sx = x + rx - 2, ex = x + 40 - (rx - 3) + 6, ey = y + 46 - ry, i, px = sx << 4, py = y << 4;
            for (i = 1; i <= 6; i++) {
                int32_t xx = (sx << 4) + ((ex - sx) << 4) * i / 6, yy = (y << 4) + ((ey - y) << 4) * i * i / 36;
                fu_line(px, py, xx, yy, T_ACCENT);
                px = xx;
                py = yy;
            }
            fu_dot(sx + (ex - sx) * (int32_t)((run >> 26) & 63u) / 64,
                   y + (ey - y) * (int32_t)((run >> 26) & 63u) * (int32_t)((run >> 26) & 63u) / 4096, 1, T_ACCENT);
        }
        fu_leaf((x - rx) << 4, (y + 8) << 4, 0xA0000000u + (uint32_t)(sys.lvl[3] & 127u) * 4194301u, 22 << 4, 9000, T_THEME);
    }
    fu_voice_dots(120 << 4, 214 << 4, 12 << 4, t);
}

/* SERGE TRIPLEX — three unequal rosettes sharing a central seed (f85v-86r). */
static void mo_serge_triplex(uint32_t t)
{
    static const int16_t P[3][2] = {{72,82},{168,82},{120,174}};
    int32_t k, i;
    for (k = 0; k < 3; k++) {
        int32_t px = 0, py = 0, r = 22 + sys.lvl[2] / 8;
        for (i = 0; i <= 36; i++) {
            uint32_t a = (uint32_t)i * 0x071C71C7u + t * (uint32_t)(1800 + k * 500);
            int32_t rr = (r << 4) + fu_sin(a * (uint32_t)(3 + k), (4 + sys.lvl[1] / 24) << 4);
            int32_t x = (P[k][0] << 4) + fu_cos(a, rr), y = (P[k][1] << 4) + fu_sin(a, rr);
            if (i) fu_line(px, py, x, y, k == 1 ? T_THEME : T_TINT);
            px = x; py = y;
        }
        fu_line(120 << 4, 120 << 4, P[k][0] << 4, P[k][1] << 4, T_MID);
        fu_dot(P[k][0], P[k][1], 2, T_ACCENT);
    }
    fu_ellipse(120 << 4, 120 << 4, 12 << 4, 12 << 4, 20, T_ACCENT);
}

/* SERGE MIRROR — paired celestial paths around a mirrored axis (f68r). */
static void mo_serge_mirror(uint32_t t)
{
    int32_t k, i, spread = 26 + sys.lvl[3] / 3;
    for (k = 0; k < 2; k++) {
        int32_t px = 0, py = 0, r = 34 + k * spread / 2;
        uint32_t ph = t * (2200u + (uint32_t)sys.lvl[1] * 40u) + (k ? 0x80000000u : 0u);
        for (i = 0; i <= 64; i++) {
            uint32_t a = (uint32_t)i * 0x04000000u;
            int32_t warp = fu_sin(a * (uint32_t)(2 + k) + ph, 4 + sys.lvl[2] / 12);
            int32_t x = (120 << 4) + fu_cos(a + ph, (r << 4) + (warp << 4));
            int32_t y = (120 << 4) + fu_sin(a + ph, (r * 3 / 4 << 4) + (warp << 4));
            if (i) fu_line(px, py, x, y, k ? T_MID : T_THEME);
            px = x; py = y;
        }
    }
    fu_line(120 << 4, 24 << 4, 120 << 4, 216 << 4, T_TINT);
    fu_ellipse(120 << 4, 120 << 4, 8 << 4, 8 << 4, 16, T_ACCENT);
}

/* SERGE RUNG — a ladder of little binary stars, after the zodiac's uneven stations (f71r). */
static void mo_serge_rung(uint32_t t)
{
    int32_t row, col, depth = 1 + sys.lvl[1] / 24;
    for (row = 0; row < 8; row++) {
        int32_t y = 30 + row * 25, x0 = 34 + (row & 1) * 9;
        for (col = 0; col < 6; col++) {
            uint32_t h = fu_hash((uint32_t)(row * 17 + col * 31 + (t / 90u) * (1u + depth)));
            int32_t x = x0 + col * 34 + (int32_t)(h % 7u) - 3;
            int32_t r = 2 + (int32_t)((h >> 8) % (uint32_t)(2 + depth));
            if (col) fu_line((x - 34) << 4, (y - 2) << 4, x << 4, (y + 2) << 4, T_TINT);
            fu_ellipse(x << 4, y << 4, r << 4, (r + 2) << 4, 10, (h & 1u) ? T_THEME : T_MID);
            if ((h & 7u) < 3u) fu_dot(x, y, 1, T_ACCENT);
        }
    }
    fu_ellipse(120 << 4, 120 << 4, 16 << 4, 16 << 4, 20, T_ACCENT);
}

/* SERGE TRIPLE — three long waveguide roots, joined at their growing tips (f82v). */
static void mo_serge_triple(uint32_t t)
{
    int32_t k, i;
    static const int32_t X[3] = {62,120,178};
    for (k = 0; k < 3; k++) {
        int32_t px = X[k] << 4, py = 202 << 4;
        for (i = 1; i <= 42; i++) {
            uint32_t a = t * (1000u + (uint32_t)k * 1300u) + (uint32_t)i * 0x03000000u;
            int32_t x = (X[k] << 4) + fu_sin(a, (5 + sys.lvl[1] / 12) << 4) + (i * (k - 1) * 8);
            int32_t y = (202 - i * 4) << 4;
            fu_line(px, py, x, y, i % 7 ? T_THEME : T_ACCENT);
            if ((i % 9) == 0) fu_ellipse(x, y, 4 << 4, 2 << 4, 10, T_MID);
            px = x; py = y;
        }
    }
    for (k = 0; k < 3; k++)
        fu_line(X[k] << 4, 34 << 4, 120 << 4, 20 << 4, T_TINT);
}

/* SERGE SLOPE — two opposed comparator arcs with an asymmetric rising ramp (f70v). */
static void mo_serge_slope(uint32_t t)
{
    int32_t i, k, width = 24 + sys.lvl[1] / 3, bend = 4 + sys.lvl[2] / 12;
    for (k = 0; k < 2; k++) {
        int32_t px = 0, py = 0;
        for (i = 0; i <= 72; i++) {
            uint32_t a = (uint32_t)i * 0x038E38E3u + (k ? 0x80000000u : 0u) + t * 1700u;
            int32_t x = 120 + fu_cos(a, (width + k * 22) << 4) / 16;
            int32_t y = 120 + fu_sin(a, (width * 2 + bend * (i % 9)) << 4) / 16;
            if (i) fu_line(px, py, x << 4, y << 4, k ? T_MID : T_THEME);
            px = x; py = y;
        }
    }
    for (i = 0; i < 12; i++) {
        int32_t x = 30 + i * 16, y = 188 - i * 12 + fu_sin(t * 2100u + (uint32_t)i * 0x15555555u, 3);
        fu_line(x << 4, 204 << 4, x << 4, y << 4, i & 1 ? T_TINT : T_ACCENT);
    }
}

/* SERGE WAVE MULT — nested multiplication petals, a rosette that grows another ring per stage (f85v). */
static void mo_serge_wavemult(uint32_t t)
{
    int32_t stage = 1 + sys.lvl[3] * 3 / 127, k, i;
    for (k = 0; k < stage; k++) {
        int32_t px = 0, py = 0, radius = 20 + k * 22 + sys.lvl[2] / 5;
        for (i = 0; i <= 72; i++) {
            uint32_t a = (uint32_t)i * 0x038E38E3u + t * (uint32_t)(900 + k * 700);
            int32_t petal = fu_sin(a * (uint32_t)(3 + k * 2), 8 + sys.lvl[1] / 10);
            int32_t r = (radius + petal) << 4;
            int32_t x = (120 << 4) + fu_cos(a, r), y = (120 << 4) + fu_sin(a, r);
            if (i) fu_line(px, py, x, y, k == stage - 1 ? T_THEME : T_TINT);
            px = x; py = y;
        }
        fu_ellipse(120 << 4, 120 << 4, (radius / 3) << 4, (radius / 3) << 4, 16, T_MID);
    }
    fu_ellipse(120 << 4, 120 << 4, 7 << 4, 7 << 4, 16, T_ACCENT);
}

/* the model playing: its drawing (folio_scene) */
static int fu_model_scene(uint32_t osc, uint32_t t)
{
    switch (osc) {
    case OSC_COMPLEX: mo_complex(t); return 1;
    case OSC_PHYLLO: mo_phyllo(t); return 1;
    case OSC_ROOTD: mo_rootd(t); return 1;
    case OSC_BLOOM: mo_bloom(t); return 1;
    case OSC_CHEBY: mo_cheby(t); return 1;
    case OSC_RCHAOS: mo_rchaos(t); return 1;
    case OSC_DUAL: mo_dual(t); return 1;
    case OSC_ORBFM: mo_orbfm(t); return 1;
    case OSC_ZODIAC: mo_zodiac(t); return 1;
    case OSC_VECTOR: mo_vector(t); return 1;
    case OSC_HFOLD: mo_hfold(t); return 1;
    case OSC_XMOD: mo_xmod(t); return 1;
    case OSC_MODAL: mo_modal(t); return 1;
    case OSC_FRACTAL: mo_fractal(t); return 1;
    case OSC_HYDRO: mo_hydro(t); return 1;
    case OSC_TUBE: mo_tube(t); return 1;
    case OSC_MPULSE: mo_mpulse(t); return 1;
    case OSC_ANIMISTIC: mo_animistic(t); return 1;
    case OSC_TRIPTYCH: mo_triptych(t); return 1;
    case OSC_CASCADE: mo_cascade(t); return 1;
    case OSC_MEDICINE: mo_medicine(t); return 1;
    case OSC_RELIGION: mo_religion(t); return 1;
    case OSC_SERGE_TRIPLEX: mo_serge_triplex(t); return 1;
    case OSC_SERGE_MIRROR: mo_serge_mirror(t); return 1;
    case OSC_SERGE_RUNG: mo_serge_rung(t); return 1;
    case OSC_SERGE_TRIPLE: mo_serge_triple(t); return 1;
    case OSC_SERGE_SLOPE: mo_serge_slope(t); return 1;
    case OSC_SERGE_WAVEMULT: mo_serge_wavemult(t); return 1;
    default: return 0;
    }
}
