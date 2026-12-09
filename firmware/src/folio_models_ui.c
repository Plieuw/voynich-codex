/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the drawings of the seventeen models of v0.1.4 (osc_models.c) and of the FOLD module, each after its
 * own folio; no numbers, every knob a place in the drawing (K1..K4: sys.lvl[0..3]). Main loop only (folio_ui.c).
 * Botanical and rosette folios retain their individual manuscript silhouettes; their depth is formed by the drawing,
 * not by a generic overlay. */

/* a leaf: from (x, y) at angle ang, L long, w its half width (of L, Q15), Q4 */
static void fu_leaf(int32_t x, int32_t y, uint32_t ang, int32_t L, int32_t w, uint16_t c)
{
    int32_t dx = fu_cos(ang, L), dy = fu_sin(ang, L), nx = -dy * w >> 15, ny = dx * w >> 15, u, f;
    int32_t ax = x, ay = y, bx = x, by = y;
    uint16_t wash = fu_green_wash();
    for (f = -3; f <= 3; f++) {                  /* (the green wash: strokes along the leaf, inside its edges) */
        int32_t px = x, py = y;
        for (u = 1; u <= 6; u++) {
            int32_t sn = fu_sin((uint32_t)u * 0x15555555u, 32767) * f / 4;
            int32_t cx = x + dx * u / 6 + (int32_t)((int64_t)nx * sn >> 15), cy = y + dy * u / 6 + (int32_t)((int64_t)ny * sn >> 15);
            cv_aline(px, py, cx, cy, wash);
            px = cx;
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
    int32_t n = 1 + sys.lvl[0] * 5 / 127, k, by = 214, top = 40, lv = fu_lvl(fu_loudest());
    uint32_t step = 0x40000000u + (uint32_t)sys.lvl[2] * 0x00820000u;   /* (90 .. ~180 degrees) */
    fu_ground(by);
    fu_line(120 << 4, by << 4, 120 << 4, top << 4, T_THEME);
    fu_line(121 << 4, by << 4, 121 << 4, top << 4, T_THEME);
    for (k = 0; k < n * 2; k++) {
        uint32_t th = (uint32_t)k * step + t * 150000u;   /* (the plant turns slowly) */
        int32_t y = by - 20 - k * (by - top - 30) / (n * 2), side = fu_cos(th, 32767);
        int32_t L = (44 - k * 2) * (side > 0 ? 64 + sys.lvl[1] / 2 : 191 - sys.lvl[1] / 2) / 128;
        int32_t stir = k ? fu_sin(t * 2600000u + (uint32_t)k * 0x30000000u, sys.lvl[3] * lv / 256 / 6) : 0;
        uint32_t ang = (side > 0 ? 0xF0000000u : 0x90000000u) + (uint32_t)stir * 11930464u;
        int32_t depth = 20000 + (fu_sin(th, 32767) >> 2);   /* (towards or away from us: wider or narrower) */
        fu_leaf(120 << 4, y << 4, ang, (L * (16 + (side < 0 ? -side : side) / 2048)) , depth >> 1,
                fu_sin(th, 32767) > 0 ? T_THEME : T_MID);
    }
    fu_wash(120, top - 8, 5 + lv / 32, 8 + lv / 40, fu_green_wash());
    fu_ellipse(120 << 4, (top - 8) << 4, (5 + lv / 32) << 4, (8 + lv / 40) << 4, 14, lv ? T_ACCENT : T_MID);
    /* The f17v margin carries botanical glosses: a tall initial and uneven
       ink lines, kept outside the living stem so the cone remains legible. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 48 + k * 17;
        int32_t len = 10 + ((sys.lvl[2] + k * 9 + (lv >> 3)) % 13);
        fu_glyph(12, yy, (uint32_t)(k * 5u + 1u), T_MID);
        fu_line(21 << 4, yy << 4, (21 + len) << 4, yy << 4, T_DIM);
        if (k == 1 || k == 3)
            fu_line(21 << 4, (yy + 5) << 4, (21 + len * 2 / 3) << 4, (yy + 5) << 4, T_DIM);
    }
}

/* ROOT DISTORTION (f49r): a great tuber; its roots bend with CURVATURE, the upper and lower ones grow with
 * POS / NEG FOLD, ROOT MOD lets them writhe, SATURATION swells the tuber */
static void mo_rootd(uint32_t t)
{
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
            int32_t bend = sys.lvl[0] * s / 3 + fu_sin(t * 900000u + (uint32_t)k * 0x2C000000u + (uint32_t)s * 0x10000000u,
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
    const voice_t *v = fu_loudest();
    int32_t rings = 1 + sys.lvl[0] * 3 / 127, b = v ? v->bloom : 0, r, k;
    for (r = rings; r >= 1; r--) {
        int32_t np = 5 + r * 2, L = (24 + r * 20) * (10 + (b >> 10) * sys.lvl[1] / 127 + 22) / 48;
        int32_t cone = 21000 + r * 1800 + fu_sin(t * 250000u + (uint32_t)r * 0x18000000u, 1200);
        for (k = 0; k < np; k++) {
            uint32_t a = (uint32_t)k * (0xFFFFFFFFu / (uint32_t)np) + (uint32_t)r * 0x0C000000u + t * 60000u * (uint32_t)r;
            int32_t facing = fu_sin(a, 32767);
            int32_t depth = 22000 + facing * 10000 / 32767;
            int32_t petal = L * depth / 32767;
            int32_t py = 120 + (r - 1) * 2;
            int32_t ox = 120 + ((fu_cos(a, (r * 3) << 4) >> 4) * (32767 - cone) / 32767);
            int32_t oy = py + (fu_sin(a, (r * 2) << 4) >> 4) / 3;
            /* The tiers descend into a narrow living throat; each folio petal keeps its own radial identity. */
            fu_leaf(ox << 4, oy << 4, a, petal * cone / 32767 << 4, 4200 + sys.lvl[2] * 72, r == rings ? T_ACCENT : T_THEME);
        }
    }
    for (r = 1; r <= rings; r++) {
        int32_t y = 120 + r * 12, half = 4 + r * 3;
        fu_line((120 - half) << 4, y << 4, 120 << 4, (y + 10) << 4, T_MID);
        fu_line(120 << 4, (y + 10) << 4, (120 + half) << 4, y << 4, T_MID);
    }
    fu_ellipse(120 << 4, 120 << 4, (6 + sys.lvl[3] / 20) << 4, (6 + sys.lvl[3] / 20) << 4, 16, T_ACCENT);
    /* Marginalia follows this folio's flower: four short manuscript lines,
       each with a gallows-like initial; the ink breathes with the bloom. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 34 + k * 15;
        int32_t len = 9 + ((sys.lvl[1] + k * 5 + (b >> 12)) % 10);
        fu_glyph(11, yy, (uint32_t)(k * 7u + 3u), T_MID);
        fu_line(20 << 4, yy << 4, (20 + len) << 4, yy << 4, T_DIM);
        if (k != 3)
            fu_line(20 << 4, (yy + 5) << 4, (20 + len / 2) << 4, (yy + 5) << 4, T_DIM);
    }
    fu_voice_dots(120 << 4, 120 << 4, 9 << 4, t);
}

/* CHEBYSHEV BLOOM (f53r): eight pairs of leaves up the stem, each a polynomial's weight as the synth makes it
 * (HARMONICS falling off, ODD / EVEN the even ones); FOLD serrates their edges, BLOOM the flower at the top */
static void mo_cheby(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t w = 32767, tilt = 9000 + sys.lvl[0] * 180, n, by = 216, fold = sys.lvl[2] / 16, k;
    fu_ground(by);
    fu_line(120 << 4, by << 4, 120 << 4, 44 << 4, T_THEME);
    for (n = 0; n < 8; n++) {
        int32_t a = (n & 1) ? w * sys.lvl[1] / 127 : w, L = 8 + (a * 46 >> 15), y = by - 18 - n * 19, side;
        w = w * tilt >> 15;
        for (side = 0; side < 2; side++) {
            uint32_t ang = side ? 0x98000000u : 0xE8000000u;
            int32_t dx = fu_cos(ang, L << 4), dy = fu_sin(ang, L << 4), u, px = 120 << 4, py = y << 4;
            for (u = 1; u <= 8; u++) {           /* (a serrated edge: FOLD) */
                int32_t s = fu_sin((uint32_t)u * 0x10000000u, 6 << 4) + ((u & 1) ? fold << 4 : 0);
                int32_t x = (120 << 4) + dx * u / 8 + (side ? s : -s) / 3, yy = (y << 4) + dy * u / 8 - s;
                fu_line(px, py, x, yy, n & 1 ? T_MID : T_THEME);
                px = x;
                py = yy;
            }
            fu_line(120 << 4, y << 4, (120 << 4) + dx, (y << 4) + dy, T_TINT);
        }
    }
    {
        int32_t b = v ? v->bloom : 0, R = 5 + (b >> 12) * sys.lvl[3] / 127 + fu_lvl(v) / 64;
        for (k = 0; k < 8; k++)
            fu_leaf(120 << 4, 40 << 4, (uint32_t)k * 0x20000000u + t * 100000u, (R + 4) << 4, 9000, T_ACCENT);
    }
    /* f53r: an irregular botanical gloss runs alongside the eight leaf pairs. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 34 + k * 14, len = 9 + ((sys.lvl[1] / 5 + k * 7) % 15);
        fu_glyph(218, yy, (uint32_t)(k * 4u + 17u), T_MID);
        fu_line((218 - len) << 4, yy << 4, 216 << 4, yy << 4, T_DIM);
    }
}

/* ROOT CHAOS (f49v): two roots twisting round each other as the two oscillators drive each other; COUPLING draws
 * them together, RATIO their twist, FEEDBACK makes them knot, TAME smooths them */
static void mo_rchaos(uint32_t t)
{
    int32_t i, k, ra = 2 + sys.lvl[1] / 40, cp = sys.lvl[0], fb = sys.lvl[2], tame = sys.lvl[3];
    for (k = 0; k < 2; k++) {
        int32_t px = 0, py = 0;
        for (i = 0; i <= 64; i++) {
            uint32_t th = ((uint32_t)i << 25) + t * 400000u;
            int32_t x = 120 * 16 + fu_sin(th * (uint32_t)(k ? ra : 1) + (uint32_t)k * 0x40000000u, (60 - cp / 4) * 16);
            int32_t y = 30 * 16 + i * 168 * 16 / 64;
            int32_t envelope = 18 + (i < 32 ? i : 64 - i) * 2;
            x = 120 * 16 + (x - 120 * 16) * envelope / 82;
            x += fu_sin(th * 7u + (uint32_t)(fu_sin(th * 3u, fb * 4) * 33554432), (127 - tame) * 16 / 8);
            x += fu_sin(th * (uint32_t)(k ? 1 : ra), cp * 16 / 6);
            if (i)
                fu_line(px, py, x, y, k ? T_ACCENT : T_THEME);
            px = x;
            py = y;
        }
    }
    /* f49v: broken marginal glosses follow the paired roots. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 34 + k * 13, len = 12 + ((fb + k * 11 + tame / 8) % 17);
        fu_glyph(218, yy, (uint32_t)(k * 9u + 4u), T_MID);
        fu_line((218 - len) << 4, yy << 4, 216 << 4, yy << 4, T_DIM);
        if (k == 0 || k == 2) fu_line((218 - len / 2) << 4, (yy + 4) << 4, 216 << 4, (yy + 4) << 4, T_DIM);
    }
    fu_ground(200);
    fu_voice_dots(120 << 4, 200 << 4, 20 << 4, t);
}

/* ASTRA DUAL PHASE (f68r): two orbits, a star on each turning at RATIO to the other; their line the phase crossing.
 * PHASE DISTORTION bends the orbits by their difference, SYNC ticks the outer one, CROSS-PM spins rays off them */
static void mo_dual(uint32_t t)
{
    int32_t k, ppx = 0, ppy = 0, pd = sys.lvl[1] / 8;
    uint32_t a = t * 700000u, b = (uint32_t)((uint64_t)a * (4096u + (uint32_t)sys.lvl[0] * 32u) >> 12), i;
    for (k = 0; k < 2; k++)
        for (i = 0; i <= 64u; i++) {
            uint32_t th = i * 0x04000000u;
            int32_t r = ((k ? 80 : 48) << 4) + fu_sin(th * 2u + (b - a), pd << 4);
            int32_t x = 120 * 16 + fu_cos(th, r), y = 120 * 16 + (fu_sin(th, r) * (k ? 11 : 13) / 16);
            if (i)
                fu_line(ppx, ppy, x, y, k ? T_THEME : T_MID);
            ppx = x;
            ppy = y;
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
    /* f68r: small star-catalogue glosses sit in the upper margin. */
    for (k = 0; k < 3; k++) {
        int32_t yy = 22 + k * 12, len = 13 + ((sys.lvl[3] / 5 + k * 7) % 15);
        fu_glyph(12, yy, (uint32_t)(k * 11u + 2u), T_MID);
        fu_line(22 << 4, yy << 4, (22 + len) << 4, yy << 4, T_DIM);
        fu_dot(22 + len, yy + 4, 1, T_TINT);
    }
    fu_voice_dots(120 << 4, 120 << 4, 104 << 4, t);
}

/* ORBITAL FM (f69r): a sun, a planet on its orbit, a moon round the planet: the moon's loops the RATIO, its distance
 * the INDEX, DRIFT turns the loops, FEEDBACK roughens the path */
static void mo_orbfm(uint32_t t)
{
    int32_t i, ppx = 0, ppy = 0, idx = 6 + sys.lvl[1] * 30 / 127, ratio = 2 + sys.lvl[0] * 10 / 127;
    uint32_t drift = t * (uint32_t)sys.lvl[2] * 4000u;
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
        uint32_t p = t * 500000u;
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
    /* f69r: a planetary gloss sits beside, not over, the orbit. */
    for (i = 0; i < 4; i++) {
        int32_t yy = 26 + i * 13, len = 9 + ((sys.lvl[2] / 4 + i * 5) % 15);
        fu_glyph(12, yy, (uint32_t)(i * 3u + 12u), T_MID);
        fu_line(21 << 4, yy << 4, (21 + len) << 4, yy << 4, T_DIM);
        if (i & 1) fu_line(21 << 4, (yy + 4) << 4, (21 + len / 2) << 4, (yy + 4) << 4, T_DIM);
    }
    fu_voice_dots(120 << 4, 120 << 4, 100 << 4, t);
}

/* ZODIAC RINGMOD (f71r): the wheel of twelve, its eight figures the ratios stepped through (the one sounding lit,
 * as the synth counts); SCALE moves them off the even ring, RING .. AM the centre, SIDEBAND a needle up or down */
static void mo_zodiac(uint32_t t)
{
    uint32_t steps8 = RHYTHM_STEPS[(uint32_t)sys.lvl[2] * 6u / 128u], pos, i;
    const voice_t *v = fu_loudest();
    pos = sys.lvl[2] ? beat_count * steps8 + (uint32_t)(((uint64_t)synth_beat * steps8) >> 32) : 0u;
    pos = (pos + (v ? v->note % 8u : 0u)) & 7u;
    fu_ellipse(120 << 4, 120 << 4, 104 << 4, 104 << 4, 64, T_THEME);
    fu_ellipse(120 << 4, 120 << 4, 92 << 4, 92 << 4, 64, T_TINT);
    for (i = 0; i < 12u; i++) {
        uint32_t th = i * 0x15555555u;
        fu_line(120 * 16 + fu_cos(th, 92 << 4), 120 * 16 + fu_sin(th, 92 << 4), 120 * 16 + fu_cos(th, 104 << 4),
                120 * 16 + fu_sin(th, 104 << 4), T_MID);
    }
    for (i = 0; i < 8u; i++) {
        int32_t off = (int32_t)(fu_hash(i * 97u) % 40u) - 20, r = 70 + off * sys.lvl[0] / 127;
        uint32_t th = i * 0x20000000u + 0xC0000000u;
        int32_t x = 120 * 16 + fu_cos(th, r << 4), y = 120 * 16 + fu_sin(th, r << 4) * 3 / 4;
        uint16_t c = i == pos && v ? T_ACCENT : T_THEME;
        fu_ellipse(x, y, 6 << 4, 6 << 4, 12, c);
        fu_line(x, y + (6 << 4), x, y + (14 << 4), c);          /* (a small figure: head and body) */
        fu_line(x - (5 << 4), y + (9 << 4), x + (5 << 4), y + (9 << 4), c);
    }
    {
        int32_t R = 8 + sys.lvl[1] / 6;
        uint32_t nd = 0x80000000u + (uint32_t)sys.lvl[3] * (0x80000000u / 127u) + 0x40000000u;
        fu_ellipse(120 << 4, 120 << 4, R << 4, R << 4, 20, T_ACCENT);
        fu_line(120 << 4, 120 << 4, 120 * 16 + fu_cos(nd, 40 << 4), 120 * 16 + fu_sin(nd, 40 << 4), T_ACCENT);
    }
    /* f71r: short rubric marks register the twelve divisions of the wheel. */
    for (i = 0; i < 6u; i++) {
        uint32_t th = i * 0x15555555u + 0x95555555u;
        int32_t x = 120 + fu_cos(th, 108 << 4) / 16, y = 120 + fu_sin(th, 108 << 4) / 16;
        fu_line(x << 4, y << 4, (x + (i & 1u ? 5 : -5)) << 4, (y - 3) << 4, T_TINT);
    }
    /* f71r: the wheel's marginal list is arranged in six short entries. */
    for (i = 0; i < 3u; i++) {
        int32_t yy = 26 + (int32_t)i * 15, len = 10 + ((sys.lvl[0] / 5 + i * 7) % 14);
        fu_glyph(12, yy, i * 9u + 16u, T_MID);
        fu_line(22 << 4, yy << 4, (22 + len) << 4, yy << 4, T_DIM);
        fu_line(22 << 4, (yy + 5) << 4, (22 + len / 2) << 4, (yy + 5) << 4, T_DIM);
    }
    (void)t;
}

/* VECTOR PHASE TERRAIN (f68v3): the terrain as rows of a wave over a wave, TERRAIN its frequency, MOTION its swell;
 * a point travels it on an orbit (ORBIT its width, RATIO its figure) */
static void mo_vector(uint32_t t)
{
    int32_t row, i, g = 2 + sys.lvl[1] / 24, ratio = 1 + sys.lvl[0] / 32;
    uint32_t mot = t * (uint32_t)(50000 + sys.lvl[3] * 6000);
    for (row = 0; row < 11; row++) {
        int32_t ppx = 0, ppy = 0, y0 = 30 + row * 18;
        int32_t span = 34 + row * 17;
        for (i = 0; i <= 40; i++) {
            int32_t x = 120 - span + i * (2 * span) / 40, inner = fu_sin((uint32_t)row * (uint32_t)g * 0x0C000000u + mot, 32767);
            int32_t y = y0 * 16 + fu_sin((uint32_t)i * (uint32_t)g * 0x03000000u + (uint32_t)inner * 32768u, 7 << 4);
            if (i)
                fu_line(ppx, ppy, x << 4, y, row & 1 ? T_MID : T_THEME);
            ppx = x << 4;
            ppy = y;
        }
    }
    {
        uint32_t p = t * 600000u;
        int32_t w = 30 + sys.lvl[2] * 70 / 127;
        int32_t x = 120 * 16 + fu_sin(p, w << 4), y = 120 * 16 + fu_sin(p * (uint32_t)ratio + 0x40000000u, w << 4);
        fu_ellipse(x, y, 7 << 4, 7 << 4, 14, T_ACCENT);
        fu_dot(x >> 4, y >> 4, 2 + fu_lvl(fu_loudest()) / 80, T_ACCENT);
    }
    /* f68v3: a stepped marginal hand echoes the wave terrain. */
    for (row = 0; row < 4; row++) {
        int32_t yy = 24 + row * 12, len = 10 + ((sys.lvl[1] + row * 8) % 16);
        fu_glyph(218, yy, (uint32_t)(row * 4u + 6u), T_MID);
        fu_line((218 - len) << 4, yy << 4, 216 << 4, yy << 4, T_DIM);
    }
}

/* ROSETTA HARMONIC FOLD (the middle rosette): sixteen petals, the partials, their length each one's amplitude folded
 * (FOLD), turned by its PHASE OFFSET, SYMMETRY the even ones; REFOLD the rim folding round them */
static void mo_hfold(uint32_t t)
{
    int32_t n, k3 = sys.lvl[2], i, ppx = 0, ppy = 0, lv = fu_lvl(fu_loudest());
    int32_t g = 256 + sys.lvl[0] * 24;
    for (n = 0; n < 16; n++) {
        int32_t a = 32767 / (n + 1) * ((n & 1) ? k3 : 127 - k3 / 2) / 127, f = pf_sine(a, g);
        int32_t L = 18 + ((f < 0 ? -f : f) * 58 >> 15);
        uint32_t th = (uint32_t)n * 0x10000000u + (uint32_t)(n * n) * (uint32_t)sys.lvl[1] * 8388607u;
        int32_t depth = 23000 + fu_sin(th, 9000), petal = L * depth / 32767;
        fu_leaf(120 << 4, 120 << 4, th, petal << 4, 3800, f < 0 ? T_MID : T_THEME);
    }
    for (i = 0; i <= 96; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 96u);
        int32_t r = (90 << 4) + (pf_sine(fu_sin(th * 16u + t * 300000u, 20000), 256 + sys.lvl[3] * 16) * (6 + lv / 32) >> 11);
        int32_t x = 120 * 16 + fu_cos(th, r), y = 120 * 16 + fu_sin(th, r);
        if (i)
            fu_line(ppx, ppy, x, y, T_ACCENT);
        ppx = x;
        ppy = y;
    }
    fu_ellipse(120 << 4, 120 << 4, 10 << 4, 10 << 4, 16, T_ACCENT);
    /* f57v: the harmonic petals carry a small indexed manuscript gloss. */
    for (n = 0; n < 3; n++) {
        int32_t yy = 24 + n * 14, len = 10 + ((sys.lvl[1] / 5 + n * 8) % 15);
        fu_glyph(218, yy, (uint32_t)(n * 7u + 13u), T_MID);
        fu_line((218 - len) << 4, yy << 4, 216 << 4, yy << 4, T_DIM);
    }
    /* the central rosette receives tiny rubric strokes between petals */
    for (i = 0; i < 8; i++) {
        uint32_t th = (uint32_t)i * 0x20000000u + 0x10000000u;
        int32_t x = 120 + fu_cos(th, 98 << 4) / 16, y = 120 + fu_sin(th, 98 << 4) / 16;
        fu_line(x << 4, y << 4, (x + fu_cos(th, 5 << 4) / 16) << 4,
                (y + fu_sin(th, 5 << 4) / 16) << 4, T_TINT);
    }
}

/* ROSETTA CROSS-MOD (the eight round the middle): the voices as medallions, every two joined; CROSS-PM lights the
 * joins, FEEDBACK a spiral in each, SPREAD places them further apart, TONE their inner rings */
static void mo_xmod(uint32_t t)
{
    int32_t k, j, sp = 70 + sys.lvl[2] / 4;
    int32_t X[8], Y[8];
    for (k = 0; k < 8; k++) {
        uint32_t th = (uint32_t)k * 0x20000000u + t * 80000u;
        X[k] = 120 * 16 + fu_cos(th, sp << 4);
        Y[k] = 120 * 16 + fu_sin(th, sp << 4) * 3 / 4;
    }
    for (k = 0; k < 8; k++)
        for (j = k + 1; j < 8; j++)
            if (voice[k].stage != ST_OFF && voice[j].stage != ST_OFF)
                fu_line(X[k], Y[k], X[j], Y[j], sys.lvl[0] > 64 ? T_ACCENT : T_MID);
            else if (j == k + 1 || (k == 0 && j == 7))
                fu_line(X[k], Y[k], X[j], Y[j], T_TINT);
    /* f68v2: rubric strokes sit between the medallion ring and the page edge. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 24 + k * 13, len = 9 + ((sys.lvl[2] / 5 + k * 6) % 15);
        fu_glyph(12, yy, (uint32_t)(k * 8u + 3u), T_MID);
        fu_line(21 << 4, yy << 4, (21 + len) << 4, yy << 4, T_DIM);
    }
    for (k = 0; k < 8; k++) {
        int32_t on = voice[k].stage != ST_OFF, i, ppx = X[k], ppy = Y[k];
        fu_ellipse(X[k], Y[k], 18 << 4, 18 << 4, 20, on ? T_THEME : T_DIM);
        fu_ellipse(X[k], Y[k], (4 + sys.lvl[3] / 12) << 4, (4 + sys.lvl[3] / 12) << 4, 12, on ? T_MID : T_DIM);
        if (on)
            for (i = 1; i <= 16; i++) {          /* (the feedback: a spiral) */
                uint32_t th = (uint32_t)i * (uint32_t)(sys.lvl[1] + 20) * 0x00C00000u + t * 2000000u;
                int32_t r = i * 16 * 16 / 16;
                int32_t x = X[k] + fu_cos(th, r), y = Y[k] + fu_sin(th, r);
                fu_line(ppx, ppy, x, y, T_ACCENT);
                ppx = x;
                ppy = y;
            }
    }
    fu_ellipse(120 << 4, 120 << 4, 22 << 4, 22 << 4, 24, T_ACCENT);
    /* f68v2: four glosses index the linked voice medallions. */
    for (k = 0; k < 4; k++) {
        int32_t yy = 22 + k * 13, len = 10 + ((sys.lvl[0] / 6 + k * 7) % 14);
        fu_glyph(12, yy, (uint32_t)(k * 6u + 5u), T_MID);
        fu_line(22 << 4, yy << 4, (22 + len) << 4, yy << 4, T_DIM);
    }
}

/* MODAL ARCHITECTURE (the towers): eight towers, their heights the modes as the synth sets them (STRUCTURE: harmonic,
 * bar, bell), rings round their tops ringing with the modes; COUPLING bridges, DECAY their glow, EXCITATION the
 * ground they are struck from */
static void mo_modal(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t st = sys.lvl[0] * 2, from = st < 128 ? 0 : 1, f = st < 128 ? st * 2 : (st - 128) * 2, n, by = 210;
    int32_t tx[8], ty[8];
    for (n = 0; n < 8; n++) {
        int32_t r = MODAL_R[from][n] + ((MODAL_R[from + 1][n] - MODAL_R[from][n]) * f >> 8);   /* x 256 */
        int32_t h = 20 + r * 150 / 8159 + (r < 2048 ? r / 40 : 0);
        int32_t x = 120 + (22 + n * 28 - 120) * (by - h / 3) / by, e = 0;
        if (v) {
            e = v->ms[2 * n] >> 14;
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
            int32_t y = (24 << 4) + fu_sin((uint32_t)n * 0x20000000u + t * 1500000u, 8 << 4);
            if (n)
                fu_line(px, py, x, y, T_ACCENT);
            px = x;
            py = y;
        }
        phase = (int32_t)((t >> 3) & 7u);
        px = (22 + phase * 28) << 4;
        py = (24 << 4) + fu_sin((uint32_t)phase * 0x20000000u + t * 1500000u, 8 << 4);
        if (energy)
            fu_ellipse(px, py, (2 + energy) << 4, (2 + energy) << 4, 14, T_ACCENT);
        else
            fu_ellipse(px, py, 2 << 4, 2 << 4, 10, T_MID);
    }
    /* f72r: a small line of notation floats above the resonator towers. */
    for (n = 0; n < 3; n++) {
        int32_t yy = 20 + n * 12, len = 12 + ((sys.lvl[1] / 6 + n * 9) % 17);
        fu_glyph(12, yy, (uint32_t)(n * 7u + 10u), T_MID);
        fu_line(22 << 4, yy << 4, (22 + len) << 4, yy << 4, T_DIM);
    }
    for (n = 0; n < 240; n += 6)                 /* the ground: struck harder, jagged */
        fu_line(n << 4, (by << 4) + fu_sin((uint32_t)n * 0x09000000u + t * 3000u, sys.lvl[3] / 8 << 4), (n + 6) << 4,
                (by << 4) + fu_sin((uint32_t)(n + 6) * 0x09000000u + t * 3000u, sys.lvl[3] / 8 << 4), T_MID);
}

/* FRACTAL PHASE (f86v): circles in circles, DEPTH the levels, SCALE the step between them, AMOUNT how far each
 * pushes its children out of round, EVOLVE their slow turning */
static void fu_fractal(int32_t cx, int32_t cy, int32_t r, int32_t lvl, uint32_t rot, uint32_t t)
{
    int32_t k, sc = sys.lvl[3] < 43 ? 128 : sys.lvl[3] < 86 ? 158 : 85;   /* (the children's radius x 1/256) */
    fu_ellipse(cx, cy, r + fu_sin(rot * 3u, r * sys.lvl[1] / 512), r, r > 160 ? 28 : 14, lvl ? T_THEME : T_MID);
    if (lvl <= 0 || r < 48)
        return;
    for (k = 0; k < 6; k++) {
        uint32_t a = (uint32_t)k * 0x2AAAAAAAu + rot;
        int32_t rr = r * sc >> 8;
        fu_fractal(cx + fu_cos(a, r - rr / 2), cy + fu_sin(a, r - rr / 2), rr / 2, lvl - 1, rot * 2u + t * 1000u, t);
    }
}
static void mo_fractal(uint32_t t)
{
    int32_t depth = 1 + sys.lvl[0] * 2 / 127;
    fu_fractal(120 << 4, 120 << 4, 96 << 4, depth, t * (uint32_t)(20000 + sys.lvl[2] * 3000), t);
    fu_voice_dots(120 << 4, 120 << 4, 104 << 4, t);
    /* f86v: recursive circles are indexed by a short vertical gloss. */
    {
        int32_t k;
        for (k = 0; k < 4; k++) {
            int32_t yy = 28 + k * 14, len = 8 + ((sys.lvl[0] + k * 9) % 15);
            fu_glyph(12, yy, (uint32_t)(k * 7u + 8u), T_MID);
            fu_line(21 << 4, yy << 4, (21 + len) << 4, yy << 4, T_DIM);
        }
    }
}

/* HYDROPHONE (f76v): a pool, its water: PRESSURE the bubbles rising, RESONANCE the rings on the surface, FLUID how it
 * moves, COUPLING the tube to a second pool; the figures in it the voices */
static void mo_hydro(uint32_t t)
{
    int32_t i, k, R = 30 + sys.lvl[1] / 6, ppx = 0, ppy = 0, w = 1 + sys.lvl[3] / 24;
    fu_wash(96, 130, 76, 40, fu_water_wash());
    fu_wash(206, 66, 26, 14, fu_water_wash());
    /* The quiet margin keeps the folio's own manuscript notation: a narrow
       marginal column, not a control overlay. Its ink breathes with pressure. */
    for (k = 0; k < 5; k++) {
        int32_t yy = 26 + k * 17;
        int32_t len = 8 + ((k * 7 + sys.lvl[0] / 9) % 8);
        fu_line(12 << 4, yy << 4, (12 + len) << 4, yy << 4, T_DIM);
        fu_glyph(13, yy + 2, (uint32_t)(k * 5 + 9), T_MID);
        if ((k & 1) == 0)
            fu_line(12 << 4, (yy + 11) << 4, (12 + len / 2) << 4, (yy + 11) << 4, T_DIM);
    }
    fu_ellipse(96 << 4, 130 << 4, 76 << 4, 40 << 4, 40, T_THEME);
    fu_ellipse(206 << 4, 66 << 4, 26 << 4, 14 << 4, 20, T_THEME);
    {
        int32_t px = 150 << 4, pu = 0, pl = 0;
        for (i = 0; i <= 12; i++) {             /* the connecting channel bends with the water, then narrows into its pool */
            int32_t x = 150 + i * 3, y = 104 - i * 28 / 12;
            int32_t swell = fu_sin((uint32_t)i * 0x15555555u + t * (uint32_t)(90000 + sys.lvl[2] * 18000), 2 + sys.lvl[2] / 24);
            int32_t half = 1 + w * (12 - i) / 12;
            int32_t cy = (y << 4) + (swell << 4);
            int32_t up = cy - (half << 4), lo = cy + (half << 4);
            if (i) {
                fu_line(px, pu, x << 4, up, T_MID);
                fu_line(px, pl, x << 4, lo, T_MID);
            }
            px = x << 4;
            pu = up;
            pl = lo;
        }
    }
    for (i = 0; i <= 40; i++) {                  /* the surface */
        int32_t x = 24 + i * 144 / 40;
        int32_t edge = i < 20 ? i : 40 - i;
        int32_t amp = (2 + sys.lvl[2] / 30) * (12 + edge * 2) / 52;
        int32_t y = 118 * 16 + fu_sin((uint32_t)i * 0x0A000000u + t * (uint32_t)(200000 + sys.lvl[2] * 30000), amp << 4);
        if (i)
            fu_line(ppx, ppy, x << 4, y, T_ACCENT);
        ppx = x << 4;
        ppy = y;
    }
    for (k = 1; k <= 1 + sys.lvl[1] / 32; k++)
        fu_ellipse(96 << 4, 130 << 4, (R * k / 3) << 4, (R * k / 6) << 4, 24, T_TINT);
    for (k = 0; k < 2 + sys.lvl[0] / 10; k++) { /* the bubbles */
        uint32_t h = fu_hash((uint32_t)k * 131u);
        int32_t x = 40 + (int32_t)(h % 110u), y = 160 - (int32_t)((t / (8u + h % 8u) + h) % 40u);
        fu_ellipse(x << 4, y << 4, 2 << 4, 2 << 4, 8, T_MID);
    }
    for (k = 0; k < (int32_t)NVOICE; k++)
        if (voice[k].stage != ST_OFF) {
            int32_t x = 50 + k * 13, y = 126;
            fu_ellipse(x << 4, y << 4, 4 << 4, 4 << 4, 10, T_ACCENT);
            fu_line(x << 4, (y + 4) << 4, x << 4, (y + 4 + (voice[k].env >> 20)) << 4, T_ACCENT);
        }
}

/* TUBE NETWORK (f82v): three tubes winding from one pool to another, TUBE LENGTHS their windings; COUPLING the
 * joins between them, REFLECTION drops running back and forth, EXCITATION the source pool's level */
static void mo_tube(uint32_t t)
{
    int32_t k, i;
    fu_wash(30, 120, 22, 30 + sys.lvl[3] / 10, fu_water_wash());
    fu_wash(212, 120, 22, 30, fu_water_wash());
    fu_ellipse(30 << 4, 120 << 4, 22 << 4, (30 + sys.lvl[3] / 10) << 4, 24, T_ACCENT);
    fu_ellipse(212 << 4, 120 << 4, 22 << 4, 30 << 4, 24, T_THEME);
    for (k = 0; k < 3; k++) {
        int32_t wind = 1 + k + sys.lvl[0] * (k + 1) / 64, ppx = 52 << 4, ppy = (96 + k * 24) << 4;
        for (i = 1; i <= 48; i++) {
            int32_t u = i * 138 / 48;
            int32_t x = (52 + u) << 4, y = ((96 + k * 24) << 4) + fu_sin((uint32_t)i * (uint32_t)wind * 0x05555555u,
                                                                                  (10 + k * 4) << 4);
            int32_t half = 7 + (24 * (48 - i) / 48) + (sys.lvl[3] * i * (48 - i) / (127 * 96));
            fu_line(ppx, ppy - half * 16, x, y - half * 16, T_THEME);
            fu_line(ppx, ppy + half * 16, x, y + half * 16, T_THEME);
            ppx = x;
            ppy = y;
        }
        {   /* a drop running along it, back and forth (REFLECTION: how far it comes back) */
            uint32_t p = t * (uint32_t)(400000 + k * 130000);
            int32_t u = fu_sin(p, 24 * (64 + sys.lvl[2] / 2) / 128) + 24, x = (52 + u * 138 / 48) << 4;
            int32_t y = ((96 + k * 24) << 4) + fu_sin((uint32_t)u * (uint32_t)wind * 0x05555555u, (10 + k * 4) << 4);
            fu_dot(x >> 4, y >> 4, 2, T_ACCENT);
        }
    }
    for (i = 1; i <= sys.lvl[1] / 25; i++) {     /* the joins */
        int32_t x = 52 + i * 138 / 6;
        fu_line(x << 4, 100 << 4, x << 4, 140 << 4, T_MID);
    }
    /* f82v: three uneven glosses correspond to the three winding tubes. */
    for (i = 0; i < 3; i++) {
        int32_t yy = 48 + i * 22, len = 11 + ((sys.lvl[0] / 5 + i * 8) % 17);
        fu_glyph(12, yy, (uint32_t)(i * 9u + 3u), T_MID);
        fu_line(22 << 4, yy << 4, (22 + len) << 4, yy << 4, T_DIM);
        fu_line(22 << 4, (yy + 5) << 4, (22 + len / 2) << 4, (yy + 5) << 4, T_DIM);
    }
    fu_voice_dots(30 << 4, 120 << 4, 12 << 4, t);
}

/* MERIDIAN PULSE (f68v3): a figure of eight; two lights travel its loops (the orbit as the synth runs it); where they
 * cross the middle a pulse flashes and rings out (RESONANCE: the rings), PULSE its strength, PHASE the second light */
static void mo_mpulse(uint32_t t)
{
    const voice_t *v = fu_loudest();
    int32_t i, ppx = 0, ppy = 0, ring = v && v->ms[6] > 0;
    uint32_t pc = v ? v->pc : t * 400000u;
    for (i = 0; i <= 96; i++) {
        uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 96u);
        int32_t x = 120 * 16 + fu_sin(th, 96 << 4), y = 120 * 16 + fu_sin(th * 2u, 46 << 4) * 3 / 4;
        if (i)
            fu_line(ppx, ppy, x, y, T_THEME);
        ppx = x;
        ppy = y;
    }
    fu_dot((120 * 16 + fu_sin(pc, 96 << 4)) >> 4, (120 * 16 + fu_sin(pc * 2u, 46 << 4) * 3 / 4) >> 4, 4, T_ACCENT);
    {
        uint32_t p2 = pc + (uint32_t)sys.lvl[3] * (0x80000000u / 127u);
        fu_dot((120 * 16 + fu_sin(p2, 96 << 4)) >> 4, (120 * 16 + fu_sin(p2 * 2u, 46 << 4) * 3 / 4) >> 4, 3, T_MID);
    }
    for (i = 1; i <= 1 + sys.lvl[2] / 32; i++)
        fu_ellipse(120 << 4, 120 << 4, (i * 8 + (ring ? sys.lvl[1] / 16 : 0)) << 4, (i * 8) << 4, 20,
                   ring ? T_ACCENT : T_TINT);
    /* f68v3: the figure-eight's crossing receives a two-line phase gloss. */
    fu_glyph(12, 24, 19u, T_MID);
    fu_line(22 << 4, 24 << 4, (34 + sys.lvl[3] / 8) << 4, 24 << 4, T_DIM);
    fu_glyph(12, 38, 27u, T_MID);
    fu_line(22 << 4, 38 << 4, (30 + sys.lvl[0] / 6) << 4, 38 << 4, T_DIM);
    fu_voice_dots(120 << 4, 120 << 4, 108 << 4, t);
}

/* VOYNICH COMPLEX: two circles overlapping (A and B), each its wave; the lens between them the matrix's output.
 * RATIO B's wave, MOD the arrows between them, FOLD the waves folded, MATRIX the seven seals below, one lit */
static void mo_complex(uint32_t t)
{
    int32_t k, i, g = 256 + sys.lvl[2] * 20, ratio = 1 + sys.lvl[0] / 24, m = sys.lvl[3] * 6 / 127;
    for (k = 0; k < 2; k++) {
        int32_t cx = k ? 150 : 90, ppx = 0, ppy = 0;
        fu_ellipse(cx << 4, 104 << 4, 54 << 4, 54 << 4, 40, T_THEME);
        for (i = 0; i <= 32; i++) {
            uint32_t ph = (uint32_t)i * 0x08000000u * (uint32_t)(k ? ratio : 1) + t * 400000u;
            int32_t x = (cx - 36 + i * 72 / 32) << 4, y = (104 << 4) + (pf_sine(sine_at(ph), g) * (16 << 4) >> 15);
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
    for (k = 0; k < 7; k++) {                    /* the seven outputs */
        uint32_t th = 0x20000000u + (uint32_t)k * 0x0AAAAAAAu;
        int32_t x = 120 * 16 + fu_cos(th, 92 << 4), y = 110 * 16 + fu_sin(th, 92 << 4) / 2 + (60 << 4);
        fu_ellipse(x, y, 6 << 4, 6 << 4, 12, k == m ? T_ACCENT : T_TINT);
        if (k == m)
            fu_dot(x >> 4, y >> 4, 2, T_ACCENT);
    }
    /* f113r: twin marginal columns echo the two interacting oscillators. */
    for (k = 0; k < 3; k++) {
        int32_t yy = 28 + k * 15, len = 9 + ((sys.lvl[1] / 4 + k * 7) % 14);
        fu_glyph(12, yy, (uint32_t)(k * 5u + 14u), T_MID);
        fu_line(21 << 4, yy << 4, (21 + len) << 4, yy << 4, T_DIM);
        fu_glyph(218, yy + 3, (uint32_t)(k * 7u + 22u), T_MID);
        fu_line((218 - len) << 4, (yy + 3) << 4, 216 << 4, (yy + 3) << 4, T_DIM);
    }
    fu_voice_dots(120 << 4, 104 << 4, 20 << 4, t);
}

/* the FOLD module (EDIT): the fold's curve as a vine across a frame; the wave going in below, the folded one above.
 * TYPE the curve, DRIVE how often it turns back, BIAS shifts it, MIX between the straight line and the curve */
static void mod_fold(uint32_t t)
{
    uint32_t type = (sys.fold[0] & 127u) * 11u / 128u, i;
    int32_t g = 256 + (int32_t)(sys.fold[1] & 127u) * 28, bias = ((int32_t)(sys.fold[2] & 127u) - 64) * 512;
    int32_t mix = (int32_t)(sys.fold[3] & 127u) * 258, ppx = 0, ppy = 0, x0 = 0, qx = 0, qy = 0;
    fu_ellipse(120 << 4, 120 << 4, 110 << 4, 110 << 4, 64, T_TINT);
    fu_line(30 << 4, 120 << 4, 210 << 4, 120 << 4, T_DIM);
    fu_line(120 << 4, 30 << 4, 120 << 4, 210 << 4, T_DIM);
    for (i = 0; i <= 64u; i++) {                 /* the curve: in (across) to out (up) */
        int32_t x = -32767 + (int32_t)i * 1023 + (int32_t)(sys.fold[3] >> 7), y;   /* (the volatile read keeps the
                                * compiler from folding x = -32767 into a constant in the ROM's range: build.py) */
        y = type ? pf_fold(type, x, g, bias, fu_sin(t * 500000u, 20000), 0, &x0) : x;
        y = x + (int32_t)((int64_t)(clamp(y, -32767, 32767) - x) * mix >> 15);
        {
            int32_t px = (120 << 4) + x * (85 << 4) / 32767, py = (120 << 4) - y * (85 << 4) / 32767;
            if (i)
                fu_line(ppx, ppy, px, py, type ? T_ACCENT : T_MID);
            if (i && i % 8u == 0u && type)       /* (leaves on the vine where it turns) */
                fu_leaf(px, py, (uint32_t)i * 0x26000000u, 10 << 4, 9000, T_THEME);
            ppx = px;
            ppy = py;
        }
    }
    for (i = 0; i <= 48u; i++) {                 /* a wave in, below; folded, above */
        uint32_t ph = i * 0x05555555u + t * 300000u;
        int32_t x = sine_at(ph), y = type ? pf_fold(type, x, g, bias, 0, 0, &x0) : x;
        int32_t px = (40 + (int32_t)i * 160 / 48) << 4, py = (214 << 4) - (x * (8 << 4) >> 15);
        y = x + (int32_t)((int64_t)(clamp(y, -32767, 32767) - x) * mix >> 15);
        if (i)
            fu_line(qx, qy, px, py, T_MID);
        fu_line(px, (26 << 4) - (y * (8 << 4) >> 15), px + (3 << 4), (26 << 4) - (y * (8 << 4) >> 15), T_THEME);
        qx = px;
        qy = py;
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
    int32_t k, lv = fu_lvl(fu_loudest()), flow = fi_k(0), press = fi_k(1), mode = fi_k(2) * 2 / 64, sw = fi_k(3) * lv / 256;
    fu_line(10 << 4, 40 << 4, 70 << 4, 80 << 4, T_THEME);   /* the stream */
    fu_line(10 << 4, 52 << 4, 64 << 4, 90 << 4, T_THEME);
    for (k = 0; k < 6; k++) {                    /* (drops moving down it, as fast as the flow) */
        uint32_t p = (t * (uint32_t)(4 + flow) / 8u + (uint32_t)k * 40u) % 240u;
        int32_t u = (int32_t)p / 4;
        fu_dot(12 + u, 46 + u * 2 / 3 + sw / 16, 2, T_ACCENT);
    }
    fu_wash(90, 110, 50, 26, fu_water_wash());
    fu_wash(170, 150, 50, 26, fu_water_wash());
    fu_ellipse(90 << 4, 110 << 4, 50 << 4, 26 << 4, 40, T_THEME);
    fu_ellipse(170 << 4, 150 << 4, 50 << 4, 26 << 4, 40, T_THEME);
    fu_line(134 << 4, 118 << 4, 128 << 4, 140 << 4, T_MID);
    fu_water(48, 132, 106, 1 + flow / 40, 300000u + (uint32_t)flow * 30000u, t, T_ACCENT);
    fu_water(128, 212, 146, 1 + flow / 40, 330000u + (uint32_t)flow * 30000u, t, T_ACCENT);
    for (k = 1; k <= press / 26; k++) {          /* the pressure: rings (at the top they sing: they move) */
        int32_t sing = press > 110 ? fu_sin(t * 4000000u + (uint32_t)k * 0x30000000u, 3 << 4) : 0;
        fu_ellipse(90 << 4, 112 << 4, (k * 8 << 4) + sing, (k * 4 << 4) + sing / 2, 24, k & 1 ? T_MID : T_TINT);
        fu_ellipse(170 << 4, 152 << 4, (k * 8 << 4) + sing, (k * 4 << 4) + sing / 2, 24, k & 1 ? T_MID : T_TINT);
    }
    for (k = 0; k < 3; k++) {                    /* the three outlets: low, band, high; the one open runs */
        int32_t x = 150 + k * 30, on = k == (mode > 2 ? 2 : mode);
        fu_line(x << 4, 174 << 4, (x + 6) << 4, 214 << 4, on ? T_ACCENT : T_DIM);
        fu_line((x + 8) << 4, 174 << 4, (x + 14) << 4, 214 << 4, on ? T_ACCENT : T_DIM);
        if (on)
            fu_water(x + 2, x + 12, 206 - (int32_t)(t / 40u % 30u), 1, 900000u, t, T_ACCENT);
    }
}
/* PIPE (f79r): two pipes, their lengths the TUNE (a fifth apart), joined at crossings (COUPLING), drops running and
 * coming back (FEEDBACK), darker with DAMP */
static void fw_pipe(uint32_t t)
{
    int32_t k, len = 60 + fi_k(0) * 120 / 127, fb = fi_k(1) - 64, cp = fi_k(2) / 26;
    for (k = 0; k < 2; k++) {
        int32_t L = k ? len * 2 / 3 : len, y = 80 + k * 70, x0 = 120 - L / 2;
        fu_line(x0 << 4, (y - 8) << 4, (x0 + L) << 4, (y - 8) << 4, T_THEME);
        fu_line(x0 << 4, (y + 8) << 4, (x0 + L) << 4, (y + 8) << 4, T_THEME);
        fu_ellipse(x0 << 4, y << 4, 5 << 4, 9 << 4, 12, T_MID);
        fu_ellipse((x0 + L) << 4, y << 4, 5 << 4, 9 << 4, 12, T_MID);
        {   /* a drop going back and forth: further the more FEEDBACK (below 64: it turns over) */
            int32_t u = fu_sin(t * (uint32_t)(700000 + k * 300000), L / 2 * (fb < 0 ? -fb : fb) / 64);
            fu_dot(120 + u, y + (fb < 0 ? fu_sin(t * 3000000u, 4 << 4) >> 4 : 0), 3, fi_k(3) > 64 ? T_MID : T_ACCENT);
        }
    }
    for (k = 1; k <= cp; k++) {                  /* the crossings */
        int32_t x = 120 - len / 3 + k * len * 2 / 3 / (cp + 1);
        fu_line(x << 4, 88 << 4, x << 4, 142 << 4, T_MID);
        fu_line((x + 6) << 4, 88 << 4, (x + 6) << 4, 142 << 4, T_MID);
    }
    fu_voice_dots(120 << 4, 200 << 4, 16 << 4, t);
}
/* CASCADE (f76v): four reservoirs stepping down; how many run the ORDER, each one's water level its cutoff
 * (SPREAD sets them apart), ENV raises the water with the voices */
static void fw_cascade(uint32_t t)
{
    int32_t k, ord = 1 + fi_k(3) * 3 / 127, lv = fu_lvl(fu_loudest()) * fi_k(2) / 127;
    for (k = 0; k < 4; k++) {
        int32_t x = 20 + k * 52, y = 50 + k * 40, on = k < ord;
        int32_t lvl = clamp(4 + fi_k(0) / 6 + k * fi_k(1) / 32 + lv / 20, 2, 28);
        fu_line(x << 4, y << 4, x << 4, (y + 30) << 4, on ? T_THEME : T_DIM);
        fu_line(x << 4, (y + 30) << 4, (x + 44) << 4, (y + 30) << 4, on ? T_THEME : T_DIM);
        fu_line((x + 44) << 4, (y + 30) << 4, (x + 44) << 4, y << 4, on ? T_THEME : T_DIM);
        if (on) {
            cv_rect(x + 1, y + 30 - lvl, 43, lvl, fu_water_wash());
            fu_water(x + 2, x + 42, y + 30 - lvl, 1, 500000u + (uint32_t)k * 100000u, t, T_ACCENT);
            if (k + 1 < ord) {                   /* the fall into the next */
                int32_t yy = y + 30 - lvl;
                fu_line((x + 44) << 4, yy << 4, (x + 52) << 4, (yy + 20) << 4, T_MID);
                fu_dot(x + 46 + (int32_t)(t / 30u % 6u), yy + (int32_t)(t / 30u % 6u) * 3, 1, T_ACCENT);
            }
        }
    }
}
/* FORMANT (f75v): a curved organic shape, its three bulges the formants (where VOWEL and SIZE put them), MOTION
 * makes them wander, Q how sharp; a figure in it */
static void fw_formant(uint32_t t)
{
    int32_t x, j, ppx = 0, ppy = 0, pos = fi_k(0) * 4 * 256 / 127 + fu_sin(t * (uint32_t)(20000 + fi_k(2) * 6000), fi_k(2) * 2);
    int32_t i0, fr, sz = 154 + fi_k(1) * 256 / 127, w = 40 - fi_k(3) / 4, hx[3];
    pos = clamp(pos, 0, 4 * 256 - 1);
    i0 = pos >> 8;
    fr = pos & 255;
    for (j = 0; j < 3; j++) {
        int32_t hz = VOWEL[i0][j] + ((VOWEL[i0 + 1 < 5 ? i0 + 1 : 4][j] - VOWEL[i0][j]) * fr >> 8);
        hx[j] = 20 + clamp(hz * sz / 256, 100, 4800) * 200 / 4800;   /* (where along the shape) */
    }
    for (x = 20; x <= 220; x += 4) {             /* the shape: three bulges */
        int32_t y = 170, d;
        for (j = 0; j < 3; j++) {
            d = x - hx[j];
            if (d < 0)
                d = -d;
            if (d < w)
                y -= (110 - j * 30) * (w - d) * (w - d) / (w * w);
        }
        if (x > 20)
            fu_line(ppx, ppy, x << 4, y << 4, T_ACCENT);
        ppx = x << 4;
        ppy = y << 4;
    }
    fu_line(20 << 4, 170 << 4, 220 << 4, 170 << 4, T_THEME);
    for (j = 0; j < 3; j++)
        fu_ellipse(hx[j] << 4, (176 + 8) << 4, 4 << 4, 4 << 4, 10, T_MID);
    fu_voice_dots(120 << 4, 200 << 4, 20 << 4, t);
}
/* COLLECTIVE (f84r): one great pool, a figure for each voice, each with the rings of its resonance; the rings reach
 * each other with COUPLING, MIX the water's level */
static void fw_collective(uint32_t t)
{
    int32_t k, lvl = 120 - fi_k(3) / 6, R = 3 + fi_k(1) / 16;
    fu_wash(120, 130, 108, 64, fu_water_wash());
    fu_ellipse(120 << 4, 130 << 4, 108 << 4, 64 << 4, 64, T_THEME);
    fu_water(18, 222, lvl, 1, 400000u, t, T_ACCENT);
    for (k = 0; k < (int32_t)NVOICE; k++) {
        int32_t x = 40 + k * 23, y = 136 + (k & 1) * 16, on = voice[k].stage != ST_OFF, r;
        fu_ellipse(x << 4, (y - 10) << 4, 4 << 4, 4 << 4, 10, on ? T_ACCENT : T_DIM);
        fu_line(x << 4, (y - 6) << 4, x << 4, (y + 8) << 4, on ? T_ACCENT : T_DIM);
        if (on)
            for (r = 1; r <= R / 3 + 1; r++)
                fu_ellipse(x << 4, y << 4, (r * (6 + fi_k(2) / 12)) << 4, (r * 3) << 4, 16, T_TINT);
    }
    (void)t;
}
static void filt_scene(uint32_t t)
{
    switch (sys.filt_world % NFW) {
    case FW_LIVING: fw_living(t); break;
    case FW_PIPE: fw_pipe(t); break;
    case FW_CASCADE: fw_cascade(t); break;
    case FW_FORMANT: fw_formant(t); break;
    case FW_COLLECTIVE: fw_collective(t); break;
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
    int32_t fb = sys.org[0] & 127u, vcm = sys.org[1] & 127u, cr = sys.org[2] & 127u, h = 1 + (sys.org[3] & 127u) * 7 / 127, k;
    int32_t lv = fu_lvl(fu_loudest()), beat = fu_sin(t * 3000000u, 2 + lv / 64);
    fu_ellipse(90 << 4, 60 << 4, (16 + beat) << 4, (16 + beat) << 4, 24, T_ACCENT);   /* the hearts */
    fu_ellipse(150 << 4, 60 << 4, (16 - beat) << 4, (16 - beat) << 4, 24, T_ACCENT);
    fu_wash(70, 160, 40, 22, fu_water_wash());
    fu_wash(170, 160, 40, 22, fu_water_wash());
    fu_ellipse(70 << 4, 160 << 4, 40 << 4, 22 << 4, 32, T_THEME);   /* A */
    fu_ellipse(170 << 4, 160 << 4, 40 << 4, 22 << 4, 32, T_THEME);   /* B */
    fu_line(90 << 4, 76 << 4, 72 << 4, 138 << 4, T_MID);              /* the source into A */
    fu_line(150 << 4, 76 << 4, 168 << 4, 138 << 4, vcm ? T_ACCENT : T_TINT);   /* and into B: VCM */
    for (k = 0; k < vcm / 32; k++)
        fu_dot(150 + (168 - 150) * (int32_t)((t / 20u + (uint32_t)k * 17u) % 60u) / 60,
               76 + (138 - 76) * (int32_t)((t / 20u + (uint32_t)k * 17u) % 60u) / 60, 2, T_ACCENT);
    if (cr) {                                    /* the bridge A <-> B */
        fu_line(110 << 4, (156 - cr / 32) << 4, 130 << 4, (156 - cr / 32) << 4, T_ACCENT);
        fu_line(110 << 4, (164 + cr / 32) << 4, 130 << 4, (164 + cr / 32) << 4, T_ACCENT);
    }
    if (fb) {                                    /* the vessel back to the source */
        int32_t i, ppx = 40 << 4, ppy = 160 << 4;
        for (i = 1; i <= 20; i++) {
            uint32_t a = 0x80000000u + (uint32_t)i * 0x06000000u;
            int32_t x = 120 * 16 + fu_cos(a, 92 << 4), y = 110 * 16 + fu_sin(a, 90 << 4) - (i * 40);
            fu_line(ppx, ppy, x, y, fb > 64 ? T_ACCENT : T_MID);
            ppx = x;
            ppy = y;
        }
        fu_line(ppx, ppy, 76 << 4, 50 << 4, fb > 64 ? T_ACCENT : T_MID);
    }
    for (k = 1; k <= h; k++)                     /* B's harmonic: its ripples */
        fu_ellipse(170 << 4, 160 << 4, (k * 4) << 4, (k * 2) << 4, 16, T_TINT);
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
    default: return 0;
    }
}
