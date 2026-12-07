/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the folios as living drawings over the whole screen (240 x 240). No numbers, no bars: every knob and
 * every sound has a place in a drawing after the manuscript's own pages (Beinecke MS 408; inspiration, nothing
 * deciphered). Main loop only (ui.c draw_folio). The audio side's state is read as it is, a frame late at most.
 *
 *   HERBARIUM  after the herbal pages (f1v ..): a plant with bulbous roots, a stem, leaves, a flower. It grows while
 *              notes are played. The roots are the four notes of the sequence (the step sounding lit), the six leaves
 *              the six rays: their spacing on the stem the ray spacing, their size TIMBRE's reach; MOTION sways it,
 *              RHYTHM opens and closes the flowers (one a voice), SPACE leans it.
 *   ASTRA      after the star pages (f68r): a sun in a field of stars. ENTROPY scatters the stars and makes them
 *              flicker; towards harmony they fall into rings and join into figures. DRIFT lets the order wander, the
 *              voices are planets (their ring the pitch), SPACE turns the sky.
 *   ROSETTA    after the nine rosettes (f85v-86r): a medallion with its 24 divisions, the string across it as a
 *              diameter, vibrating in its harmonics (computed as the synth's), the strike point and its mirror; the
 *              rosette around it is the harmonics' sum. Eight medallions around are the eight voices; PLUCK flashes
 *              along the causeways.
 *   BALNEA     after the bathing pages (f75r ..): pools joined by tubes, figures in them (the voices). The pools beat
 *              with the heart (lub-dub on the tempo), drops flow on its beat; SIZE scales the bodies and pools, THICK
 *              the tubes, TENSION squeezes them and raises the figures' arms, MERIDIAN a light travelling a figure of
 *              eight through it all.
 *
 * Coordinates: screen pixels; lines go to cv_aline in 1/16 px (Q4), antialiased. Angles: a full turn is 2^32. */

static inline int32_t fu_sin(uint32_t ph, int32_t r) { return sine_at(ph) * r >> 15; }   /* (|r| < 65536) */
static inline int32_t fu_cos(uint32_t ph, int32_t r) { return fu_sin(ph + 0x40000000u, r); }
static uint32_t fu_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ (x >> 16);
}
static inline void fu_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* (Q4) */
{
    cv_aline(x0, y0, x1, y1, c);
}
/* an ellipse round (cx, cy), radii rx, ry (all Q4), n segments, turned by rot */
static void fu_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t n, uint16_t c)
{
    uint32_t i, step = 0xFFFFFFFFu / n;
    int32_t px = cx + rx, py = cy;
    for (i = 1; i <= n; i++) {
        int32_t x = cx + fu_cos(i * step, rx), y = cy + fu_sin(i * step, ry);
        fu_line(px, py, x, y, c);
        px = x;
        py = y;
    }
}
static void fu_dot(int32_t x, int32_t y, int32_t r, uint16_t c)   /* a small filled disc (px) */
{
    int32_t dy, dx;
    for (dy = -r; dy <= r; dy++)
        for (dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + r)
                cv_pset(x + dx, y + dy, c);
}

/* the sounding voices: their count, the loudest's index, the energies (env 0..256 each) */
static uint32_t fu_voices(int32_t *sum, int32_t *loud)
{
    uint32_t k, n = 0;
    int32_t best = -1;
    *sum = 0;
    *loud = -1;
    for (k = 0; k < NVOICE; k++)
        if (voice[k].stage != ST_OFF) {
            int32_t e = voice[k].env >> 16;
            n++;
            *sum += e;
            if (e > best) {
                best = e;
                *loud = (int32_t)k;
            }
        }
    return n;
}

/* ------------------------------------------------------------ HERBARIUM --- */
static int32_t fu_grow = 96 << 8;                /* the plant's height, px Q8 */
static int32_t fu_space = 4096;                  /* the leaves' spacing as drawn (it glides to the step's) */

static void folio_herbarium(uint32_t t)
{
    int32_t sum, loud, sx[17], sy[17], s, H, k, tilt, lv, lean, sway, by = 200, bx;
    uint32_t nv = fu_voices(&sum, &loud), i;
    {   /* it grows with what is played: the notes of the sequence, the voices sounding; and sinks back slowly */
        int32_t target = (96 + (int32_t)herb_n * 14 + (sum > 512 ? 40 : sum * 40 / 512)) << 8;
        fu_grow += (target - fu_grow) / (target > fu_grow ? 10 : 60);
    }
    H = fu_grow >> 8;
    fu_space += (blk.herb_spacing - fu_space) / 4;
    lean = (sys.lvl[3] - 64) * 32 / 64;          /* SPACE: the plant leans */
    sway = 2 + sys.lvl[1] * 10 / 127;            /* MOTION: the wind */
    bx = 120;
    for (s = 0; s <= 16; s++) {                  /* the stem, bending with the lean and the wind (more at the top) */
        int32_t f2 = s * s;                      /* (/256: the square of the height's fraction) */
        sx[s] = (bx << 4) + (lean * f2 >> 4) + (fu_sin(t * 2000000u + (uint32_t)s * 0x0C000000u, sway * 16) * f2 >> 8);
        sy[s] = (by << 4) - H * s;               /* (H * 16 * s / 16) */
    }
    for (s = 0; s < 16; s++) {
        fu_line(sx[s], sy[s], sx[s + 1], sy[s + 1], T_THEME);
        fu_line(sx[s] + 16, sy[s], sx[s + 1] + 16, sy[s + 1], T_THEME);
    }
    /* the ground, a little uneven */
    for (k = 0; k < 240; k += 12)
        fu_line(k << 4, (by << 4) + fu_sin((uint32_t)k * 0x05000000u, 24), (k + 12) << 4,
                (by << 4) + fu_sin((uint32_t)(k + 12) * 0x05000000u, 24), T_DIM);
    /* the roots: the notes of the sequence, each a root to a bulb (its interval the length, its velocity the bulb) */
    if (!herb_n)
        fu_ellipse(bx << 4, (by + 8) << 4, 5 << 4, 3 << 4, 12, T_MID);   /* (a seed) */
    for (i = 0; i < herb_n; i++) {
        uint32_t slot = (herb_w + 4u - herb_n + i) & 3u, root = 127, j;
        int32_t d, len, ax, ay, px = bx << 4, py = by << 4, seg;
        uint16_t c = (int32_t)slot == blk.herb_slot ? T_ACCENT : T_MID;
        for (j = 0; j < herb_n; j++)
            root = herb_mem[j] < root ? herb_mem[j] : root;
        d = clamp((int32_t)herb_mem[slot] - (int32_t)root, 0, 24);
        len = 14 + d * 3 / 2;
        ax = herb_n > 1u ? -60 + (int32_t)i * 120 / ((int32_t)herb_n - 1) : 0;   /* (spread below, degrees) */
        for (seg = 1; seg <= 6; seg++) {         /* (a root wanders a little) */
            uint32_t a = (uint32_t)(ax * 11930465) + 0x40000000u + (uint32_t)seg * (1u << 25) * (i & 1u ? 1u : -1u);
            int32_t r = len * seg / 6;
            int32_t x = (bx << 4) + fu_cos(a, r * 16), y = (by << 4) + fu_sin(a, r * 16) / 2 + seg * 16;
            fu_line(px, py, x, y, c);
            px = x;
            py = y;
        }
        ay = 3 + herb_vel[slot] / 32;
        fu_ellipse(px, py + (ay << 4) / 2, (ay + 1) << 4, ay << 4, 12, c);
    }
    /* the leaves: the six rays. Their places on the stem the spacing (wide: up the stem), their size the reach */
    tilt = (8192 + sys.lvl[0] * 21000 / 127) * blk.herb_accent >> 15;
    lv = 32767;
    for (k = 0; k < (int32_t)HERB_RAYS; k++) {
        int32_t f = 900 + k * (380 + 300 * (fu_space - 4096) / 12288);   /* (Q12 of the stem's height; past the top: hidden) */
        int32_t si = clamp(f * 16 >> 12, 0, 16), side = k & 1 ? -1 : 1, L, bxq, byq, u;
        uint32_t ang;
        int32_t dx, dy, nx, ny, ppx, ppy, qx, qy;
        L = (12 + (lv * 40 >> 15)) * H / 140;
        lv = lv * tilt >> 15;
        if (L < 3 || f > 3900)                   /* (a leaf past the top: the stem has no room for it) */
            continue;
        bxq = sx[si];
        byq = sy[si];
        ang = (side > 0 ? 0xE0000000u : 0xA0000000u) + (uint32_t)fu_sin(t * 3000000u + (uint32_t)k * 0x30000000u, sway * 2) * 4194301u;   /* (not 2^22: build.py reads a mask of 0xFFC00000 as a ROM address) */
        dx = fu_cos(ang, L * 16);
        dy = fu_sin(ang, L * 16);
        nx = -dy * 3 / 10;                       /* (the leaf's half width at its middle) */
        ny = dx * 3 / 10;
        ppx = qx = bxq;
        ppy = qy = byq;
        for (u = 1; u <= 8; u++) {               /* the two edges: a lens, widest in the middle */
            int32_t w = fu_sin((uint32_t)u * 0x10000000u, 32767);   /* sin(pi u / 8) */
            int32_t cx = bxq + dx * u / 8, cy = byq + dy * u / 8;
            int32_t ex = cx + (nx * w >> 15), ey = cy + (ny * w >> 15), fx = cx - (nx * w >> 15), fy = cy - (ny * w >> 15);
            fu_line(ppx, ppy, ex, ey, T_THEME);
            fu_line(qx, qy, fx, fy, T_THEME);
            ppx = ex; ppy = ey;
            qx = fx; qy = fy;
        }
        fu_line(bxq, byq, bxq + dx * 7 / 8, byq + dy * 7 / 8, T_MID);   /* (its midrib) */
    }
    /* the flowers at the top: one a sounding voice, opening with its level, pulsing with RHYTHM's gate */
    {
        int32_t tx = sx[16], ty = sy[16], n = 0;
        if (!nv)
            fu_ellipse(tx, ty - (4 << 4), 3 << 4, 5 << 4, 12, T_MID);   /* (a bud) */
        for (k = 0; k < NVOICE; k++) {
            const voice_t *vo = &voice[k];
            int32_t r, cx, cy, p;
            if (vo->stage == ST_OFF)
                continue;
            r = 2 + (vo->env >> 16) * 5 / 256 + (vo->gate_g * 3 >> 15);
            cx = tx + ((n % 3) - 1) * (24 << 4) + (n / 3 & 1 ? 12 << 4 : 0);
            cy = ty - ((8 + (n / 3) * 16 + (n % 3 == 1 ? 6 : 0)) << 4);
            for (p = 0; p < 5; p++) {           /* five petals */
                uint32_t a = (uint32_t)p * 0x33333333u + t * 200000u;
                fu_ellipse(cx + fu_cos(a, r * 16), cy + fu_sin(a, r * 16), r * 12, r * 8, 10, T_ACCENT);
            }
            fu_line(tx, ty, cx, cy, T_THEME);
            n++;
        }
    }
}

/* ---------------------------------------------------------------- ASTRA --- */
#define ASTRA_N 36u
static void folio_astra(uint32_t t)
{
    int32_t sum, loud, e, drift = sys.lvl[1], k;
    uint32_t i, nv = fu_voices(&sum, &loud), sky = (uint32_t)(sys.lvl[3] - 64) * 0x00800000u;   /* SPACE turns it */
    int32_t px[ASTRA_N], py[ASTRA_N];
    (void)nv;
    e = sys.lvl[0] * 256 / 127;                  /* ENTROPY: 0 the order, 256 the scatter */
    e = clamp(e + fu_sin(t * 430000u, drift), 0, 256);   /* DRIFT: the order wanders */
    for (i = 0; i < ASTRA_N; i++) {              /* each star between its place on a ring and a place of its own */
        uint32_t ring = i % 3u, h = fu_hash(i * 7919u + 11u);
        uint32_t a = (i / 3u) * (0xFFFFFFFFu / 12u) + sky + t * (uint32_t)(100000u + ring * 60000u) * (ring & 1u ? 1u : 0xFFFFFFFFu);
        int32_t r = 50 + (int32_t)ring * 30;
        int32_t ox = 120 * 16 + fu_cos(a, r * 16), oy = 120 * 16 + fu_sin(a, r * 16);
        int32_t rx = (int32_t)(8 + h % 224u) * 16 + fu_sin(t * (400000u + (h & 0x3FFFFu)) + h, drift * 2);
        int32_t ry = (int32_t)(8 + (h >> 12) % 224u) * 16 + fu_cos(t * (420000u + (h >> 14 & 0x3FFFFu)) + h, drift * 2);
        px[i] = ox + (rx - ox) * e / 256;
        py[i] = oy + (ry - oy) * e / 256;
    }
    if (e < 160)                                 /* towards harmony: the rings join into figures */
        for (i = 0; i < ASTRA_N; i++) {
            uint32_t j = (i + 3u) % ASTRA_N;     /* (the next star on the same ring) */
            fu_line(px[i], py[i], px[j], py[j], e < 64 ? T_MID : T_TINT);
        }
    for (i = 0; i < ASTRA_N; i++) {              /* the stars, flickering with the entropy */
        uint32_t h = fu_hash(i * 31u + t / 90u);
        int32_t s = 2 + (int32_t)(fu_hash(i) & 1u) * 2;
        uint16_t c = (int32_t)(h & 255u) < e / 2 ? T_DIM : T_TEXT;
        fu_line(px[i] - s * 16, py[i], px[i] + s * 16, py[i], c);
        fu_line(px[i], py[i] - s * 16, px[i], py[i] + s * 16, c);
        fu_line(px[i] - s * 8, py[i] - s * 8, px[i] + s * 8, py[i] + s * 8, c);
        fu_line(px[i] - s * 8, py[i] + s * 8, px[i] + s * 8, py[i] - s * 8, c);
    }
    /* the sun in the middle, its rays waving */
    fu_ellipse(120 << 4, 120 << 4, 15 << 4, 15 << 4, 24, T_ACCENT);
    fu_ellipse(120 << 4, 120 << 4, 10 << 4, 10 << 4, 16, T_THEME);
    for (k = 0; k < 16; k++) {
        uint32_t a = (uint32_t)k * 0x10000000u + sky;
        int32_t r0 = 18 << 4, r1 = (25 << 4) + fu_sin(t * 4300000u + (uint32_t)k * 0x40000000u, 4 << 4);
        fu_line(120 * 16 + fu_cos(a, r0), 120 * 16 + fu_sin(a, r0), 120 * 16 + fu_cos(a + 0x04000000u, r1),
                120 * 16 + fu_sin(a + 0x04000000u, r1), T_ACCENT);
    }
    /* the voices: planets on rings of their pitch */
    for (k = 0; k < (int32_t)NVOICE; k++) {
        const voice_t *vo = &voice[k];
        int32_t r, x, y, sz;
        uint32_t a;
        if (vo->stage == ST_OFF)
            continue;
        r = 34 + clamp((int32_t)vo->note - 36, 0, 60) * 3 / 2;
        a = t * (500000u + (uint32_t)k * 150000u) + (uint32_t)k * 0x20000000u + sky;
        x = 120 * 16 + fu_cos(a, r * 16);
        y = 120 * 16 + fu_sin(a, r * 16);
        fu_ellipse(120 << 4, 120 << 4, r << 4, r << 4, 48, T_TINT);
        sz = 2 + (vo->env >> 16) * 3 / 256 + (vo->gate_g * 2 >> 15);
        fu_dot(x >> 4, y >> 4, sz, T_ACCENT);
    }
}

/* -------------------------------------------------------------- ROSETTA --- */
static const int16_t ROS_SAT[8][2] = {{38, 38}, {120, 26}, {202, 38}, {214, 120}, {202, 202}, {120, 214}, {38, 202},
                                      {26, 120}};
static void folio_rosetta(uint32_t t)
{
    int32_t sum, loud, a[13], k, m = clamp((sys.lvl[1] - 64) * 32767 / 63, -32767, 32767), R = 44, cx = 120 << 4,
        cy = 120 << 4;
    uint32_t pos = rosetta_pos(sys.lvl[0]), nv = fu_voices(&sum, &loud), n;
    /* the harmonics as the synth makes them (synth.c OSC_ROSETTA), for the loudest voice; none sounding: a still string */
    a[0] = 0;
    for (n = 1; n <= 12u; n++) {
        int32_t sn = sine_at(n * pos * (0xFFFFFFFFu / 48u)), g = 32768 + (n & 1u ? m : -m);
        a[n] = nv && loud >= 0 ? (int32_t)((int64_t)sn * g >> 15) / (int32_t)n * (voice[loud].mdec[n - 1u] >> 7) >> 8 : 0;
    }
    /* the eight medallions round it: the voices, joined to the middle by causeways */
    for (k = 0; k < 8; k++) {
        const voice_t *vo = &voice[k];
        int32_t sxp = ROS_SAT[k][0] << 4, syp = ROS_SAT[k][1] << 4, dx = sxp - cx, dy = syp - cy, on = vo->stage != ST_OFF;
        uint16_t cc = on && vo->mdec[0] > 30000 ? T_ACCENT : on ? T_MID : T_TINT;   /* (struck just now: a flash) */
        fu_line(cx + dx * 9 / 16, cy + dy * 9 / 16 - 24, sxp - dx / 5, syp - dy / 5 - 24, cc);
        fu_line(cx + dx * 9 / 16, cy + dy * 9 / 16 + 24, sxp - dx / 5, syp - dy / 5 + 24, cc);
        fu_ellipse(sxp, syp, 17 << 4, 17 << 4, 24, on ? T_THEME : T_DIM);
        if (on) {                                /* its own small rosette: petals by its note, open by its level */
            uint32_t petals = 3u + vo->note % 5u, i;
            int32_t r0 = 6 << 4, amp = (vo->env >> 16) * 8 * 16 / 256, ppx = 0, ppy = 0;
            for (i = 0; i <= 40u; i++) {
                uint32_t th = i * (0xFFFFFFFFu / 40u);
                int32_t r = r0 + fu_cos(th * petals + t * 900000u, amp);
                int32_t x = sxp + fu_cos(th, r), y = syp + fu_sin(th, r);
                if (i)
                    fu_line(ppx, ppy, x, y, T_ACCENT);
                ppx = x;
                ppy = y;
            }
        } else
            for (n = 0; n < 6u; n++)
                cv_pset((sxp + fu_cos(n * 0x2AAAAAAAu, 9 << 4)) >> 4, (syp + fu_sin(n * 0x2AAAAAAAu, 9 << 4)) >> 4, T_DIM);
    }
    /* the middle medallion, its 24 divisions; the strike point's and its mirror's marked */
    fu_ellipse(cx, cy, R << 4, R << 4, 48, T_THEME);
    fu_ellipse(cx, cy, (R - 6) << 4, (R - 6) << 4, 48, T_TINT);
    for (k = 0; k < 24; k++) {
        uint32_t th = (uint32_t)k * (0xFFFFFFFFu / 24u) + 0x80000000u;   /* (division 0 at the string's left end) */
        uint16_t c = k == (int32_t)pos ? T_ACCENT : k == 24 - (int32_t)pos && m ? T_MID : T_DIM;
        fu_line(cx + fu_cos(th, (R - 6) << 4), cy + fu_sin(th, (R - 6) << 4), cx + fu_cos(th, R << 4),
                cy + fu_sin(th, R << 4), c);
    }
    /* the rosette round it: the harmonics summed round the circle */
    {
        int32_t ppx = 0, ppy = 0, i;
        for (i = 0; i <= 96; i++) {
            uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 96u);
            int32_t r = (R + 12) << 4;
            for (n = 1; n <= 12u; n++)
                r += fu_cos(th * n + t * 1300000u * n, a[n] * 8 * 16 >> 15);
            {
                int32_t x = cx + fu_cos(th, r), y = cy + fu_sin(th, r);
                if (i)
                    fu_line(ppx, ppy, x, y, nv ? T_ACCENT : T_DIM);
                ppx = x;
                ppy = y;
            }
        }
    }
    /* the string across: its standing waves, each harmonic at its own speed */
    {
        int32_t L = (2 * R - 12) << 4, x0 = cx - L / 2, ppx = x0, ppy = cy, i;
        for (i = 1; i <= 48; i++) {
            int32_t y = cy;
            for (n = 1; n <= 12u; n++)
                y += fu_sin((uint32_t)i * n * (0x80000000u / 48u), fu_cos(t * 2000000u * n, a[n] * 8 * 16 >> 15));
            fu_line(ppx, ppy, x0 + L * i / 48, y, T_TEXT);
            ppx = x0 + L * i / 48;
            ppy = y;
        }
        fu_dot((x0 + L * (int32_t)pos / 24) >> 4, cy >> 4, 2, T_ACCENT);   /* the strike point */
        if (m)                                                             /* and its mirror */
            fu_dot((x0 + L * (24 - (int32_t)pos) / 24) >> 4, cy >> 4, 1 + (m < 0 ? -m : m) / 16384, T_MID);
    }
}

/* --------------------------------------------------------------- BALNEA --- */
static uint32_t fu_flow;                         /* the drops' place along the tubes (2^32 a tube) */
static const int16_t BAL_POOL[3][4] = {{68, 96, 46, 19}, {176, 82, 44, 17}, {120, 188, 84, 28}};
static const int16_t BAL_TUBE[3][6] = {{100, 84, 120, 18, 140, 72},    /* (from, control, to: quadratic curves) */
                                       {44, 108, 30, 160, 62, 182},
                                       {204, 94, 220, 150, 182, 180}};
static void bal_point(const int16_t *tb, int32_t u, int32_t *x, int32_t *y)   /* u 0..256 */
{
    int32_t v = 256 - u;
    *x = (tb[0] * v * v + 2 * tb[2] * u * v + tb[4] * u * u) >> 12;   /* (Q4: px x 65536 >> 12) */
    *y = (tb[1] * v * v + 2 * tb[3] * u * v + tb[5] * u * u) >> 12;
}
static void folio_balnea(uint32_t t)
{
    int32_t sum, loud, k, sz = 192 + sys.lvl[0] * 128 / 127;   /* SIZE: 0.75 .. 1.25 (Q8) */
    int32_t w = 2 + sys.lvl[1] * 7 / 127, tens = sys.lvl[3], mer = sys.lvl[2];
    uint32_t nv = fu_voices(&sum, &loud);
    int32_t h = blk.heart * (nv ? 10 : 4) >> 15;   /* (the heart in the drawing: 0..10; quieter with nothing sounding) */
    fu_flow += 0x00600000u + (uint32_t)h * 0x00500000u;   /* (the drops: pumped on the beat) */
    /* the tubes: two walls, squeezed by the tension, a bulge running with the heart */
    for (k = 0; k < 3; k++) {
        int32_t u, px0 = 0, py0 = 0, px1 = 0, py1 = 0, pd = 0;
        for (u = 0; u <= 256; u += 16) {
            int32_t x, y, x2, y2, nx, ny, len, ww, sq;
            bal_point(BAL_TUBE[k], u, &x, &y);
            bal_point(BAL_TUBE[k], u < 256 ? u + 4 : u - 4, &x2, &y2);
            nx = y2 - y;
            ny = x - x2;
            if (u == 256) {
                nx = -nx;
                ny = -ny;
            }
            len = (nx < 0 ? -nx : nx) + (ny < 0 ? -ny : ny);
            if (!len)
                len = 1;
            sq = 32767 - tens * 120 * (32767 + sine_at((uint32_t)u * 0x04000000u + t * 2000000u)) / 65534;
            ww = w * 8 * sq >> 15;               /* (half the width, Q4) */
            ww += h * 6 * (u == (int32_t)((fu_flow >> 24) & 0xF0u) ? 1 : 0);   /* (the pulse in the tube) */
            {
                int32_t ax = x + nx * ww / len, ay = y + ny * ww / len, bx2 = x - nx * ww / len, by2 = y - ny * ww / len;
                if (u) {
                    fu_line(px0, py0, ax, ay, T_THEME);
                    fu_line(px1, py1, bx2, by2, T_THEME);
                }
                px0 = ax; py0 = ay;
                px1 = bx2; py1 = by2;
            }
            (void)pd;
        }
        for (u = 0; u < 5; u++) {                /* the drops */
            int32_t x, y;
            uint32_t p = fu_flow + (uint32_t)u * 0x33333333u + (uint32_t)k * 0x15555555u;
            bal_point(BAL_TUBE[k], (int32_t)(p >> 24), &x, &y);
            fu_dot(x >> 4, y >> 4, 1, T_ACCENT);
        }
    }
    /* the pools: beating with the heart, the water moving */
    for (k = 0; k < 3; k++) {
        int32_t cx = BAL_POOL[k][0] << 4, cy = BAL_POOL[k][1] << 4;
        int32_t rx = (BAL_POOL[k][2] * sz >> 8) * (100 + h) / 100, ry = (BAL_POOL[k][3] * sz >> 8) * (100 + h) / 100;
        int32_t u, px = 0, py = 0;
        fu_ellipse(cx, cy, rx << 4, ry << 4, 40, T_THEME);
        for (u = -8; u <= 8; u++) {              /* the water's surface */
            int32_t x = cx + rx * 16 * u * 9 / 80, y = cy - (ry << 2) + fu_sin(t * 1300000u + (uint32_t)(u + 8) * 0x18000000u +
                                                                              (uint32_t)k * 0x55555555u, 24 + h * 4);
            if (u > -8)
                fu_line(px, py, x, y, T_MID);
            px = x;
            py = y;
        }
    }
    /* the figures: the voices, standing in the pools; SIZE their size, TENSION raises their arms */
    {
        int32_t n = 0;
        for (k = 0; k < (int32_t)NVOICE; k++) {
            const voice_t *vo = &voice[k];
            int32_t p = n % 3, fx, fy, s, arm;
            uint16_t c;
            if (vo->stage == ST_OFF)
                continue;
            s = 15 * sz >> 8;
            fx = (BAL_POOL[p][0] + ((n / 3) * 2 - 1) * (n >= 3 ? 14 : 0)) << 4;
            fy = (BAL_POOL[p][1] - BAL_POOL[p][3] / 3) << 4;
            c = vo->stage == ST_REL ? T_MID : T_TEXT;
            fu_ellipse(fx, fy - s * 26, s * 6, s * 6, 12, c);                 /* the head */
            fu_line(fx, fy - s * 19, fx + fu_sin(t * 400000u + (uint32_t)k * 0x3000000u, s * 2), fy, c);   /* the body */
            arm = s * 16 * (32 + tens) / 159;    /* (relaxed: low; tensed: raised) */
            fu_line(fx, fy - s * 16, fx - s * 12, fy - s * 16 + s * 10 - arm, c);
            fu_line(fx, fy - s * 16, fx + s * 12, fy - s * 16 + s * 10 - arm, c);
            if (k == loud)                       /* (the loudest one's heart, beating) */
                fu_dot(fx >> 4, (fy - s * 14) >> 4, 1 + h / 4, T_ACCENT);
            n++;
        }
    }
    /* MERIDIAN: a light along a figure of eight through the body, a round every four beats */
    if (mer) {
        uint32_t j;
        for (j = 0; j < 8u; j++) {
            uint32_t r = blk.round - j * 0x01800000u;
            int32_t x = 120 * 16 + fu_sin(r, 95 * mer * 16 / 127), y = 120 * 16 + fu_sin(r * 2u, 70 * mer * 16 / 127);
            fu_dot(x >> 4, y >> 4, j ? 1 : 3, j ? T_MID : T_ACCENT);
        }
    }
}

/* the folio playing now, drawn over the whole screen in two strips (the canvas holds 240 x 124 at most) */
static uint32_t fu_hash_kept[2][CV_NBAND], fu_key_kept[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
static void folio_scene(uint32_t t)
{
    switch (CHARACTERS[sys.character % NCHAR].osc) {
    case OSC_HERBARIUM: folio_herbarium(t); break;
    case OSC_ASTRA: folio_astra(t); break;
    case OSC_ROSETTA: folio_rosetta(t); break;
    default: folio_balnea(t); break;
    }
}
static void draw_folio(const char *say)
{
    uint32_t half, t = fm1_ms;
    for (half = 0; half < 2u; half++) {
        uint32_t i;
        cv_begin(240, half ? 116u : 124u, T_BG);
        cv_oy = half ? -124 : 0;
        folio_scene(t);
        cv_oy = 0;
        if (half && say)                         /* (a short word now and then: the folio's name, SAVED ...) */
            cv_text(ink_in(&AF_S, say, 240), 98, &AF_S, say, T_TEXT);
        for (i = 0; i < CV_NBAND; i++)           /* (each strip keeps its own band hashes: only what changed goes out) */
            cv_hash[i] = fu_hash_kept[half][i];
        cv_key = fu_key_kept[half];
        cv_blit(0, half ? 124u : 0u);
        for (i = 0; i < CV_NBAND; i++)
            fu_hash_kept[half][i] = cv_hash[i];
        fu_key_kept[half] = cv_key;
    }
}
static void folio_fresh(void)                    /* the screen was painted over: both strips go out whole */
{
    fu_key_kept[0] = fu_key_kept[1] = 0xFFFFFFFFu;
}
