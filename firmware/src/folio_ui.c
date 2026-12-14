/* SPDX-License-Identifier: GPL-3.0-only */
/* VOYNICH CODEX: the folios as living drawings over the whole screen (240 x 240). No numbers, no bars: every knob and
 * every sound has a place in a drawing after the manuscript's own pages (Beinecke MS 408; inspiration, nothing
 * deciphered). Existing hand-drawn glyphs sit in page-specific marginal annotations; no generic V-shaped cone overlay.
 * Main loop only
 * (ui.c draw_folio). The audio side's state is read as it is, a frame late at most.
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
 *   BALNEA     after the bathing pages (f78v): pools joined by tubes, figures in them (the voices). The pools beat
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
/* a pen line (Q4), drawn as with ink on vellum (v0.1.7, the user's wish): a long stroke bows a little, its bow fixed
 * by where it lies (it stays put while the drawing stands still), and every stroke is laid twice half a pixel apart,
 * so the line has the weight of a nib */
/* THE PAGE (v0.2.5, the user's wish: a manuscript page, not everything in the middle): while a folio's
 * illustration is drawn, every point passes through one transform, a uniform scale and a shift, so the drawing can
 * stand on the left or right of a text column, or below a paragraph, without each drawing knowing. Lines, dots,
 * washes and fills all go through it, so whatever touches stays touching (one transform for all of them) */
static int32_t fu_tx_s = 256, fu_tx_ox, fu_tx_oy;   /* scale (Q8), shift (px) */
static uint8_t fu_tx_on;
static inline int32_t fu_X(int32_t q4) { return fu_tx_on ? fu_tx_ox * 16 + q4 * fu_tx_s / 256 : q4; }
static inline int32_t fu_Y(int32_t q4) { return fu_tx_on ? fu_tx_oy * 16 + q4 * fu_tx_s / 256 : q4; }
static int32_t fu_clip[4] = {0, 0, 240 * 16, 240 * 16};   /* (the illustration's place, Q4: nothing spills into the text) */
static uint32_t fu_out(int32_t x, int32_t y)
{
    return (x < fu_clip[0]) | (x > fu_clip[2]) << 1 | (y < fu_clip[1]) << 2 | (y > fu_clip[3]) << 3;
}
static void fu_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    /* One antialiased stroke, shared endpoints: no jittered bends or offset twin
       strokes. Polylines and manuscript contours therefore meet cleanly. */
    x0 = clamp(fu_X(x0), -16384, 16384);
    y0 = clamp(fu_Y(y0), -16384, 16384);
    x1 = clamp(fu_X(x1), -16384, 16384);
    y1 = clamp(fu_Y(y1), -16384, 16384);
    if (fu_tx_on) {                              /* (cut at the illustration's edge, Cohen-Sutherland; 32-bit: the
                                                  * points first held within +-1024 px, so the products fit) */
        uint32_t o0 = fu_out(x0, y0), o1 = fu_out(x1, y1), n;
        for (n = 0; n < 4u && (o0 | o1); n++) {
            uint32_t o = o0 ? o0 : o1;
            int32_t x, y, dx = x1 - x0, dy = y1 - y0;
            if (o0 & o1)
                return;
            if (o & 8u) { y = fu_clip[3]; x = x0 + dx * (y - y0) / (dy ? dy : 1); }
            else if (o & 4u) { y = fu_clip[1]; x = x0 + dx * (y - y0) / (dy ? dy : 1); }
            else if (o & 2u) { x = fu_clip[2]; y = y0 + dy * (x - x0) / (dx ? dx : 1); }
            else { x = fu_clip[0]; y = y0 + dy * (x - x0) / (dx ? dx : 1); }
            if (o == o0) { x0 = x; y0 = y; o0 = fu_out(x0, y0); }
            else { x1 = x; y1 = y; o1 = fu_out(x1, y1); }
        }
        if (o0 | o1)
            return;
    }
    cv_aline(x0, y0, x1, y1, c);
}
static void fu_pset(int32_t x, int32_t y, uint16_t c)   /* (px, through the page's transform) */
{
    cv_pset(fu_X(x * 16) >> 4, fu_Y(y * 16) >> 4, c);
}
static void fu_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* (px, through the transform) */
{
    int32_t x0 = fu_X(x * 16) >> 4, y0 = fu_Y(y * 16) >> 4, x1 = fu_X((x + w) * 16) >> 4, y1 = fu_Y((y + h) * 16) >> 4;
    if (x1 > x0 && y1 > y0)
        cv_rect(x0, y0, x1 - x0, y1 - y0, c);
}
/* a wash of colour inside an ellipse (cx, cy, rx, ry in px), as the manuscript's pools and plants are painted:
 * a pale water blue or a pale green over the vellum; the ink outline goes on top afterwards */
#define FU_BLUE 15223u                           /* (the manuscript's blue, (60, 110, 190) as RGB565) */
static uint16_t fu_water_wash(void) { return ux_mix(T_BG, FU_BLUE, 42); }
static uint16_t fu_green_wash(void) { return ux_mix(T_BG, T_ACCENT, 26); }
static void fu_wash(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    int32_t y, w;
    if (fu_tx_on) {                              /* (the wash under the same transform as its outline) */
        cx = fu_X(cx * 16) >> 4;
        cy = fu_Y(cy * 16) >> 4;
        rx = rx * fu_tx_s / 256;
        ry = ry * fu_tx_s / 256;
        if (fu_out(cx * 16, cy * 16))
            return;
    }
    if (rx < 1 || ry < 1)
        return;
    for (y = -ry + 1; y < ry; y++) {             /* (a row each: w = rx sqrt(1 - (y / ry)^2)) */
        uint32_t q = (uint32_t)((ry * ry - y * y) * 65536 / (ry * ry)), r = 0, bit = 1u << 16;
        while (bit) {                            /* (r = sqrt(q), 0 .. 256, bit by bit) */
            if (q >= r + bit) {
                q -= r + bit;
                r = (r >> 1) + bit;
            } else
                r >>= 1;
            bit >>= 2;
        }
        w = rx * (int32_t)r / 256 - 1;
        if (w > 0)
            cv_rect(cx - w, cy + y, 2 * w, 1, c);
    }
}
/* the vellum: its flecks and a darker, worn edge, fixed (drawn first in every strip) */
/* SHEEPSKIN (v0.3.8, the user's wish 13 Dec): the ground as a skin, not a flat sheet: a slow, uneven yellowing in
 * soft blotches (two grids of hashed values, smoothly blended), the rim darker where hands held it, two faint tide
 * lines where it once got wet. Drawn into the canvas in 2-pixel runs with a 2 x 2 order so the steps do not band; the
 * same every frame (the band hashes see no change). */
#define FU_SKIN_LV 6
static int32_t fu_grid(uint32_t gx, uint32_t gy, uint32_t seed)   /* a grid point's value, 0 .. 255 */
{
    return (int32_t)(fu_hash(gx * 0x9E3779B1u ^ gy * 0x85EBCA77u ^ seed) >> 24);
}
static int32_t fu_noise(int32_t x, int32_t y, uint32_t sh, uint32_t seed)   /* bilinear value noise (cells 2^sh), 0 .. 255 */
{
    uint32_t ux = (uint32_t)x, uy = (uint32_t)y;
    int32_t gx = (int32_t)(ux >> sh), gy = (int32_t)(uy >> sh);
    int32_t fx = (int32_t)(((ux & ((1u << sh) - 1u)) << 8) >> sh), fy = (int32_t)(((uy & ((1u << sh) - 1u)) << 8) >> sh);
    int32_t a = fu_grid((uint32_t)gx, (uint32_t)gy, seed), b = fu_grid((uint32_t)gx + 1u, (uint32_t)gy, seed);
    int32_t c = fu_grid((uint32_t)gx, (uint32_t)gy + 1u, seed), d = fu_grid((uint32_t)gx + 1u, (uint32_t)gy + 1u, seed);
    fx = fx * fx * (768 - 2 * fx) >> 16;         /* (smoothstep: no creases at the cells' edges) */
    fy = fy * fy * (768 - 2 * fy) >> 16;
    a += (b - a) * fx >> 8;
    c += (d - c) * fx >> 8;
    return a + ((c - a) * fy >> 8);
}
static int32_t fu_skin(int32_t x, int32_t y)     /* the stain at (x, y): 0 .. ~(FU_SKIN_LV) x 64 */
{
    int32_t v = (fu_noise(x, y, 6u, 0x51u) * 5 + fu_noise(x, y, 5u, 0xA3u) * 3) >> 3;   /* 0 .. 255 */
    int32_t e = x < y ? x : y, k;
    v = v > 108 ? (v - 108) * 5 >> 1 : 0;        /* (only the darker part shows: blotches on a clean skin) */
    if (239 - x < e) e = 239 - x;
    if (239 - y < e) e = 239 - y;
    if (e < 26)                                  /* the rim, handled */
        v += (26 - e) * (26 - e) * 85 >> 8;     /* (/ 3, without the divider) */
    for (k = 0; k < 2; k++) {                    /* tide lines */
        static const int16_t T[2][3] = {{40, 210, 70}, {214, 30, 52}};
        int32_t dx = x - T[k][0], dy = y - T[k][1], r2 = dx * dx + dy * dy, R = T[k][2];
        if (r2 > (R - 2) * (R - 2) && r2 < (R + 1) * (R + 1))
            v += 70;
        else if (r2 < R * R)
            v += 22;                             /* (inside: a little darker, as a dried pool) */
    }
    return v;
}
static uint8_t fu_skin_map[120 * 120 / 2] __attribute__((section(".pool")));   /* a level per 2 x 2 px, two a byte */
static uint8_t fu_skin_made;
static void fu_skin_make(void)                   /* once: the skin's levels, ordered so the steps do not band */
{
    static const uint8_t ORD[2][2] = {{0, 32}, {48, 16}};
    uint32_t bx, by;
    for (by = 0; by < 120u; by++)
        for (bx = 0; bx < 120u; bx++) {
            int32_t v = fu_skin((int32_t)bx * 2, (int32_t)by * 2) + ORD[by & 1u][bx & 1u], l = v >> 6;
            uint32_t at = by * 120u + bx;
            l = l < 0 ? 0 : l > FU_SKIN_LV ? FU_SKIN_LV : l;
            fu_skin_map[at >> 1] = (uint8_t)((fu_skin_map[at >> 1] & (at & 1u ? 0x0Fu : 0xF0u)) | ((uint32_t)l << (at & 1u ? 4 : 0)));
        }
    fu_skin_made = 1;
}
static void fu_skin_ground(void)
{
    uint16_t lv[FU_SKIN_LV + 1];
    int32_t y, x, k, y0 = -cv_oy, y1 = -cv_oy + (int32_t)cv_h;
    uint16_t stain = RGB(150, 104, 44);          /* (old yellowing: a brown ochre) */
    if (!fu_skin_made)
        fu_skin_make();
    for (k = 0; k <= FU_SKIN_LV; k++)
        lv[k] = swap16(ux_mix(T_BG, stain, k * 6));   /* (0 .. 36 %) */
    for (y = y0 < 0 ? 0 : y0; y < y1 && y < 240; y++) {
        uint16_t *row = &cv_px[(uint32_t)(y + cv_oy) * cv_w];
        const uint8_t *m = &fu_skin_map[(uint32_t)(y >> 1) * 60u];
        for (x = 0; x < 240 && x < (int32_t)cv_w; x += 4) {
            uint32_t b = m[x >> 2], l0 = b & 15u, l1 = b >> 4;
            if (l0) { row[x] = lv[l0]; row[x + 1] = lv[l0]; }
            if (l1) { row[x + 2] = lv[l1]; row[x + 3] = lv[l1]; }
        }
    }
}
static void fu_vellum(void)
{
    uint32_t i;
    fu_skin_ground();
    for (i = 0; i < 160u; i++) {                 /* (flecks: a pixel or two of a darker tone) */
        uint32_t h = fu_hash(i * 2654435761u + 7u);
        int32_t x = (int32_t)(h % 240u), y = (int32_t)((h >> 8) % 240u);
        cv_pset(x, y, T_LINE);
        if (h & 0x10000000u)
            cv_pset(x + 1, y, T_LINE);
    }
    for (i = 0; i < 240u; i += 3u) {             /* (the edge: a worn rim, uneven) */
        uint32_t h = fu_hash(i + 991u);
        cv_pset((int32_t)i, (int32_t)(h & 1u), T_LINE);
        cv_pset((int32_t)i, 239 - (int32_t)(h >> 1 & 1u), T_LINE);
        cv_pset((int32_t)(h >> 2 & 1u), (int32_t)i, T_LINE);
        cv_pset(239 - (int32_t)(h >> 3 & 1u), (int32_t)i, T_LINE);
    }
}
/* an ellipse round (cx, cy), radii rx, ry (all Q4), n segments, turned by rot */
static void fu_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t n, uint16_t c)
{
    uint32_t i, step;
    int32_t sx = cx + rx, sy = cy, px = sx, py = sy;
    if (n < 3u)
        return;
    step = 0xFFFFFFFFu / n;
    /* Draw n distinct arc segments, then close against the exact start point.
       Do not calculate a near-full-turn endpoint: integer phase division leaves
       a one-or-more-unit seam that becomes visible when the ellipse moves. */
    for (i = 1; i < n; i++) {
        int32_t x = cx + fu_cos(i * step, rx), y = cy + fu_sin(i * step, ry);
        fu_line(px, py, x, y, c);
        px = x;
        py = y;
    }
    fu_line(px, py, sx, sy, c);
}
static void fu_dot(int32_t x, int32_t y, int32_t r, uint16_t c)   /* a small filled disc (px) */
{
    int32_t dy, dx;
    if (fu_tx_on) {
        x = fu_X(x * 16) >> 4;
        y = fu_Y(y * 16) >> 4;
        r = r * fu_tx_s / 256;
        if (fu_out(x * 16, y * 16))              /* (outside the illustration's place: not drawn) */
            return;
    }
    for (dy = -r; dy <= r; dy++)
        for (dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + r)
                cv_pset(x + dx, y + dy, c);
}

/* Voynichese-looking handwritten script for empty margins: small procedural glyphs (loops, stems,
 * gallows-like strokes) drawn with the same ink style as the drawings. Seeded so a given place stays
 * fixed while the folio is open; kept short and dim so it never competes with knobs or the main figure.
 * x,y in pixels; maxw is the available width in px; seed chooses the "words". */
static void fu_glyph(int32_t gx, int32_t gy, uint32_t kind, uint16_t c)
{
    int32_t s = 3;
    switch (kind & 15u) {
    case 0:                                      /* oval, the common loop */
        fu_ellipse((gx + 2) << 4, gy << 4, 2 << 4, s << 4, 8, c); break;
    case 1:                                      /* loop with a rising entry */
        fu_line(gx << 4, (gy + 2) << 4, (gx + 4) << 4, (gy - 1) << 4, c);
        fu_ellipse((gx + 5) << 4, (gy - 1) << 4, 2 << 4, 2 << 4, 6, c); break;
    case 2:                                      /* tall gallows */
        fu_line((gx + 1) << 4, (gy - 5) << 4, (gx + 1) << 4, (gy + 3) << 4, c);
        fu_line(gx << 4, (gy - 5) << 4, (gx + 5) << 4, (gy - 5) << 4, c);
        fu_line((gx + 1) << 4, (gy - 2) << 4, (gx + 5) << 4, (gy - 2) << 4, c); break;
    case 3:                                      /* shallow wave */
        fu_line(gx << 4, gy << 4, (gx + 3) << 4, (gy - 2) << 4, c);
        fu_line((gx + 3) << 4, (gy - 2) << 4, (gx + 6) << 4, gy << 4, c); break;
    case 4:                                      /* paired narrow loops */
        fu_ellipse((gx + 1) << 4, gy << 4, 1 << 4, 2 << 4, 6, c);
        fu_ellipse((gx + 4) << 4, gy << 4, 1 << 4, 2 << 4, 6, c); break;
    case 5:                                      /* descending stem */
        fu_line((gx + 2) << 4, (gy - 4) << 4, (gx + 1) << 4, (gy + 4) << 4, c); break;
    case 6:                                      /* loop with a high tail */
        fu_ellipse((gx + 2) << 4, gy << 4, 2 << 4, 2 << 4, 8, c);
        fu_line((gx + 4) << 4, gy << 4, (gx + 5) << 4, (gy - 4) << 4, c); break;
    case 7:                                      /* low horizontal flourish */
        fu_line(gx << 4, (gy + 1) << 4, (gx + 5) << 4, (gy + 1) << 4, c);
        fu_line((gx + 3) << 4, (gy + 1) << 4, (gx + 5) << 4, (gy - 1) << 4, c); break;
    case 8:                                      /* tall loop and stem */
        fu_line((gx + 2) << 4, (gy - 5) << 4, (gx + 2) << 4, (gy + 3) << 4, c);
        fu_ellipse((gx + 4) << 4, gy << 4, 2 << 4, 2 << 4, 8, c); break;
    case 9:                                      /* hooked stem */
        fu_line((gx + 2) << 4, (gy - 5) << 4, (gx + 2) << 4, (gy + 2) << 4, c);
        fu_line((gx + 2) << 4, (gy + 2) << 4, (gx + 5) << 4, (gy + 3) << 4, c); break;
    case 10:                                     /* double arch */
        fu_line(gx << 4, (gy + 2) << 4, (gx + 2) << 4, (gy - 3) << 4, c);
        fu_line((gx + 2) << 4, (gy - 3) << 4, (gx + 4) << 4, (gy + 2) << 4, c);
        fu_line((gx + 4) << 4, (gy + 2) << 4, (gx + 6) << 4, (gy - 3) << 4, c); break;
    case 11:                                     /* split gallows */
        fu_line((gx + 1) << 4, (gy - 5) << 4, (gx + 1) << 4, (gy + 3) << 4, c);
        fu_line((gx + 1) << 4, (gy - 4) << 4, (gx + 5) << 4, (gy - 4) << 4, c);
        fu_line((gx + 1) << 4, gy << 4, (gx + 5) << 4, (gy + 2) << 4, c); break;
    case 12:                                     /* compact joined loops */
        fu_ellipse((gx + 1) << 4, gy << 4, 1 << 4, 2 << 4, 6, c);
        fu_ellipse((gx + 4) << 4, gy << 4, 2 << 4, 2 << 4, 6, c);
        fu_line((gx + 2) << 4, (gy + 1) << 4, (gx + 3) << 4, (gy + 1) << 4, c); break;
    case 13:                                     /* curved descending tail */
        fu_ellipse((gx + 2) << 4, (gy - 1) << 4, 2 << 4, 2 << 4, 7, c);
        fu_line((gx + 3) << 4, (gy + 1) << 4, (gx + 5) << 4, (gy + 4) << 4, c); break;
    case 14:                                     /* forked upper stem */
        fu_line((gx + 3) << 4, (gy - 5) << 4, (gx + 3) << 4, (gy + 3) << 4, c);
        fu_line((gx + 3) << 4, (gy - 3) << 4, gx << 4, (gy - 5) << 4, c);
        fu_line((gx + 3) << 4, (gy - 3) << 4, (gx + 6) << 4, (gy - 5) << 4, c); break;
    default:                                     /* short baseline and terminal dot */
        fu_line(gx << 4, (gy + 1) << 4, (gx + 4) << 4, (gy + 1) << 4, c);
        fu_dot(gx + 5, gy - 1, 1, c); break;
    }
}
/* one short "word" of 3..6 glyphs; returns the pixel width used */
static int32_t fu_word(int32_t x, int32_t y, uint32_t seed, uint16_t c)
{
    int32_t n = 3 + (int32_t)(seed % 4u), j, w = 0;
    for (j = 0; j < n; j++) {
        uint32_t g = (seed >> (j * 4)) & 15u;
        fu_glyph(x + w, y, g, c);
        w += 5 + (int32_t)((seed >> (j + 8)) & 1u);
    }
    return w + 2;
}
/* fill a horizontal strip of empty margin with a few Voynichese words; stays inside [x0..x0+maxw] */
static void fu_script_line(int32_t x0, int32_t y, int32_t maxw, uint32_t seed, uint16_t c)
{
    int32_t x = x0, n = 0;
    while (x < x0 + maxw - 18 && n < 6) {
        int32_t w = fu_word(x, y, seed + (uint32_t)n * 97u, c);
        x += w + 4 + (int32_t)((seed >> n) & 3u);
        n++;
    }
}
/* a manuscript paragraph: ragged right edge, uneven word gaps, and a larger opening gallows.
 * Each line is seeded independently but the page stays still; short blocks live in the clear
 * margins rather than being stamped as a universal header/footer. */
static void fu_script_block(int32_t x, int32_t y, int32_t w, uint32_t rows, uint32_t seed, uint16_t c)
{
    uint32_t r;
    for (r = 0; r < rows; r++) {
        uint32_t h = fu_hash(seed + r * 0x9E3779B9u);
        int32_t indent = r == 0u ? (int32_t)(h % 8u) : (int32_t)((h >> 8) % 4u);
        int32_t linew = w - (int32_t)((h >> 16) % (uint32_t)(w / 3 + 1));
        int32_t yy = y + (int32_t)r * 8;
        if (r == 0u) {                            /* a taller initial, like a paragraph's gallows */
            fu_glyph(x + indent, yy, 2u, c);
            fu_script_line(x + indent + 9, yy, linew - indent - 9, h ^ 0xA531u, c);
        } else {
            fu_script_line(x + indent, yy, linew - indent, h ^ 0x6D2Bu, c);
        }
    }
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
        {   /* the green wash first: strokes along the leaf inside its edges */
            int32_t f2, wx, wy;
            uint16_t wash = fu_green_wash();
            for (f2 = -3; f2 <= 3; f2++) {
                wx = bxq;
                wy = byq;
                for (u = 1; u <= 8; u++) {
                    int32_t w = fu_sin((uint32_t)u * 0x10000000u, 32767) * f2 / 4;
                    int32_t cx = bxq + dx * u / 8 + (nx * w >> 15), cy = byq + dy * u / 8 + (ny * w >> 15);
                    fu_line(wx, wy, cx, cy, wash);
                    wx = cx;
                    wy = cy;
                }
            }
        }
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
        uint32_t h = fu_hash(i * 31u + t / 700u);   /* (a slow twinkle, not a flicker) */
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
                fu_pset((sxp + fu_cos(n * 0x2AAAAAAAu, 9 << 4)) >> 4, (syp + fu_sin(n * 0x2AAAAAAAu, 9 << 4)) >> 4, T_DIM);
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
    int16_t tube[3][6];
    static const uint8_t ENDS[3][2] = {{0, 1}, {0, 2}, {1, 2}};   /* (which pools each tube joins) */
    fu_flow += 0x00600000u + (uint32_t)h * 0x00500000u;   /* (the drops: pumped on the beat) */
    for (k = 0; k < 3; k++) {                    /* (the tubes' ends stay on the pools' rims as they grow and beat) */
        int32_t e, j;
        for (j = 0; j < 6; j++)
            tube[k][j] = BAL_TUBE[k][j];
        for (e = 0; e < 2; e++) {
            const int16_t *pl = BAL_POOL[ENDS[k][e]];
            int32_t f = sz * (100 + h) / 100;    /* (the pool's size now, Q8 of its drawn size) */
            tube[k][e * 4] = (int16_t)(pl[0] + (BAL_TUBE[k][e * 4] - pl[0]) * f / 256);
            tube[k][e * 4 + 1] = (int16_t)(pl[1] + (BAL_TUBE[k][e * 4 + 1] - pl[1]) * f / 256);
        }
    }
    /* the tubes: two walls, squeezed by the tension, a bulge running with the heart */
    for (k = 0; k < 3; k++) {
        int32_t u, px0 = 0, py0 = 0, px1 = 0, py1 = 0, pd = 0;
        for (u = 0; u <= 256; u += 16) {
            int32_t x, y, x2, y2, nx, ny, len, ww, sq;
            bal_point(tube[k], u, &x, &y);
            bal_point(tube[k], u < 256 ? u + 4 : u - 4, &x2, &y2);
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
            bal_point(tube[k], (int32_t)(p >> 24), &x, &y);
            fu_dot(x >> 4, y >> 4, 1, T_ACCENT);
        }
    }
    /* the pools: beating with the heart, the water moving */
    for (k = 0; k < 3; k++) {
        int32_t cx = BAL_POOL[k][0] << 4, cy = BAL_POOL[k][1] << 4;
        int32_t rx = (BAL_POOL[k][2] * sz >> 8) * (100 + h) / 100, ry = (BAL_POOL[k][3] * sz >> 8) * (100 + h) / 100;
        int32_t u, px = 0, py = 0;
        fu_wash(cx >> 4, cy >> 4, rx, ry, fu_water_wash());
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


/* ============================================================ the modules ===
 * Each module page a drawing after the pages chosen for it (the user's selection; the reading as synth controls is
 * a design, not the drawings' meaning). The knobs and what sounds have their places in it; no numbers. */

/* a figure from the bathing pages: head, body, arms (Q4, s: its size in px) */
static void fu_figure(int32_t x, int32_t y, int32_t s, int32_t arms, uint16_t c)
{
    fu_ellipse(x, y - s * 26, s * 6, s * 6, 12, c);
    fu_line(x, y - s * 19, x, y, c);
    fu_line(x, y - s * 16, x - s * 12, y - s * 6 - arms, c);
    fu_line(x, y - s * 16, x + s * 12, y - s * 6 - arms, c);
}

/* ADSR, after the herbal page f9v: the envelope as pools and tubes, its own shape. Water pours in (A:
 * the steeper and wider the stream, the shorter), runs down a tube (D: its length), stands in a pool (S: its water
 * level) and drains away (R: the drain's length). The voices are figures where their envelope is now */
static void mod_adsr(uint32_t t)
{
    int32_t A = sys.adsr[0], D = sys.adsr[1], S = sys.adsr[2], R = sys.adsr[3], k;
    int32_t x0 = 14, xa = x0 + 14 + A * 42 / 127, xd = xa + 10 + D * 42 / 127, xs = xd + 46, xr = xs + 10 + R * 42 / 127;
    int32_t ytop = 40, ybot = 206, ys = ybot - S * (ybot - ytop) / 127;
    int32_t px[5], py[5];
    px[0] = x0; py[0] = ybot; px[1] = xa; py[1] = ytop; px[2] = xd; py[2] = ys; px[3] = xs; py[3] = ys;
    px[4] = xr; py[4] = ybot;
    for (k = 0; k < 4; k++) {                    /* four living channels: their edges swell and taper */
        int32_t s, lx = px[k] << 4, ly = py[k] << 4, rx = lx, ry = ly;
        for (s = 1; s <= 8; s++) {
            int32_t bend = fu_sin((uint32_t)s * 0x10000000u,
                                  (3 << 4) + (k == 1 ? D / 24 : k == 3 ? R / 28 : A / 32) * 4);
            int32_t x = (px[k] + (px[k + 1] - px[k]) * s / 8) << 4;
            int32_t y = (py[k] + (py[k + 1] - py[k]) * s / 8) << 4;
            int32_t w = 2 + (k == 0 ? (8 - s) / 3 : k == 3 ? s / 4 : 1);
            y += bend;
            if (s == 1) {
                lx = px[k] << 4; ly = (py[k] << 4) - (w << 4);
                rx = px[k] << 4; ry = (py[k] << 4) + (w << 4);
            }
            fu_line(lx, ly, x, y - (w << 4), T_THEME);
            fu_line(rx, ry, x, y + (w << 4), T_THEME);
            lx = x; ly = y - (w << 4); rx = x; ry = y + (w << 4);
        }
    }
    /* Four marginal stage marks keep the envelope legible as four distinct events, not one falling contour.
     * They are static manuscript glyphs rather than a modern ADSR bar/label row; live voice figures show the current stage. */
    {
        static const uint8_t mark[4] = {2u, 7u, 4u, 12u};
        int32_t mx[4] = {(x0 + xa) / 2, (xa + xd) / 2, (xd + xs) / 2, (xs + xr) / 2};
        for (k = 0; k < 4; k++) {
            uint16_t ink = T_MID;
            fu_glyph(mx[k] - 3, 220, mark[k], ink);
            fu_dot(mx[k], 229, 1, ink);
        }
    }
    fu_ellipse(xa << 4, ytop << 4, 16 << 4, 7 << 4, 24, T_THEME);   /* the top pool (the peak) */
    fu_ellipse(((xd + xs) / 2) << 4, ys << 4, ((xs - xd) / 2 + 10) << 4, 9 << 4, 28, T_THEME);   /* the sustain pool */
    fu_ellipse(xr << 4, (ybot + 6) << 4, 18 << 4, 6 << 4, 24, T_MID);   /* where it drains */
    for (k = 0; k < 7; k++) {                    /* the stream in: wide and fast for a short attack */
        int32_t w = 1 + (127 - A) / 32, y = ytop + 8 + (k * 22 + (int32_t)(t / (20u + (uint32_t)A))) % 150;
        if (y < ybot)
            fu_line((x0 - w + k % 3) << 4, y << 4, (x0 + w + k % 3) << 4, (y + 6) << 4, T_MID);
    }
    {   /* the water in the sustain pool, waving */
        int32_t u, ppx = 0, ppy = 0;
        for (u = 0; u <= 12; u++) {
            int32_t x = (xd - 6 + u * (xs - xd + 12) / 12) << 4, y = (ys << 4) + fu_sin(t * 1500000u + (uint32_t)u * 0x20000000u, 20);
            if (u)
                fu_line(ppx, ppy, x, y, T_ACCENT);
            ppx = x;
            ppy = y;
        }
    }
    for (k = 0; k < (int32_t)NVOICE; k++) {      /* the voices, each where its envelope is */
        const voice_t *vo = &voice[k];
        int32_t e = vo->env >> 14, fx, fy;       /* (e 0..1024) */
        if (vo->stage == ST_OFF)
            continue;
        if (vo->stage == ST_ATK) {
            fx = x0 + (xa - x0) * e / 1024;
            fy = ybot - (ybot - ytop) * e / 1024;
        } else if (vo->stage == ST_DEC) {
            int32_t f = clamp((1024 - e) * 1024 / (1025 - S * 1024 / 127), 0, 1024);
            fx = xa + (xd - xa) * f / 1024;
            fy = ytop + (ys - ytop) * f / 1024;
        } else if (vo->stage == ST_SUS) {
            fx = xd + 8 + (k * 9) % (xs - xd - 8 > 8 ? xs - xd - 8 : 8);
            fy = ys;
        } else {
            int32_t f = clamp(1024 - e * 1024 / (S * 8 + 8), 0, 1024);
            fx = xs + (xr - xs) * f / 1024;
            fy = ys + (ybot - ys) * f / 1024;
        }
        fu_figure(fx << 4, (fy - 2) << 4, 8, vo->stage == ST_REL ? 0 : 48, vo->stage == ST_REL ? T_MID : T_TEXT);
    }
}

/* VCA, after the pharmacy pages (f88r - f102v): a jar. Its mouth the LEVEL, its body's shape the CURVE (log: full at
 * the shoulder; exp: a narrow neck over a deep belly), its contents what sounds now; small jars below are the
 * voices, filled as VELO lets their velocity in; DRIVE makes it overflow */
static void mod_vca(uint32_t t)
{
    int32_t lvl = sys.vca[0], cur = sys.vca[1] - 64, velo = sys.vca[2], drive = sys.vca[3], y, k, sum = 0, loud;
    int32_t top = 46, bot = 186, mouth = 8 + lvl * 22 / 127, wl[2], fill;
    uint32_t nv = fu_voices(&sum, &loud);
    for (y = top; y <= bot; y += 4) {            /* the jar's two sides, from its profile */
        int32_t f = (y - top) * 1024 / (bot - top);   /* 0 at the mouth .. 1024 at the foot */
        int32_t lin = 1024, wdt, side;
        int32_t bell = sine_at((uint32_t)f * 0x00200000u) >> 5;   /* (0 .. 1024 .. 0: the belly) */
        lin = cur >= 0 ? bell * bell / 1024 * (64 + cur) / 64 : (bell + (1024 - f) / 2) * (64 - cur) / 96;
        wdt = mouth + lin * (62 - mouth) / 1024;
        for (side = 0; side < 2; side++) {
            int32_t x = 120 + (side ? wdt : -wdt);
            if (y > top)
                fu_line(wl[side] << 4, (y - 4) << 4, x << 4, y << 4, T_THEME);
            wl[side] = x;
        }
    }
    fu_ellipse(120 << 4, top << 4, mouth << 4, 3 << 4, 20, T_THEME);   /* the mouth */
    fu_line((120 - 40) << 4, bot << 4, (120 + 40) << 4, bot << 4, T_THEME);
    fill = clamp(sum * lvl / 127 * 140 / 512, 0, bot - top);   /* the contents: what sounds now */
    for (k = 0; k < 9; k++) {                    /* the surface and a few lines of liquid under it */
        int32_t yy = bot - fill + k * 8, half;
        if (yy >= bot)
            break;
        half = 20 + k * 3;
        fu_line((120 - half) << 4, (yy << 4) + fu_sin(t * 900000u + (uint32_t)k * 0x30000000u, 24), (120 + half) << 4,
                (yy << 4) + fu_cos(t * 900000u + (uint32_t)k * 0x30000000u, 24), k ? T_MID : T_ACCENT);
    }
    if (drive && fill > (bot - top) * 2 / 3)     /* DRIVE: it overflows down the sides */
        for (k = 0; k < drive / 16 + 1; k++) {
            int32_t side = k & 1 ? 1 : -1, yy = top + (int32_t)((t / 12u + (uint32_t)k * 37u) % 120u);
            fu_dot(120 + side * (mouth + 4 + (yy - top) / 3), yy, 1, T_ACCENT);
        }
    for (k = 0; k < (int32_t)NVOICE; k++) {      /* the small jars: the voices, VELO lets their velocity show */
        const voice_t *vo = &voice[k];
        int32_t cx = 22 + k * 28, f = 0, g;
        fu_ellipse(cx << 4, 218 << 4, 9 << 4, 12 << 4, 16, vo->stage == ST_OFF ? T_DIM : T_THEME);
        if (vo->stage == ST_OFF)
            continue;
        g = 128 - velo * (127 - (int32_t)vo->vel) / 127;
        f = (vo->env >> 16) * g / 128 * 20 / 256;
        fu_line((cx - 6) << 4, (228 - f) << 4, (cx + 6) << 4, (228 - f) << 4, T_ACCENT);
    }
    for (k = 0; k < 2; k++) {                    /* roots beside it, as on the pages */
        int32_t bx = k ? 214 : 26, j;
        for (j = 0; j < 4; j++)
            fu_line(bx << 4, 70 << 4, (bx + (j - 1) * 6 + (k ? -4 : 4)) << 4, (110 + j * 9) << 4, T_MID);
        fu_ellipse(bx << 4, 62 << 4, 7 << 4, 9 << 4, 14, T_MID);
    }
    (void)nv;
}

/* ------------------------------------------- the harmonic walkers (v0.2.9) --- */
/* CUBE DANCE, as a cosmological roundel (after f68r, f57v): the four augmented triads are four suns at the
 * quarters, between each two a ring of six stars, a hexatonic cycle (majors toward one sun, minors toward the other);
 * the lines are the semitone steps. The chord sounding a lit star with a halo, the loop's chords small marks, the
 * stars holding the key played tinted (where the dance is pulled). WANDER: the outer rim's script stirs. */
static void hc_node_xy(int32_t kind, int32_t *x, int32_t *y)   /* (px) where a triad sits in the roundel */
{
    int32_t r = kind >> 2, q = kind & 3, j = r % 4, pos, a6;
    uint32_t a;
    if (q == 2) {                                /* a sun: at the quarter j */
        a = (uint32_t)j * 0x40000000u - 0x40000000u;
        *x = 120 + (fu_cos(a, 92 << 4) >> 4);
        *y = 120 + (fu_sin(a, 92 << 4) >> 4);
        return;
    }
    /* the ring of H_j between sun j (its majors) and sun j - 1 (its minors), at the eighth j - 1/2 */
    a = (uint32_t)j * 0x40000000u - 0x40000000u - 0x20000000u;
    pos = (r / 4) % 3;                           /* (the three roots of the cycle: j, j + 4, j + 8) */
    a6 = 2 * ((3 - pos) % 3) + q;                /* (round the ring as the cycle goes: C c Ab ab E e, P and L in turn) */
    {
        int32_t cx = 120 + (fu_cos(a, 62 << 4) >> 4), cy = 120 + (fu_sin(a, 62 << 4) >> 4);
        uint32_t b = a + 0x40000000u + (uint32_t)a6 * (0xFFFFFFFFu / 6u) + 0x15555555u;
        *x = cx + (fu_cos(b, 26 << 4) >> 4);
        *y = cy + (fu_sin(b, 26 << 4) >> 4);
    }
}
static int hc_holds(int32_t kind, uint32_t pc)    /* does the triad hold the pitch class */
{
    int32_t r = kind >> 2, q = kind & 3, i;
    static const int8_t IV[3][3] = {{0, 4, 7}, {0, 3, 7}, {0, 4, 8}};
    for (i = 0; i < 3; i++)
        if ((uint32_t)((r + IV[q][i]) % 12) == pc)
            return 1;
    return 0;
}
static void mod_cube(uint32_t t)
{
    int32_t k, kind_now = hc_ok ? hc_kind(hc_v) : -1, len = sys.seq[0] >= 8u ? 1 + (sys.seq[0] - 8) * 15 / 119 : 0;
    uint32_t pull = pl_n ? pl_held[pl_n - 1u] % 12u : 12u;
    int32_t wander = sys.seq[3];
    fu_ellipse(120 << 4, 120 << 4, 112 << 4, 112 << 4, 64, T_THEME);   /* the rim, and its script stirring (WANDER) */
    fu_ellipse(120 << 4, 120 << 4, 104 << 4, 104 << 4, 64, T_MID);
    for (k = 0; k < 24; k++) {
        uint32_t a = (uint32_t)k * (0xFFFFFFFFu / 24u) + (uint32_t)wander * (t / 64u) * 400u;
        fu_glyph(120 + (fu_cos(a, 108 << 4) >> 4) - 2, 120 + (fu_sin(a, 108 << 4) >> 4) - 3,
                 fu_hash((uint32_t)k * 131u + (wander > 20 ? t / 1500u : 0u)) % 8u, T_DIM);
    }
    for (k = 0; k < 28; k++) {                   /* the semitone steps: each triad to its neighbours */
        int32_t kind = k < 24 ? (k >> 1) * 4 + (k & 1) : (k - 24) * 4 + 2, x0, y0, x1, y1, rr = kind >> 2;
        if (kind & 2)
            continue;
        hc_node_xy(kind, &x0, &y0);
        {   /* P and L in the ring; the step to its sun */
            int32_t p = (kind & 1) ? rr * 4 : rr * 4 + 1;
            int32_t l = (kind & 1) ? ((rr + 8) % 12) * 4 : ((rr + 4) % 12) * 4 + 1;
            int32_t sun = (kind & 1) ? (((rr + 11) % 12) % 4) * 4 + 2 : (rr % 4) * 4 + 2;
            hc_node_xy(p, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_TINT);
            hc_node_xy(l, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_TINT);
            hc_node_xy(sun, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_DIM);
        }
    }
    for (k = 0; k < 4; k++) {                    /* the four suns: faces with rays */
        int32_t x, y, j;
        hc_node_xy(k * 4 + 2, &x, &y);
        fu_ellipse(x << 4, y << 4, 9 << 4, 9 << 4, 16, kind_now == k * 4 + 2 ? T_ACCENT : T_THEME);
        for (j = 0; j < 8; j++) {
            uint32_t a = (uint32_t)j * 0x20000000u + t * 9000u;
            fu_line((x << 4) + fu_cos(a, 11 << 4), (y << 4) + fu_sin(a, 11 << 4), (x << 4) + fu_cos(a, 15 << 4),
                    (y << 4) + fu_sin(a, 15 << 4), kind_now == k * 4 + 2 ? T_ACCENT : T_MID);
        }
        fu_dot(x - 3, y - 2, 1, T_MID);
        fu_dot(x + 3, y - 2, 1, T_MID);
    }
    for (k = 0; k < 24; k++) {                   /* the stars: majors larger, minors smaller */
        int32_t kind = (k >> 1) * 4 + (k & 1), x, y, s = (k & 1) ? 3 : 4;
        uint16_t c = kind == kind_now ? T_ACCENT : pull < 12u && hc_holds(kind, pull) ? T_TEXT : T_MID;
        hc_node_xy(kind, &x, &y);
        fu_line((x - s) << 4, y << 4, (x + s) << 4, y << 4, c);
        fu_line(x << 4, (y - s) << 4, x << 4, (y + s) << 4, c);
        if (!(k & 1))
            fu_ellipse(x << 4, y << 4, 2 << 4, 2 << 4, 8, c);
        if (kind == kind_now)                    /* the halo: breathing slowly */
            fu_ellipse(x << 4, y << 4, (8 << 4) + fu_sin(t * 300000u, 20), (8 << 4) + fu_sin(t * 300000u, 20), 16, T_ACCENT);
    }
    for (k = 0; k < len && k < 16; k++)          /* the loop: a small mark by each of its chords */
        if (hc_have[k]) {
            int32_t kind = hc_kind(hc_loop[k]), x, y;
            if (kind < 0)
                continue;
            hc_node_xy(kind, &x, &y);
            fu_dot(x + 6, y + 5, 1, T_ACCENT);
        }
}

/* TONNETZ, as a lattice of cells (after the rosettes, f86v): the pitch classes on a lattice of fifths across and
 * thirds up; each triangle a triad (pointing up: major, down: minor). The chord sounding washed, the loop's path
 * drawn through the cells it passes (WORD), where it begins a small star; the note of the key played ringed */
#define TZ_D 30
static void tz_xy(int32_t i, int32_t j, int32_t *x, int32_t *y)   /* (px) lattice node i (thirds up), j (fifths) */
{
    *x = 120 + j * TZ_D + i * TZ_D / 2;
    *y = 120 - i * TZ_D * 26 / 30;
}
static int32_t tz_pc(int32_t i, int32_t j) { return ((7 * j + 4 * i) % 12 + 24) % 12; }
static void tz_cell(int32_t kind, int32_t nx, int32_t ny, int32_t *cx, int32_t *cy, int32_t *ci, int32_t *cj)
{   /* the triangle of a triad nearest (nx, ny): its centre, and its root node */
    int32_t i, j, best = 1 << 30, r = kind >> 2;
    *cx = 120; *cy = 120; *ci = 0; *cj = 0;
    for (i = -4; i <= 4; i++)
        for (j = -6; j <= 6; j++) {
            int32_t x0, y0, x1, y1, x2, y2, mx, my, d;
            if (tz_pc(i, j) != r)
                continue;
            tz_xy(i, j, &x0, &y0);
            tz_xy(i, j + 1, &x1, &y1);
            if (kind & 1) tz_xy(i - 1, j + 1, &x2, &y2);
            else tz_xy(i + 1, j, &x2, &y2);
            mx = (x0 + x1 + x2) / 3; my = (y0 + y1 + y2) / 3;
            d = (mx - nx) * (mx - nx) + (my - ny) * (my - ny);
            if (d < best) { best = d; *cx = mx; *cy = my; *ci = i; *cj = j; }
        }
}
static void mod_tonnetz(uint32_t t)
{
    int32_t i, j, k, len = sys.seq[0] >= 8u ? 1 + (sys.seq[0] - 8) * 15 / 119 : 0, px = 120, py = 120, cx, cy, ci, cj;
    int32_t kind_now = hc_ok ? hc_kind(hc_v) : -1;
    uint32_t pull = pl_n ? pl_held[pl_n - 1u] % 12u : 12u;
    for (i = -4; i <= 4; i++)                    /* the lattice: fifths, major thirds, minor thirds */
        for (j = -6; j <= 5; j++) {
            int32_t x0, y0, x1, y1;
            tz_xy(i, j, &x0, &y0);
            tz_xy(i, j + 1, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_TINT);
            tz_xy(i + 1, j, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_TINT);
            tz_xy(i + 1, j - 1, &x1, &y1); fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_TINT);
        }
    if (kind_now >= 0 && (kind_now & 3) != 2) {  /* the chord sounding: its cell washed and outlined */
        int32_t x0, y0, x1, y1, x2, y2;
        tz_cell(kind_now, 120, 120, &cx, &cy, &ci, &cj);
        tz_xy(ci, cj, &x0, &y0);
        tz_xy(ci, cj + 1, &x1, &y1);
        if (kind_now & 1) tz_xy(ci - 1, cj + 1, &x2, &y2);
        else tz_xy(ci + 1, cj, &x2, &y2);
        fu_wash(cx, cy, 9, 7, fu_green_wash());
        fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_ACCENT);
        fu_line(x1 << 4, y1 << 4, x2 << 4, y2 << 4, T_ACCENT);
        fu_line(x2 << 4, y2 << 4, x0 << 4, y0 << 4, T_ACCENT);
        px = cx; py = cy;
    }
    {   /* the loop's path, from where it begins, each cell the nearest to the one before */
        int32_t lx = -1, ly = -1, k0 = hc_kind(hc_start);
        if (hc_ok && k0 >= 0) {
            tz_cell(k0, px, py, &lx, &ly, &ci, &cj);
            fu_line((lx - 4) << 4, ly << 4, (lx + 4) << 4, ly << 4, T_ACCENT);   /* (its star) */
            fu_line(lx << 4, (ly - 4) << 4, lx << 4, (ly + 4) << 4, T_ACCENT);
        }
        for (k = 1; k < len && k < 16 && lx >= 0; k++) {
            int32_t kind = hc_have[k] ? hc_kind(hc_loop[k]) : -1, nx, ny;
            if (kind < 0 || (kind & 3) == 2)
                break;
            tz_cell(kind, lx, ly, &nx, &ny, &ci, &cj);
            fu_line(lx << 4, ly << 4, nx << 4, ny << 4, T_THEME);
            fu_dot(nx, ny, 1, T_THEME);
            lx = nx; ly = ny;
        }
    }
    for (i = -4; i <= 4; i++)                    /* the nodes: small rosettes, turning very slowly */
        for (j = -6; j <= 6; j++) {
            int32_t x, y, pc = tz_pc(i, j), in = kind_now >= 0 && hc_holds(kind_now, (uint32_t)pc);
            uint32_t a = t * 2000u + (uint32_t)pc * 0x15555555u;
            tz_xy(i, j, &x, &y);
            if (x < -8 || x > 248 || y < -8 || y > 248)
                continue;
            fu_line((x << 4) + fu_cos(a, 3 << 4), (y << 4) + fu_sin(a, 3 << 4), (x << 4) - fu_cos(a, 3 << 4),
                    (y << 4) - fu_sin(a, 3 << 4), in ? T_ACCENT : T_MID);
            fu_line((x << 4) - fu_sin(a, 3 << 4), (y << 4) + fu_cos(a, 3 << 4), (x << 4) + fu_sin(a, 3 << 4),
                    (y << 4) - fu_cos(a, 3 << 4), in ? T_ACCENT : T_MID);
            if ((uint32_t)pc == pull)
                fu_ellipse(x << 4, y << 4, 5 << 4, 5 << 4, 12, T_MID);
        }
}

/* DUAL (the ARP), after the zodiac roundels with their two figures: the circle of fifths, the axis between the tonic
 * and its fifth across it, a sun above it (the overtones, major) and a moon below (the undertones, minor). The notes
 * held stand on the circle, their mirrors across the axis, a thread from each to its mirror; the note sounding lit */
static uint32_t dual_angle(int32_t pc, int32_t tpc)   /* on the circle of fifths, the axis upright */
{
    int32_t f = ((pc - tpc) * 7 % 12 + 12) % 12;   /* (fifths from the tonic: 0 the tonic, 1 its fifth) */
    return (uint32_t)f * (0xFFFFFFFFu / 12u) - 0x40000000u - 0xFFFFFFFFu / 24u + 0x80000000u;
}
static void mod_dual(uint32_t t)
{
    int32_t k, on = sys.arp[0] >= 16u, ax = sys.arp[2], tpc, lo = 127;
    int32_t cx = 120 << 4, cy = 120 << 4;
    for (k = 0; k < (int32_t)pl_n; k++)
        if (pl_held[k] < lo) lo = pl_held[k];
    tpc = ax <= 10 ? (lo < 127 ? lo % 12 : 0) : (ax - 11) * 12 / 117;
    fu_ellipse(cx, cy, 98 << 4, 98 << 4, 64, T_THEME);
    fu_ellipse(cx, cy, 86 << 4, 86 << 4, 64, T_MID);
    for (k = 0; k < 12; k++) {                   /* the twelve: a small glyph each */
        uint32_t a = dual_angle(k, 0) + 0xFFFFFFFFu / 24u;
        fu_line(cx + fu_cos(a, 86 << 4), cy + fu_sin(a, 86 << 4), cx + fu_cos(a, 98 << 4), cy + fu_sin(a, 98 << 4), T_MID);
    }
    {   /* the axis, upright, between the tonic and its fifth; it turns as AXIS or the lowest note moves */
        fu_line(120 << 4, 12 << 4, 120 << 4, 228 << 4, T_ACCENT);
        fu_ellipse(120 << 4, 22 << 4, 10 << 4, 10 << 4, 16, T_ACCENT);   /* the sun: overtones */
        for (k = 0; k < 8; k++) {
            uint32_t a = (uint32_t)k * 0x20000000u + t * 6000u;
            fu_line((120 << 4) + fu_cos(a, 12 << 4), (22 << 4) + fu_sin(a, 12 << 4), (120 << 4) + fu_cos(a, 16 << 4),
                    (22 << 4) + fu_sin(a, 16 << 4), T_ACCENT);
        }
        fu_ellipse(120 << 4, 218 << 4, 10 << 4, 10 << 4, 16, T_THEME);   /* the moon: undertones */
        fu_ellipse(124 << 4, 216 << 4, 8 << 4, 8 << 4, 14, T_BG);
    }
    for (k = 0; k < (int32_t)pl_n; k++) {        /* the notes held and their mirrors, a thread between */
        int32_t pc = pl_held[k] % 12, mpc = ((2 * tpc + 7 - pc) % 12 + 12) % 12;
        uint32_t a = dual_angle(pc, tpc), b = dual_angle(mpc, tpc);
        int32_t x0 = cx + fu_cos(a, 74 << 4), y0 = cy + fu_sin(a, 74 << 4), x1 = cx + fu_cos(b, 74 << 4), y1 = cy + fu_sin(b, 74 << 4);
        fu_line(x0, y0, x1, y1, T_TINT);
        fu_figure(x0, y0 + (7 << 4), 7, 20, T_TEXT);   /* (the note: a figure; its mirror, arms the other way) */
        fu_figure(x1, y1 + (7 << 4), 7, -20, T_MID);
    }
    if (on && pl_on != KB_SILENT) {              /* the note sounding: a lit star, a hand from the middle */
        uint32_t a = dual_angle(pl_on % 12, tpc);
        int32_t x = cx + fu_cos(a, 74 << 4), y = cy + fu_sin(a, 74 << 4);
        fu_line(cx, cy, x, y, T_ACCENT);
        fu_ellipse(x, y, 6 << 4, 6 << 4, 12, T_ACCENT);
    }
    fu_ellipse(cx, cy, 12 << 4, 12 << 4, 16, T_ACCENT);
}

/* SLOPE (v0.3.0), after the hills and pipes of the bathing pages: a hill drawn as RISE and FALL make it (the longer
 * the time, the gentler and wider the side), as high as DEPTH sends it (under 64 it is a basin, the hill upside
 * down). A figure climbs it where the SLOPE is now; from the summit a pipe runs to the vessel at the right, which is
 * where it goes (DEST: eight vessels, the one fed full of water). CYCLE: a ring over the hill; FOLLOW: a stair (the
 * keyboard) under it; TRIGGER: a single spark at the foot */
#define SL_SM(k) (48 * (k) * (k) - 2 * (k) * (k) * (k))   /* (a smooth hill: 0 .. 4096 over 0 .. 16) */
static void mod_slope(uint32_t t)
{
    int32_t rise = sys.slope[0], fall = sys.slope[1], depth = (int32_t)sys.slope[2] - 64, dest = sys.slope[3] * NSL / 128;
    int32_t base = 150, h = depth * 90 / 64, wl = 14 + rise * 66 / 127, wr = 14 + fall * 66 / 127, top = 100, k;
    int32_t x0 = top - wl, x1 = top + wr, v = slope_v, px, py, j;
    uint32_t algo = sys.slope_algo % NSLOPE;
    if (h > -6 && h < 6) h = h < 0 ? -6 : 6;     /* (a little hill even at none: the drawing keeps its shape) */
    fu_line(6 << 4, base << 4, 172 << 4, base << 4, T_MID);   /* the ground */
    for (k = 0; k < 16; k++) {                   /* the hill it could be (DEPTH at its end): faint */
        int32_t hg = h < 0 ? -90 : 90, a0 = x0 + wl * k / 16, a1 = x0 + wl * (k + 1) / 16, b0 = x1 - wr * k / 16,
                b1 = x1 - wr * (k + 1) / 16, y0 = base - hg * SL_SM(k) / 4096, y1 = base - hg * SL_SM(k + 1) / 4096;
        if (k & 1)
            continue;
        fu_line(a0 << 4, y0 << 4, a1 << 4, y1 << 4, T_TINT);
        fu_line(b0 << 4, y0 << 4, b1 << 4, y1 << 4, T_TINT);
    }
    for (k = 0; k < 16; k++) {                   /* the two sides, curved like the pages' hills */
        int32_t a0 = x0 + wl * k / 16, a1 = x0 + wl * (k + 1) / 16, b0 = x1 - wr * k / 16, b1 = x1 - wr * (k + 1) / 16;
        int32_t y0 = base - h * SL_SM(k) / 4096, y1 = base - h * SL_SM(k + 1) / 4096;
        fu_line(a0 << 4, y0 << 4, a1 << 4, y1 << 4, T_THEME);
        fu_line(b0 << 4, y0 << 4, b1 << 4, y1 << 4, T_THEME);
        if (k & 1) {                             /* hatching on the hill, as the ink shades it */
            fu_line(a1 << 4, y1 << 4, a1 << 4, (base - (base - y1) / 3) << 4, T_TINT);
            fu_line(b1 << 4, y1 << 4, b1 << 4, (base - (base - y1) / 3) << 4, T_TINT);
        }
    }
    {   /* the figure: where the SLOPE is now, on the rising side while it rises */
        int32_t f = v * 16 / 32767, side = slope_up || algo == SLOPE_GATE ? 0 : 1;
        if (algo == SLOPE_GATE) {                /* (GATE: up the left while held, down the right after) */
            uint32_t g = 0;
            for (j = 0; j < (int32_t)NVOICE; j++)
                g |= voice[j].stage != ST_OFF && voice[j].stage != ST_REL;
            side = !g;
        }
        px = side ? x1 - wr * f / 16 : x0 + wl * f / 16;
        py = base - h * SL_SM(f) / 4096;
        fu_figure(px << 4, (py - (h >= 0 ? 0 : -14)) << 4, 8, side ? -12 : 12, T_ACCENT);
    }
    {   /* the pipe from the summit to the vessels at the right */
        int32_t sy = base - h, vy = 26 + dest * 24;
        fu_line(top << 4, sy << 4, 184 << 4, sy << 4, T_THEME);
        fu_line(184 << 4, sy << 4, 184 << 4, vy << 4, T_THEME);
        fu_line(184 << 4, vy << 4, 200 << 4, vy << 4, T_THEME);
        for (k = 0; k < NSL; k++) {              /* the eight vessels, the one fed holding water */
            int32_t cy = 26 + k * 24;
            fu_ellipse(212 << 4, cy << 4, 10 << 4, 8 << 4, 14, k == dest ? T_ACCENT : T_MID);
            if (k == dest) {
                int32_t lev = v * 12 / 32767;
                fu_wash(212, cy + 4 - lev / 2, 8, lev / 2 + 1, fu_water_wash());
            }
            fu_glyph(206, cy - 3, (uint32_t)k, k == dest ? T_TEXT : T_DIM);
        }
    }
    if (algo == SLOPE_CYCLE)                     /* CYCLE: a ring over the hill, turning */
        for (k = 0; k < 8; k++) {
            uint32_t a = (uint32_t)k * 0x20000000u + t * 50000u;
            fu_dot(top + (fu_cos(a, 20 << 4) >> 4), base - h - 26 + (fu_sin(a, 8 << 4) >> 4), 1, T_ACCENT);
        }
    else if (algo == SLOPE_FOLLOW)               /* FOLLOW: a stair under the ground, the keys, the last one lit */
        for (k = 0; k < 12; k++)
            fu_rect(20 + k * 12, 170 + (k % 2) * 4, 10, 18 - (k % 2) * 4, k == slope_note % 12 ? T_ACCENT : T_TINT);
    else if (algo == SLOPE_TRIG)                 /* TRIGGER: a spark at the foot */
        for (k = 0; k < 6; k++) {
            uint32_t a = (uint32_t)k * 0x2AAAAAAAu + t * 20000u;
            fu_line(x0 << 4, base << 4, (x0 << 4) + fu_cos(a, 8 << 4), (base << 4) + fu_sin(a, 8 << 4), T_ACCENT);
        }
}

/* SEQ, after the recipe pages (f103r - f116r): lines of script, a star in the margin of each: the steps. The star
 * sounding now lit, red marks for the accents (two: a ratchet), a rest a faint star; the script after it the step's
 * interval; VARIATION rewrites it as it plays */
static void mod_seq(uint32_t t)
{
    int32_t len = sys.seq[0] >= 8u ? 1 + (sys.seq[0] - 8) * 15 / 119 : 0, k, acc = sys.seq[2];
    int32_t form = (sys.seq[3] & 127u) >> 5;
    uint32_t steps = RHYTHM_STEPS[(sys.seq[1] & 127u) * 6u / 128u];
    int32_t now = len ? (int32_t)((beat_count * steps + (uint32_t)(((uint64_t)synth_beat * steps) >> 32)) % (uint32_t)len) : -1;
    (void)t;
    /* Four reading forms: straight recipe, mirrored return, interleaved star and golden spiral. */
    for (k = 0; k < 16; k++) {
        int32_t col = k / 8, row = k % 8, x = 10 + col * 118, y = 22 + row * 27, on = k < len, j, idx = k, iv;
        if (form == 1 && ((beat_count / (uint32_t)(len ? len : 1)) & 1u)) idx = len - 1 - k;
        else if (form == 2 && len) idx = k * 5 % len;
        else if (form == 3 && len) idx = (k * 5 + beat_count / (uint32_t)len) % len;
        iv = on ? seq_int[idx] : -128;
        int32_t s = on ? 4 : 3, w;
        uint16_t c = !on ? T_DIM : k == now ? T_ACCENT : iv == -128 ? T_MID : T_TEXT;
        uint32_t h = fu_hash((uint32_t)idx * 977u + (uint32_t)(iv + 200) * 31u + (uint32_t)form * 0x9E37u);
        fu_line((x - s) << 4, y << 4, (x + s) << 4, y << 4, c);   /* the star */
        fu_line(x << 4, (y - s) << 4, x << 4, (y + s) << 4, c);
        fu_line((x - s + 1) << 4, (y - s + 1) << 4, (x + s - 1) << 4, (y + s - 1) << 4, c);
        fu_line((x - s + 1) << 4, (y + s - 1) << 4, (x + s - 1) << 4, (y - s + 1) << 4, c);
        if (on && iv != -128 && seq_acc[idx] < acc) {   /* the red marks */
            fu_dot(x + 9, y - 6, 1, T_ACCENT);
            if (seq_acc[idx] < acc / 3)
                fu_dot(x + 13, y - 6, 1, T_ACCENT);
        }
        w = iv == -128 ? 20 : 30 + (iv < 0 ? -iv : iv) * 3;   /* the script: as long as the interval is wide */
        for (j = 0; j < w; j += 6) {             /* glyphs: loops and strokes, the same each time for the same step */
            uint32_t g = h >> ((j / 6) % 8 * 4) & 15u;
            int32_t gx = x + 14 + j, gy = y;
            uint16_t gc = on ? (k == now ? T_THEME : T_MID) : T_DIM;
            if (g < 6)
                fu_ellipse((gx + 2) << 4, gy << 4, 2 << 4, 3 << 4, 8, gc);
            else if (g < 11)
                fu_line(gx << 4, (gy + 3) << 4, (gx + 3) << 4, (gy - 4) << 4, gc);
            else
                fu_line(gx << 4, (gy - 2) << 4, (gx + 5) << 4, (gy - 2) << 4, gc);
        }
        if (k == now && pl_n)                    /* (a line under the one sounding) */
            fu_line((x + 12) << 4, (y + 8) << 4, (x + 14 + w) << 4, (y + 8) << 4, T_ACCENT);
    }
}

/* ARP + SEQ: the circle of fifths becomes the pitch orbit; recipe steps, accents and two clocks meet in the logic
 * rosette. Four input nodes (A/B/C/D) feed one centre. The 46 profiles are 23 non-constant gates and inversions. */
static void mod_arp(uint32_t t)
{
    int32_t cx = 120 << 4, cy = 120 << 4, range = 1 + sys.arp[2] * 3 / 127, k, on = sys.arp[0] != 0u, root_pc = 0;
    int32_t mode = !on ? -1 : sys.arp[0] < 16u ? 5 + (sys.arp[0] - 1u) * 4 / 15u : (sys.arp[0] - 16u) * 5 / 112u;
    if (pl_n) {
        uint32_t root = 127u;
        for (k = 0; k < (int32_t)pl_n; k++)
            if (pl_held[k] < root) root = pl_held[k];
        root_pc = (int32_t)(root % 12u);
    }
    for (k = 0; k < range; k++)
        fu_ellipse(cx, cy, (44 + k * 22) << 4, (44 + k * 22) << 4, 48, k ? T_TINT : T_THEME);
    fu_ellipse(cx, cy, 110 << 4, 110 << 4, 64, T_THEME);
    fu_ellipse(cx, cy, 96 << 4, 96 << 4, 64, T_MID);
    for (k = 0; k < 12; k++) {                   /* the twelve segments, a small star in each */
        uint32_t a = (uint32_t)k * (0xFFFFFFFFu / 12u) - 0x40000000u;
        fu_line(cx + fu_cos(a, 96 << 4), cy + fu_sin(a, 96 << 4), cx + fu_cos(a, 110 << 4), cy + fu_sin(a, 110 << 4), T_MID);
        {
            uint32_t m = a + 0xFFFFFFFFu / 24u;
            int32_t sx = (cx + fu_cos(m, 103 << 4)) >> 4, sy = (cy + fu_sin(m, 103 << 4)) >> 4;
            fu_line((sx - 2) << 4, sy << 4, (sx + 2) << 4, sy << 4, T_TEXT);
            fu_line(sx << 4, (sy - 2) << 4, sx << 4, (sy + 2) << 4, T_TEXT);
        }
    }
    fu_ellipse(cx, cy, 16 << 4, 16 << 4, 20, T_ACCENT);   /* the middle */
    for (k = 0; k < (int32_t)pl_n; k++) {        /* the notes held: their pitch class round, their octave out */
        uint32_t a = (uint32_t)(pl_held[k] % 12u) * (0xFFFFFFFFu / 12u) - 0x40000000u + 0xFFFFFFFFu / 24u;
        int32_t r = 44 + (int32_t)((pl_held[k] / 12u) % 4u) * 12;
        fu_dot((cx + fu_cos(a, r << 4)) >> 4, (cy + fu_sin(a, r << 4)) >> 4, 3, T_TEXT);
    }
    if (on && pl_on != KB_SILENT) {              /* the hand, at the note sounding */
        uint32_t a = (uint32_t)(pl_on % 12u) * (0xFFFFFFFFu / 12u) - 0x40000000u + 0xFFFFFFFFu / 24u;
        int32_t r = 44 + (int32_t)((pl_on / 12u) % 4u) * 12 + 10, j;
        uint32_t arc = (1u << 25) + (uint32_t)sys.arp[3] * 0x00200000u;   /* GATE, or LOGIC depth in hybrid mode */
        fu_line(cx, cy, cx + fu_cos(a, r << 4), cy + fu_sin(a, r << 4), T_ACCENT);
        for (j = 0; j < 8; j++)
            fu_line(cx + fu_cos(a - arc / 2 + arc / 8 * (uint32_t)j, 110 << 4), cy + fu_sin(a - arc / 2 + arc / 8 * (uint32_t)j, 110 << 4),
                    cx + fu_cos(a - arc / 2 + arc / 8 * (uint32_t)(j + 1), 110 << 4),
                    cy + fu_sin(a - arc / 2 + arc / 8 * (uint32_t)(j + 1), 110 << 4), T_ACCENT);
    }
    if (on) {                                    /* the way it turns: nine readings, including the fifths orbit */
        int32_t j;
        for (j = 0; j < 4; j++) {
            uint32_t a = (uint32_t)j * 0x40000000u + t * 400000u * (mode == 1 ? 0xFFFFFFFFu : 1u);
            int32_t dir = mode == 1 ? -1 : 1, ax = cx + fu_cos(a, 118 << 4), ay = cy + fu_sin(a, 118 << 4);
            if (mode == 2 && (t / 1000u) & 1u) dir = -dir;
            fu_line(ax, ay, ax + fu_cos(a + (uint32_t)(dir * 0x08000000), 8 << 4) - fu_cos(a, 0),
                    ay + fu_sin(a + (uint32_t)(dir * 0x08000000), 8 << 4), T_MID);
        }
        if (mode == 5) {                           /* INWARD / OUTWARD: the two poles exchange */
            for (j = 0; j < (int32_t)pl_n; j++) {
                uint32_t a = (uint32_t)(pl_held[j] % 12u) * (0xFFFFFFFFu / 12u) - 0x40000000u;
                fu_line(cx, cy, cx + fu_cos(a, (100 - j * 3) << 4), cy + fu_sin(a, (100 - j * 3) << 4), T_TINT);
            }
        } else if (mode == 6) {                    /* OCTAVE FAN: each pitch has its own vertical family */
            for (j = 0; j < (int32_t)range; j++) {
                int32_t x = 48 + j * 48;
                fu_line(x << 4, 38 << 4, x << 4, 202 << 4, T_TINT);
                fu_ellipse(x << 4, 120 << 4, (8 + j * 3) << 4, (22 + j * 5) << 4, 16, T_MID);
            }
        } else if (mode == 7) {                    /* DRIFT: a bounded wandering constellation */
            int32_t x = 120, y = 120;
            for (j = 0; j < 12; j++) {
                uint32_t h = fu_hash((uint32_t)(pl_walk + j * 17u) * 0x9E3779B9u);
                int32_t nx = 120 + (int32_t)(h % 81u) - 40, ny = 120 + (int32_t)((h >> 9) % 81u) - 40;
                fu_line(x << 4, y << 4, nx << 4, ny << 4, T_DIM);
                fu_dot(nx, ny, 1, T_ACCENT);
                x = nx; y = ny;
            }
        } else if (mode == 8) {                    /* CIRCULUS QUINTARUM: the fifths, not chromatic neighbours */
            static const uint8_t fifth[12] = {0, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10, 5};
            for (j = 0; j < 12; j++) {
                uint32_t a = (uint32_t)((fifth[j] + root_pc) % 12) * (0xFFFFFFFFu / 12u) - 0x40000000u + 0xFFFFFFFFu / 24u;
                uint32_t b = (uint32_t)((fifth[(j + 1) % 12] + root_pc) % 12) * (0xFFFFFFFFu / 12u) - 0x40000000u + 0xFFFFFFFFu / 24u;
                int32_t x0 = cx + fu_cos(a, 78 << 4), y0 = cy + fu_sin(a, 78 << 4);
                int32_t x1 = cx + fu_cos(b, 78 << 4), y1 = cy + fu_sin(b, 78 << 4);
                fu_line(x0, y0, x1, y1, T_ACCENT);
                fu_dot(x0 >> 4, y0 >> 4, 2, T_THEME);
            }
        }
    }
    if (on && sys.seq[0] >= 8u) {                /* the joined logic rosette: A recipe, B orbit, C accent, D return */
        int32_t nx[4] = {78, 162, 162, 78}, ny[4] = {78, 78, 162, 162};
        uint32_t profile = sys.matrix_logic[0] % 46u, j;
        for (j = 0; j < 4u; j++) {
            fu_line(cx, cy, nx[j] << 4, ny[j] << 4, T_TINT);
            fu_ellipse(nx[j] << 4, ny[j] << 4, 9 << 4, 9 << 4, 20, j == 0u ? T_ACCENT : T_THEME);
            fu_dot(nx[j], ny[j], 2, T_TEXT);
        }
        fu_ellipse(cx, cy, (profile >= 23u ? 21 : 16) << 4, (profile >= 23u ? 21 : 16) << 4,
                   24, profile >= 23u ? T_ACCENT : T_THEME);
        for (j = 0; j < 6u; j++) {               /* six binary marks: the 46 logic leaves */
            int32_t x = 83 + (int32_t)j * 15;
            fu_line(x << 4, 184 << 4, (x + 9) << 4, 184 << 4, T_DIM);
            fu_dot(x + 4, 184, (profile & (1u << j)) ? 3 : 1,
                   (profile & (1u << j)) ? T_ACCENT : T_MID);
        }
    }
}

/* LFO, after the rosettes foldout (f85v - f86r): nine round places joined by causeways. Four of them are the LFOs
 * (one on each of the folio's knobs: their shape traced round the rim, a point at the phase now, DEPTH the
 * excursion); the middle one their clock; the causeways between light with how close their phases run (SPREAD) */
static void mod_lfo(uint32_t t)
{
    static const int16_t P[9][2] = {{120, 120}, {50, 50}, {190, 50}, {190, 190}, {50, 190}, {120, 30}, {210, 120},
                                    {120, 210}, {30, 120}};
    int32_t k, depth = sys.lfo[1], shape = sys.lfo[3];
    for (k = 1; k < 9; k++) {                    /* the causeways */
        uint16_t c = k <= 4 && depth ? (blk.lfo_val[k - 1] > 16000 ? T_ACCENT : T_MID) : T_TINT;
        fu_line(P[0][0] << 4, P[0][1] << 4, P[k][0] << 4, P[k][1] << 4, c);
    }
    for (k = 5; k < 9; k++)                      /* the four between: rosettes of the phases' spread */
        fu_ellipse(P[k][0] << 4, P[k][1] << 4, (10 + sys.lfo[2] / 16) << 4, (10 + sys.lfo[2] / 16) << 4, 16, T_TINT);
    fu_ellipse(P[0][0] << 4, P[0][1] << 4, 18 << 4, 18 << 4, 24, T_ACCENT);   /* the clock */
    fu_dot(P[0][0] + (fu_cos(lfo_ph[0], 12 << 4) >> 4), P[0][1] + (fu_sin(lfo_ph[0], 12 << 4) >> 4), 2, T_ACCENT);
    for (k = 0; k < 4; k++) {                    /* the four LFOs */
        int32_t cx = P[k + 1][0] << 4, cy = P[k + 1][1] << 4, R = 26, i, ppx = 0, ppy = 0, ex = depth * 12 / 127;
        uint32_t ph0 = lfo_ph[k] + (uint32_t)k * (uint32_t)sys.lfo[2] * (0x40000000u / 127u);
        for (i = 0; i <= 48; i++) {              /* its shape round the rim */
            uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 48u);
            int32_t r = (R << 4) + (lfo_shape(th, (uint32_t)k, (uint32_t)shape) * ex >> 11);
            int32_t x = cx + fu_cos(th - 0x40000000u, r), y = cy + fu_sin(th - 0x40000000u, r);
            if (i)
                fu_line(ppx, ppy, x, y, depth ? T_THEME : T_DIM);
            ppx = x;
            ppy = y;
        }
        fu_ellipse(cx, cy, 8 << 4, 8 << 4, 12, T_MID);
        {   /* where it is now */
            int32_t r = (R << 4) + (blk.lfo_val[k] * ex >> 11);
            fu_dot((cx + fu_cos(ph0 - 0x40000000u, r)) >> 4, (cy + fu_sin(ph0 - 0x40000000u, r)) >> 4, 3, T_ACCENT);
        }
    }
    (void)t;
}


/* ============================================================ the FX atlas ===
 * The FX page: the world of the hybrid playing, after its pages (the user's atlas). FX OFF: the atlas itself, the
 * seven worlds round the rosettes. Each world its own way of moving (fx.c's state drawn: taps, lines, grains). */
static int32_t fu_vis[8];                        /* (fx.vis smoothed once a frame, Q6: calm, no frame-to-frame jitter) */
static void fu_vis_settle(void)
{
    uint32_t k;
    for (k = 0; k < 8u; k++)
        fu_vis[k] += (clamp(fx.vis[k], 0, 60 << 6) - fu_vis[k]) / 6;
}
static int32_t fx_e(uint32_t k) { return clamp(fu_vis[k & 7u] >> 6, 0, 60); }   /* (an energy as a few px) */

static void fx_time(uint32_t t)
{
    /* TIME / ECHO (f71r-f73v): four unequal manuscript paths carry a source
     * mark and its receding copies. Feedback controls the number and spacing
     * of returns; the live modulation position moves the source. */
    static const int16_t RX[4] = {34, 52, 72, 91};
    static const int16_t RY[4] = {25, 43, 61, 77};
    int32_t cx = 120 << 4, cy = 120 << 4, k, fb = clamp(sys.fx[1], 0, 127);
    int32_t returns = 1 + fb / 22;
    for (k = 0; k < 4; k++) {
        int32_t i, px = 0, py = 0;
        uint32_t phase = fx.mod + (uint32_t)k * 0x17000000u;
        int32_t swell = 3 + fb / 30 + fx_e((uint32_t)k) / 18;
        for (i = 0; i <= 56; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 56u);
            int32_t r = (RX[k] << 4) + fu_sin(a * (uint32_t)(2 + k), swell << 4);
            int32_t x = cx + fu_cos(a + (uint32_t)k * 0x08000000u, r);
            int32_t y = cy + fu_sin(a + (uint32_t)k * 0x08000000u,
                                    (RY[k] << 4) + r / 5);
            if (i) fu_line(px, py, x, y, k == 3 ? T_THEME : T_TINT);
            px = x; py = y;
        }
        /* The source and its returns sit on the same irregular orbit. */
        {
            int32_t j;
            for (j = returns; j >= 0; j--) {
                uint32_t echo_phase = phase - (uint32_t)j * (0x05555555u + (uint32_t)fb * 1800000u);
                int32_t x = 120 + fu_cos(echo_phase, RX[k]);
                int32_t y = 120 + fu_sin(echo_phase, RY[k] * 3 / 4);
                uint16_t ink = j == 0 ? T_ACCENT : (j == 1 ? T_MID : T_DIM);
                fu_dot(x, y, j == 0 ? 3 + fx_e((uint32_t)k) / 10 : 1 + (j == 1), ink);
                if (j == 0) fu_line(cx, cy, x << 4, y << 4, T_MID);
            }
        }
    }
    fu_ellipse(cx, cy, 9 << 4, 7 << 4, 18, T_ACCENT);
    (void)t;
}
static void fx_pitch(uint32_t t)
{
    static const int8_t PAIR[8][2] = {{-12, 7}, {3, 7}, {4, 7}, {5, 12}, {7, 12}, {-5, 7}, {12, 19}, {7, 24}};
    const int8_t *pr = PAIR[(sys.fx[0] * 8 / 128) & 7];
    int32_t cx = 120 << 4, cy = 120 << 4, k, j, fb = sys.fx[2];
    /* f67r-f69v: two unequal harmonic bodies. Their distance is the interval; each orbit carries its own echo. */
    for (k = 0; k < 2; k++) {
        int32_t r = 46 + (pr[k] + 12) * 2, i, px = 0, py = 0;
        uint32_t a0 = k ? fx.mod * 3u / 2u + 0x80000000u : fx.mod;
        for (i = 0; i <= 56; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 56u) + (uint32_t)k * 0x10000000u;
            int32_t swell = fu_sin(a * (uint32_t)(3 + k), (4 + fb / 30) << 4);
            int32_t x = cx + fu_sin(a + a0, (r << 4) + swell);
            int32_t y = cy - fu_cos(a + a0, ((r * 3 / 4) << 4) + swell / 2);
            if (i) fu_line(px, py, x, y, k ? T_MID : T_THEME);
            px = x; py = y;
        }
        {
            int32_t x = 120 + fu_sin(a0, r), y = 120 - fu_cos(a0, r * 3 / 4);
            fu_dot(x, y, 3 + fx_e((uint32_t)k) / 8, T_ACCENT);
            for (j = 1; j <= fb / 26; j++) {
                uint32_t e = a0 - (uint32_t)j * 0x0C000000u;
                fu_dot(120 + fu_sin(e, r), 120 - fu_cos(e, r * 3 / 4), 1, T_TINT);
            }
        }
    }
    fu_ellipse(cx, cy, 13 << 4, 9 << 4, 20, T_ACCENT);
    for (k = 0; k < 16; k++) {
        uint32_t h = fu_hash((uint32_t)k + 101u);
        int32_t x = (int32_t)(h % 230u) + 5, y = (int32_t)((h >> 12) % 230u) + 5;
        if ((x - 120) * (x - 120) + (y - 120) * (y - 120) > 115 * 115)
            fu_line((x - 2) << 4, y << 4, (x + 2) << 4, y << 4, T_DIM);
    }
    (void)t;
}
static void fx_space(uint32_t t)                 /* SPACE (f85v - f86r): nine rosettes and their causeways */
{
    static const int16_t P[9][2] = {
        {48, 48}, {120, 42}, {192, 48},
        {48, 120}, {120, 120}, {192, 120},
        {48, 192}, {120, 198}, {192, 192}
    };
    static const uint8_t LINK[12][2] = {
        {0,1},{1,2},{3,4},{4,5},{6,7},{7,8},
        {0,3},{1,4},{2,5},{3,6},{4,7},{5,8}
    };
    int32_t k, size = sys.fx[0], frozen = fx.freeze;
    /* The foldout's bridges are musical paths, not a claim about nine DSP buses. */
    for (k = 0; k < 12; k++) {
        int32_t a = LINK[k][0], b = LINK[k][1], x0 = P[a][0], y0 = P[a][1];
        int32_t x1 = P[b][0], y1 = P[b][1], bend = ((k & 1) ? -1 : 1) * (5 + size / 16);
        int32_t q, px = x0, py = y0, j, gap = 18 + size / 10;
        for (q = 1; q <= 10; q++) {
            int32_t f = q * 10, x = x0 + (x1 - x0) * f / 100;
            int32_t y = y0 + (y1 - y0) * f / 100;
            y += fu_sin((uint32_t)f * 0x00800000u, bend);
            fu_line(px << 4, py << 4, x << 4, y << 4, T_TINT);
            px = x; py = y;
        }
        for (j = 0; j < 4; j++) {
            int32_t f = frozen ? j * 25 : ((int32_t)(t / 7u) + j * gap) % 100;
            int32_t x = x0 + (x1 - x0) * f / 100;
            int32_t y = y0 + (y1 - y0) * f / 100;
            y += fu_sin((uint32_t)f * 0x00800000u, bend);
            fu_dot(x, y, fx_e((uint32_t)(k & 7)) > 8 ? 2 : 1, frozen ? T_TEXT : T_ACCENT);
        }
    }
    /* Each roundel has its own breathing edge; the centre remains the visual anchor. */
    for (k = 0; k < 9; k++) {
        int32_t cx = P[k][0] << 4, cy = P[k][1] << 4;
        int32_t i, px = 0, py = 0, amp = 18 + fx_e((uint32_t)k) * 2;
        for (i = 0; i <= 36; i++) {
            uint32_t th = (uint32_t)i * (0xFFFFFFFFu / 36u);
            int32_t r = (14 << 4) + fu_cos(th * 6u + (frozen ? 0u : t * 420000u), amp);
            int32_t x = cx + fu_cos(th, r), y = cy + fu_sin(th, r);
            if (i) fu_line(px, py, x, y, frozen ? T_TEXT : (k == 4 ? T_ACCENT : T_THEME));
            px = x; py = y;
        }
        fu_ellipse(cx, cy, 5 << 4, 5 << 4, 14, k == 4 ? T_ACCENT : T_MID);
    }
    if (frozen)
        fu_ellipse(120 << 4, 120 << 4, 22 << 4, 22 << 4, 24, T_TEXT);
    for (k = 0; k < fx_e(4) / 4; k++) {
        uint32_t h = fu_hash((uint32_t)k * 7u + t / 900u);
        fu_dot(110 + (int32_t)(h % 20u), 104 - (int32_t)((t / 8u + h) % 65u), 1, T_TEXT);
    }
}
static void fx_matter(uint32_t t)                /* MATTER (f75r - f84v): basins (the resonators), waves their ringing,
                                                  * the flow between them the decay, the colour the tone */
{
    static const int16_t B[3][3] = {{60, 80, 42}, {180, 80, 42}, {120, 180, 70}};
    int32_t k, tone = sys.fx[2], dec = sys.fx[1];
    for (k = 0; k < 3; k++) {
        int32_t cx = B[k][0] << 4, cy = B[k][1] << 4, rx = B[k][2], j;
        fu_ellipse(cx, cy, rx << 4, (rx / 2) << 4, 32, T_THEME);
        for (j = 0; j < 3; j++) {                /* the waves: as high as it rings */
            int32_t u, px = 0, py = 0, amp = fx_e((uint32_t)k) * 3 + 6;
            for (u = -6; u <= 6; u++) {
                int32_t x = cx + u * rx * 16 * (8 - j) / 60;
                int32_t y = cy - ((rx / 4 - j * 5) << 4) + fu_sin(t * 2000000u + (uint32_t)(u + 6) * 0x20000000u + (uint32_t)j * 0x40000000u, amp);
                if (u > -6)
                    fu_line(px, py, x, y, tone > 64 - j * 20 ? T_ACCENT : T_MID);
                px = x;
                py = y;
            }
        }
    }
    for (k = 0; k < 2; k++) {                    /* the flow (the decay: how much runs on) */
        int32_t j;
        {
            int32_t q, x0 = B[k][0] + (k ? -10 : 10), y0 = B[k][1] + 18;
            int32_t x1 = B[2][0] + (k ? 30 : -30), y1 = B[2][1] - 30;
            int32_t bend = k ? 13 : -13, px = x0, py = y0;
            for (q = 1; q <= 12; q++) {
                int32_t f = q * 100 / 12;
                int32_t x = x0 + (x1 - x0) * f / 100;
                int32_t y = y0 + (y1 - y0) * f / 100;
                y += fu_sin((uint32_t)f * 0x00800000u, bend);
                fu_line(px << 4, py << 4, x << 4, y << 4, T_TINT);
                px = x; py = y;
            }
            for (j = 0; j < dec / 24; j++) {
                int32_t f = (int32_t)((t / 10u + (uint32_t)j * 23u) % 100u);
                int32_t x = x0 + (x1 - x0) * f / 100;
                int32_t y = y0 + (y1 - y0) * f / 100;
                y += fu_sin((uint32_t)f * 0x00800000u, bend);
                fu_dot(x, y, 1, T_ACCENT);
            }
        }
    }
}

static void fx_mutation(uint32_t t)
{
    int32_t k, bx = 120 << 4, by = 150 << 4;
    int32_t sway = fx.freeze ? 0 : fu_sin(t * 1100000u, 24);
    /* f86v3: grain memory as a living plant. Branches carry leaves; reversed grains descend as roots. */
    for (k = 0; k < 9; k++) {
        int32_t y0 = 150 - k * 13, y1 = y0 - 13;
        int32_t x0 = 120 + sway * k / 9, x1 = 120 + sway * (k + 1) / 9;
        fu_line(x0 << 4, y0 << 4, x1 << 4, y1 << 4, T_THEME);
        if (k < 7) {
            int32_t side = (k & 1) ? -1 : 1;
            int32_t ex = x1 + side * (22 + k * 2), ey = y1 - 8;
            fu_line(x1 << 4, y1 << 4, ex << 4, ey << 4, T_MID);
            fu_ellipse(ex << 4, ey << 4, (7 + fx_e((uint32_t)k) / 18) << 4, 3 << 4, 12, T_THEME);
        }
    }
    for (k = 0; k < 5; k++) {
        int32_t endx = 120 + (k - 2) * (18 + k * 2);
        int32_t endy = 190 + (k & 1) * 13;
        fu_line(bx, by, endx << 4, endy << 4, T_MID);
        fu_line((endx - 3) << 4, endy << 4, (endx + 2) << 4, (endy + 7) << 4, T_TINT);
    }
    for (k = 0; k < (int32_t)NGRAIN; k++) {
        const fxgrain_t *g = &fx.gr[k];
        int32_t f, side = k & 1 ? -1 : 1, L, x, y, dir;
        if (!g->on) continue;
        f = (int32_t)((g->pos >> 8) * 100u / (g->side ? fx.b.len : fx.a.len));
        L = 5 + (int32_t)(g->len / 460u);
        dir = g->speed < 0 ? 1 : -1;
        x = 120 + side * (8 + f / 3);
        y = g->speed < 0 ? 158 + f / 5 : 145 - (k % 6) * 13;
        {
            int32_t dx = dir > 0 ? L : -L;
            fu_ellipse((x + dx) << 4, (y - L / 2) << 4, (L / 2 + 2) << 4, 3 << 4, 12, T_ACCENT);
            fu_line(x << 4, y << 4, (x + dx) << 4, (y - L / 2) << 4, T_MID);
        }
    }
}
static void fx_texture(uint32_t t)
{
    int32_t k, vowel = sys.fx[0], drive = sys.fx[2], motion = sys.fx[1];
    int32_t cx[4] = {28, 88, 151, 211}, top[4] = {58, 45, 64, 51};
    /* f84v: four unequal resonant organs rise from a shared root.
       Their throats breathe independently; the root carries the common texture. */
    for (k = 0; k < 4; k++) {
        int32_t x = cx[k], y, neck = 4 + vowel * (k + 2) / 38;
        int32_t belly = 17 + fx_e((uint32_t)k) / 5 + drive / 22;
        int32_t left = 0, right = 0, bot = 177 - (k & 1) * 8;
        for (y = top[k]; y <= bot; y += 4) {
            int32_t f = (y - top[k]) * 1024 / (bot - top[k]);
            int32_t bulge = (int32_t)(sine_at((uint32_t)f * 0x00200000u) >> 5);
            int32_t breathe = fu_sin(t * (190000u + (uint32_t)motion * 9000u) + (uint32_t)k * 0x40000000u, 1 + motion / 28);
            int32_t w = neck + bulge * (belly - neck) / 1024 + breathe;
            int32_t lx = x - w, rx = x + w;
            if (y > top[k]) {
                fu_line(left << 4, (y - 4) << 4, lx << 4, y << 4, T_THEME);
                fu_line(right << 4, (y - 4) << 4, rx << 4, y << 4, T_THEME);
            }
            left = lx; right = rx;
        }
        {
            int32_t fill = clamp(fx_e((uint32_t)k) * 2 + 8 + drive / 5, 8, bot - top[k] - 8);
            int32_t yy = bot - fill, q, qx = 0, qy = 0;
            for (q = 0; q <= 10; q++) {
                int32_t xx = x - belly + 2 + (2 * belly - 4) * q / 10;
                int32_t wy = yy + fu_sin(t * (330000u + (uint32_t)k * 80000u) + (uint32_t)q * 0x19999999u,
                                         (1 + drive / 42) << 4);
                if (q) fu_line(qx, qy, xx << 4, wy, T_ACCENT);
                qx = xx << 4; qy = wy;
            }
            fu_ellipse(x << 4, bot << 4, belly << 4, 5 << 4, 18, T_MID);
            fu_ellipse(x << 4, (top[k] - 5) << 4, (neck + 4) << 4, 6 << 4, 14, T_ACCENT);
        }
    }
    /* A branching common root, with pulses travelling in both directions. */
    for (k = 0; k < 3; k++) {
        int32_t x0 = cx[k], x1 = cx[k + 1], y = 193 + fu_sin(t * 210000u + (uint32_t)k * 0x55555555u, 3);
        fu_line(x0 << 4, 184 << 4, x0 << 4, y << 4, T_TINT);
        fu_line(x0 << 4, y << 4, x1 << 4, y << 4, T_THEME);
        fu_line(x1 << 4, y << 4, x1 << 4, 184 << 4, T_TINT);
        fu_dot(x0 + (int32_t)((t / 45u + (uint32_t)k * 11u) % (uint32_t)(x1 - x0 + 1)),
               y, 1 + drive / 80, T_ACCENT);
    }
    fu_ellipse(120 << 4, 216 << 4, (7 + drive / 20) << 4, 4 << 4, 12, T_ACCENT);
}
static void fx_rhythm(uint32_t t)                /* RHYTHM (f103r - f116v): a recipe's score: a star a tap, lit as it
                                                  * echoes; the signs move with the echoes */
{
    int32_t k, stars = sys.fx[2] * 258;
    for (k = 0; k < 8; k++) {
        int32_t y = 30 + k * 25, x = 18, on = fx_star((uint32_t)k, stars), e = fx_e((uint32_t)k), j;
        uint16_t c = !on ? T_DIM : e > 4 ? T_ACCENT : T_TEXT;
        int32_t s = on ? 4 + e / 10 : 3;
        fu_line((x - s) << 4, y << 4, (x + s) << 4, y << 4, c);
        fu_line(x << 4, (y - s) << 4, x << 4, (y + s) << 4, c);
        fu_line((x - s + 1) << 4, (y - s + 1) << 4, (x + s - 1) << 4, (y + s - 1) << 4, c);
        fu_line((x - s + 1) << 4, (y + s - 1) << 4, (x + s - 1) << 4, (y - s + 1) << 4, c);
        if (on && k)
            fu_dot(x + 10, y - 7, 1, T_ACCENT);  /* (the red mark) */
        for (j = 0; j < 22; j++) {               /* the script: its signs travel with the echo */
            uint32_t g = fu_hash((uint32_t)(k * 40 + j)) & 15u;
            int32_t gx = 34 + j * 9 + (on ? (int32_t)((t / 400u + (uint32_t)k * 7u) % 9u) : 0), gy = y;
            uint16_t gc = on ? (e > 2 ? T_THEME : T_MID) : T_DIM;
            if (gx > 232)
                continue;
            if (g < 6)
                fu_ellipse((gx + 2) << 4, gy << 4, 2 << 4, 3 << 4, 8, gc);
            else if (g < 11)
                fu_line(gx << 4, (gy + 3) << 4, (gx + 3) << 4, (gy - 4) << 4, gc);
            else
                fu_line(gx << 4, (gy - 2) << 4, (gx + 5) << 4, (gy - 2) << 4, gc);
        }
    }
}

/* VELLUM PLATE: after the nine-rosette foldout (f85v-86r). Four echoing chambers diffuse into one
 * another; the inner petals show the FDN's four returning paths. */
static void fx_vellum_plate(uint32_t t)
{
    static const int16_t P[9][2] = {{120,120},{56,54},{120,38},{184,54},{202,120},{184,186},{120,202},{56,186},{38,120}};
    int32_t k;
    for (k = 1; k < 9; k++) {
        int32_t x = P[k][0], y = P[k][1], e = fx_e((uint32_t)(k & 3u));
        int32_t r = 9 + e / 5, j, px = 0, py = 0;
        fu_line(120 << 4, 120 << 4, x << 4, y << 4, T_TINT);
        for (j = 0; j <= 32; j++) {
            uint32_t a = (uint32_t)j * 0x08000000u + t * (uint32_t)(3000 + e * 40);
            int32_t rr = (r << 4) + fu_cos(a * 4u, (3 + e / 8) << 4);
            int32_t xx = (x << 4) + fu_cos(a, rr), yy = (y << 4) + fu_sin(a, rr);
            if (j) fu_line(px, py, xx, yy, j < 8 ? T_MID : T_THEME);
            px = xx; py = yy;
        }
        fu_dot(x, y, 1 + e / 20, T_ACCENT);
    }
    (void)t;
    fu_ellipse(120 << 4, 120 << 4, 17 << 4, 17 << 4, 24, T_ACCENT);
    fu_ellipse(120 << 4, 120 << 4, 27 << 4, 27 << 4, 24, T_MID);
}

/* GATED CATHEDRAL: a bathing-page vessel (f78v) enclosed by opening and closing arches. */
static void fx_gated_cathedral(uint32_t t)
{
    int32_t gate = clamp(fx.gate_env >> 7, 0, 100), k;
    for (k = 0; k < 5; k++) {
        int32_t w = 22 + k * 17, h = 42 + k * 21, open = gate * (k + 2) / 7;
        int32_t top = 120 - h + open / 3, bot = 120 + h - open / 3;
        fu_ellipse(120 << 4, 120 << 4, w << 4, h << 4, 32, k == 4 ? T_THEME : T_TINT);
        fu_line((120 - w) << 4, top << 4, (120 - w / 2) << 4, (120 - h / 2) << 4, T_MID);
        fu_line((120 + w) << 4, top << 4, (120 + w / 2) << 4, (120 - h / 2) << 4, T_MID);
        fu_line((120 - w / 2) << 4, (120 + h / 2) << 4, (120 - w) << 4, bot << 4, T_MID);
        fu_line((120 + w / 2) << 4, (120 + h / 2) << 4, (120 + w) << 4, bot << 4, T_MID);
    }
    for (k = 0; k < gate / 5; k++) {
        int32_t y = 44 + (k * 7) % 152;
        fu_line((70 + k % 5 * 5) << 4, y << 4, (170 - k % 5 * 5) << 4, y << 4, T_ACCENT);
    }
    fu_ellipse(120 << 4, 120 << 4, (8 + gate / 10) << 4, (14 + gate / 8) << 4, 18, T_ACCENT);
    (void)t;
}

/* SIX VOICE ENSEMBLE: six unequal astronomical tracks, each with its own orbit and returning star. */
static void fx_six_voice(uint32_t t)
{
    int32_t k;
    for (k = 0; k < 6; k++) {
        int32_t i, px = 0, py = 0, rx = 22 + k * 12, ry = 17 + k * 9;
        uint32_t ph = fx.mod + (uint32_t)k * 0x2AAAAAAAu;
        for (i = 0; i <= 48; i++) {
            uint32_t a = (uint32_t)i * 0x05555555u + ph;
            int32_t swell = fu_sin(a * (uint32_t)(2 + k), (2 + fx_e((uint32_t)k) / 12) << 4);
            int32_t x = (120 << 4) + fu_cos(a, (rx << 4) + swell);
            int32_t y = (120 << 4) + fu_sin(a, (ry << 4) + swell / 2);
            if (i) fu_line(px, py, x, y, k & 1 ? T_MID : T_THEME);
            px = x; py = y;
        }
        fu_dot(120 + fu_cos(ph, rx), 120 + fu_sin(ph, ry), 1 + fx_e((uint32_t)k) / 18, T_ACCENT);
    }
    fu_ellipse(120 << 4, 120 << 4, 8 << 4, 8 << 4, 18, T_ACCENT);
    (void)t;
}


/* TAPE ORBIT: two moving heads around a shared magnetic loop; the trace breathes with tape motion. */
static void fx_tape(uint32_t t)
{
    int32_t k, cx = 120 << 4, cy = 120 << 4, wob = fx_e(0);
    for (k = 0; k < 3; k++) {
        int32_t rx = (38 + k * 22 + wob / 8) << 4, ry = (25 + k * 17) << 4, i, px = 0, py = 0;
        for (i = 0; i <= 48; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 48u) + t * (18000u + (uint32_t)sys.fx[2] * 500u);
            int32_t x = cx + fu_cos(a, rx), y = cy + fu_sin(a, ry);
            if (i) fu_line(px, py, x, y, k == 1 ? T_THEME : T_TINT);
            px = x; py = y;
        }
    }
    for (k = 0; k < 2; k++) {
        uint32_t a = fx.mod * (k ? 3u : 1u) + (k ? 0x80000000u : 0u);
        int32_t x = 120 + fu_cos(a, 65), y = 120 + fu_sin(a, 43);
        fu_line(cx, cy, x << 4, y << 4, T_MID);
        fu_ellipse(x << 4, y << 4, (7 + fx_e((uint32_t)k) / 10) << 4, 7 << 4, 20, T_ACCENT);
    }
    fu_ellipse(cx, cy, 12 << 4, 12 << 4, 24, T_TEXT);
}
static void fx_ensemble(uint32_t t)
{
    int32_t k, x0 = 48;
    for (k = 0; k < 3; k++) {
        int32_t x = x0 + k * 72, y, px = x, py = 42, amp = 5 + fx_e((uint32_t)k) / 5;
        fu_line(x << 4, 30 << 4, x << 4, 207 << 4, T_MID);
        for (y = 34; y <= 206; y += 3) {
            int32_t xx = x + fu_sin(t * (170000u + (uint32_t)k * 65000u) + (uint32_t)y * (700000u + (uint32_t)k * 130000u), amp);
            if (y > 34) fu_line(px << 4, py << 4, xx << 4, y << 4, T_THEME);
            px = xx; py = y;
        }
        fu_ellipse(x << 4, 30 << 4, 9 << 4, 5 << 4, 18, T_ACCENT);
        fu_ellipse(x << 4, 210 << 4, 9 << 4, 5 << 4, 18, T_ACCENT);
    }
    fu_line(48 << 4, 120 << 4, 192 << 4, 120 << 4, T_TINT);
}
static void fx_reverse(uint32_t t)
{
    int32_t k, cx = 120, base = 205;
    fu_line(cx << 4, base << 4, cx << 4, 50 << 4, T_THEME);
    for (k = 0; k < 8; k++) {
        int32_t y = base - k * 19, spread = 12 + k * 5, side;
        for (side = -1; side <= 1; side += 2) {
            int32_t ex = cx + side * spread, ey = y - 9;
            fu_line(cx << 4, y << 4, ex << 4, ey << 4, T_MID);
            fu_ellipse(ex << 4, ey << 4, (4 + fx_e((uint32_t)k) / 12) << 4, 3 << 4, 12, T_ACCENT);
        }
    }
    for (k = 0; k < 18; k++) {
        uint32_t h = fu_hash((uint32_t)k * 17u + t / 400u);
        int32_t x = 28 + (int32_t)(h % 184u), y = 34 + (int32_t)((h >> 9) % 160u);
        fu_dot(x, y, (k & 3) ? 1 : 2, T_TEXT);
    }
    fu_ellipse(cx << 4, base << 4, 18 << 4, 7 << 4, 18, T_THEME);
}
static void fx_harmonic(uint32_t t)
{
    int32_t k, cx = 120 << 4, cy = 120 << 4;
    for (k = 0; k < 2; k++) {
        int32_t i, px = 0, py = 0, rx = 43 + k * 25, ry = 34 + k * 19;
        uint32_t phase = fx.mod * (k ? 3u : 1u) + (k ? 0x80000000u : 0u);
        for (i = 0; i <= 64; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 64u) + phase;
            int32_t swell = fu_sin(a * (uint32_t)(3 + k), (4 + fx_e((uint32_t)k) / 8) << 4);
            int32_t x = cx + fu_cos(a, (rx << 4) + swell);
            int32_t y = cy + fu_sin(a, (ry << 4) + swell / 2);
            if (i) fu_line(px, py, x, y, k ? T_MID : T_THEME);
            px = x; py = y;
        }
        fu_dot(120 + fu_cos(phase, rx), 120 + fu_sin(phase, ry), 3 + fx_e((uint32_t)k) / 10, T_ACCENT);
    }
    for (k = 0; k < 9; k++) {
        int32_t x = 120 + (k - 4) * 13, y = 120 + fu_sin(t * 400000u + (uint32_t)k * 0x1C000000u, 70);
        fu_line(120 << 4, 120 << 4, x << 4, y << 4, T_TINT);
    }
    fu_ellipse(cx, cy, 9 << 4, 9 << 4, 22, T_ACCENT);
}

static void fx_glass(uint32_t t)
{
    int32_t k, cx = 120, cy = 120;
    for (k = 0; k < 4; k++) {
        int32_t i, px = 0, py = 0, rx = 24 + k * 17, ry = 18 + k * 12;
        uint32_t ph = t * (90000u + (uint32_t)k * 37000u) + (uint32_t)k * 0x40000000u;
        for (i = 0; i <= 56; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 56u) + ph;
            int32_t swell = fu_sin(a * (uint32_t)(2 + k), (3 + fx_e((uint32_t)k) / 8) << 4);
            int32_t x = (cx << 4) + fu_cos(a, (rx << 4) + swell);
            int32_t y = (cy << 4) + fu_sin(a, (ry << 4) + swell / 2);
            if (i) fu_line(px, py, x, y, k & 1 ? T_MID : T_THEME);
            px = x; py = y;
        }
        fu_dot(cx + fu_cos(ph, rx), cy + fu_sin(ph, ry), 2 + fx_e((uint32_t)k) / 12, T_ACCENT);
    }
}
static void fx_shimmer(uint32_t t)
{
    int32_t k, cx = 120, cy = 118;
    for (k = 0; k < 4; k++) {
        int32_t i, px = 0, py = 0, r = 22 + k * 19;
        uint32_t ph = t * (65000u + (uint32_t)k * 17000u) + (uint32_t)k * 0x20000000u;
        for (i = 0; i <= 48; i++) {
            uint32_t a = (uint32_t)i * (0xFFFFFFFFu / 48u) + ph;
            int32_t rr = (r << 4) + fu_sin(a * (uint32_t)(3 + k), (5 + fx_e((uint32_t)k) / 10) << 4);
            int32_t x = (cx << 4) + fu_cos(a, rr), y = (cy << 4) + fu_sin(a, rr);
            if (i) fu_line(px, py, x, y, k & 1 ? T_TINT : T_THEME);
            px = x; py = y;
        }
    }
    fu_ellipse(cx << 4, cy << 4, (7 + fx_e(4) / 8) << 4, (7 + fx_e(4) / 8) << 4, 20, T_ACCENT);
}
static void fx_gate(uint32_t t)
{
    int32_t k, cx = 120;
    for (k = 0; k < 8; k++) {
        int32_t y = 28 + k * 26, e = fx_e((uint32_t)k), w = 12 + e / 3;
        uint16_t c = e > 3 ? T_ACCENT : T_THEME;
        fu_line(20 << 4, y << 4, 220 << 4, y << 4, T_DIM);
        fu_line((cx - w) << 4, y << 4, (cx + w) << 4, y << 4, c);
        fu_line(cx << 4, (y - 7) << 4, cx << 4, (y + 7) << 4, T_MID);
        fu_dot(20 + (int32_t)((t / 24u + (uint32_t)k * 23u) % 200u), y, 2 + e / 10, T_ACCENT);
    }
    fu_ellipse(cx << 4, 120 << 4, (10 + fx_e(0) / 5) << 4, 78 << 4, 18, T_TINT);
}
static void fx_formant(uint32_t t)
{
    int32_t k, cx = 120;
    static const int16_t ybase[5] = {55, 82, 116, 153, 187};
    for (k = 0; k < 5; k++) {
        int32_t i, px = 0, py = 0, width = 8 + fx_e((uint32_t)k) / 3;
        for (i = 0; i <= 32; i++) {
            int32_t x = 20 + i * 6;
            int32_t y = ybase[k] + fu_sin(t * (70000u + (uint32_t)k * 19000u) + (uint32_t)i * 0x08000000u,
                                          width);
            if (i) fu_line(px << 4, py << 4, x << 4, y << 4, k & 1 ? T_MID : T_THEME);
            px = x; py = y;
        }
        fu_ellipse((cx + (k - 2) * 25) << 4, ybase[k] << 4, (5 + fx_e((uint32_t)k) / 8) << 4, 5 << 4, 12, T_ACCENT);
    }
}
static void fx_root(uint32_t t) { int32_t k; for(k=0;k<3;k++){ int32_t e=fx_e((uint32_t)k), r=22+k*24, j,px=0,py=0; for(j=0;j<=40;j++){uint32_t a=(uint32_t)j*(0xFFFFFFFFu/40u)+(uint32_t)k*0x15555555u+t*(30000u+(uint32_t)k*13000u); int32_t rr=(r<<4)+fu_sin(a*3u,(4+e/5)<<4); int32_t x=(120<<4)+fu_cos(a,rr),y=(120<<4)+fu_sin(a,rr/2); if(j)fu_line(px,py,x,y,k==1?T_ACCENT:T_THEME);px=x;py=y;} fu_dot(120+fu_cos(t*(30000u+(uint32_t)k*13000u),r),120+fu_sin(t*(30000u+(uint32_t)k*13000u),r/2),2+e/12,T_ACCENT);} }
static void fx_mercury(uint32_t t) { static const int16_t X[3]={58,120,182}; int32_t k; for(k=0;k<3;k++){int32_t e=fx_e((uint32_t)k),rx=18+e/2,ry=10+e/3; fu_ellipse(X[k]<<4,120<<4,rx<<4,ry<<4,28,k==1?T_ACCENT:T_THEME); fu_ellipse(X[k]<<4,120<<4,(rx+8)<<4,(ry+5)<<4,28,T_TINT); fu_line(X[k]<<4,120<<4,(X[(k+1)%3])<<4,(120+fu_sin(t*90000u+(uint32_t)k*0x55555555u,30))<<4,T_MID); } }
static void fx_gravity(uint32_t t) { int32_t k; fu_ellipse(120<<4,120<<4,(18+fx_e(0))<<4,(18+fx_e(0))<<4,36,T_ACCENT); for(k=0;k<5;k++){int32_t r=28+k*18,i,px=0,py=0; for(i=0;i<=48;i++){uint32_t a=(uint32_t)i*(0xFFFFFFFFu/48u)+t*(22000u+(uint32_t)k*9000u); int32_t rr=(r<<4)-fu_cos(a*2u,(fx_e((uint32_t)k)<<4)); int32_t x=(120<<4)+fu_cos(a,rr),y=(120<<4)+fu_sin(a,rr); if(i)fu_line(px,py,x,y,k&1?T_MID:T_THEME);px=x;py=y;} } fu_dot(120+fu_cos(t*20000u,72),120+fu_sin(t*20000u,72),4,T_ACCENT); }
static void fx_organism(uint32_t t) { int32_t k; for(k=0;k<4;k++){int32_t i,px=0,py=0; for(i=0;i<=40;i++){uint32_t a=(uint32_t)i*(0xFFFFFFFFu/40u)+t*(17000u+(uint32_t)k*11000u); int32_t r=(18+k*18)<<4; int32_t x=(120<<4)+fu_cos(a,r+fu_sin(a*(2u+k),(fx_e((uint32_t)k)+5)<<4)),y=(120<<4)+fu_sin(a,r/2+fu_cos(a*(3u+k),(fx_e((uint32_t)k)+4)<<4)); if(i)fu_line(px,py,x,y,k==0?T_ACCENT:T_THEME);px=x;py=y;} } fu_ellipse(120<<4,120<<4,(8+fx_e(4)/3)<<4,(8+fx_e(4)/3)<<4,20,T_ACCENT); }
static void fx_atlas(uint32_t t)                 /* FX OFF: nine connected rosettes, after f85v-86r */
{
    /* This is an effect-family index, not a DSP routing diagram: the live matrix remains six nodes. */
    static const int16_t P[9][2] = {
        {48, 48}, {120, 42}, {192, 48},
        {48, 120}, {120, 120}, {192, 120},
        {48, 192}, {120, 198}, {192, 192}
    };
    int32_t k;
    (void)t;
    /* Causeways first, so every rosette sits visibly within one connected manuscript network. */
    for (k = 0; k < 9; k++) {
        int32_t x = P[k][0], y = P[k][1];
        if ((k % 3) != 2)
            fu_line((x + 15) << 4, y << 4, (P[k + 1][0] - 15) << 4, P[k + 1][1] << 4, T_TINT);
        if (k < 6)
            fu_line(x << 4, (y + 15) << 4, P[k + 3][0] << 4, (P[k + 3][1] - 15) << 4, T_TINT);
    }
    for (k = 0; k < 9; k++) {
        int32_t x = P[k][0], y = P[k][1], petal;
        int32_t r = 11 + fx_e((uint32_t)k) / 5;
        fu_ellipse(x << 4, y << 4, (r + 5) << 4, (r + 5) << 4, 24, k == 4 ? T_ACCENT : T_THEME);
        for (petal = 0; petal < 8; petal++) {
            uint32_t a = (uint32_t)petal * 0x20000000u + (uint32_t)k * 0x071C71C7u;
            int32_t px = x + fu_cos(a, r << 4) / 16;
            int32_t py = y + fu_sin(a, r << 4) / 16;
            fu_ellipse(px << 4, py << 4, 5 << 4, 4 << 4, 12,
                       (petal == 0 && k == 4) ? T_ACCENT : T_MID);
        }
        fu_dot(x, y, k == 4 ? 3 : 2, k == 4 ? T_ACCENT : T_THEME);
    }
}

static void fx_scene(uint32_t t)
{
    if (fx.algo == FX_VELLUM_PLATE) { fx_vellum_plate(t); return; }
    if (fx.algo == FX_GATED_HALL) { fx_gated_cathedral(t); return; }
    if (fx.algo == FX_SIX_VOICE) { fx_six_voice(t); return; }
    switch (FX_WORLD[fx.algo]) {
    case W_TIME: fx_time(t); break;
    case W_PITCH: fx_pitch(t); break;
    case W_SPACE: fx_space(t); break;
    case W_MATTER: fx_matter(t); break;
    case W_MUTATION: fx_mutation(t); break;
    case W_TEXTURE: fx_texture(t); break;
    case W_RHYTHM: fx_rhythm(t); break;
    case W_TAPE: fx_tape(t); break;
    case W_ENSEMBLE: fx_ensemble(t); break;
    case W_REVERSE: fx_reverse(t); break;
    case W_HARMONIC: fx_harmonic(t); break;
    case W_GLASS: fx_glass(t); break;
    case W_SHIMMER: fx_shimmer(t); break;
    case W_GATE: fx_gate(t); break;
    case W_FORMANT: fx_formant(t); break;
    case W_ROOT: fx_root(t); break;
    case W_MERCURY: fx_mercury(t); break;
    case W_GRAVITY: fx_gravity(t); break;
    case W_ORGANISM: fx_organism(t); break;
    default: fx_atlas(t); break;
    }
}

#include "folio_models_ui.c"
#include "yale_folios.h"                    /* generated offline from the checked-in Yale f82v crop */                     /* (the seventeen models of v0.1.4, the FOLD module) */

/* SOURCE FOLIO SEAL: each DSP page carries a small, animated marginal emblem from its own
 * manuscript section. The large illustration remains the main event; this seal is a visual index,
 * not a literal transcription. */
static int32_t fu_seal_x = 120, fu_seal_y = 22;   /* (where the page's layout puts the seal) */
static uint32_t fu_source_folio(void)
{
    uint32_t family = (uint32_t)CHARACTERS[sys.character % NCHAR].osc;
    if (ui_mod == MOD_ADSR) return 9u;
    if (ui_mod == MOD_VCA) return 88u;
    if (ui_mod == MOD_SEQ) return 107u;
    if (ui_mod == MOD_ARP) return 71u;
    if (ui_mod == MOD_LFO) return 68u;
    if (ui_mod == MOD_FOLD) return 49u;
    if (ui_mod == MOD_FILTER) {
        static const uint8_t FW_FOLIO[NFW] = {79, 75, 79, 76, 76, 84, 88, 99, 89};
        return FW_FOLIO[sys.filt_world % NFW];
    }
    if (ui_mod == MOD_ORGAN) return 94u;
    if (ui_mod == MOD_REVERB) {
        /* Four distinct visual families: vessel, architectural space, reflective pool, rising orbit. */
        switch (sys.rev_algo % NREV) {
        case REV_CATHEDRAL: return 85u;
        case REV_SILVER: return 84u;
        case REV_ASCENSION: return 68u;
        default: return 88u;
        }
    }
    if (ui_mod == MOD_SLOPE) return 80u;
    if (ui_mod == MOD_FX) {
        /* Source-folio families for every FX model, in FX enum order. These are visual
           references only: the manuscript's undeciphered text is not assigned DSP meanings. */
        static const uint8_t FX_FOLIO[NFX] = {
            71, 68, 85, 84, 86, 84, 107, 86, 79,
            57, 68, 68, 85, 79, 84, 49, 85, 69,
            84, 49, 69, 84, 86, 85, 85, 84, 68
        };
        return FX_FOLIO[sys.fx_algo % NFX];
    }
    switch (family) {
    case OSC_PHYLLO: return 17u;
    case OSC_ROOTD: return 49u;
    case OSC_BLOOM: return 9u;
    case OSC_CHEBY: return 53u;
    case OSC_RCHAOS: return 49u;
    case OSC_DUAL: return 68u;
    case OSC_ORBFM: return 69u;
    case OSC_ZODIAC: return 71u;
    case OSC_VECTOR: return 70u;
    case OSC_HFOLD: return 86u;
    case OSC_XMOD: return 85u;
    case OSC_MODAL: return 84u;
    case OSC_FRACTAL: return 86u;
    case OSC_HYDRO: return 76u;
    case OSC_TUBE: return 82u;
    case OSC_MPULSE: return 68u;
    case OSC_COMPLEX: return 85u;
    case OSC_ANIMISTIC: return 84u;
    case OSC_TRIPTYCH: return 85u;
    case OSC_CASCADE: return 76u;
    case OSC_MEDICINE: return 90u;
    case OSC_RELIGION: return 85u;
    /* The seven Serge-derived models have their own manuscript anchors.
       These are visual references only; no meaning is assigned to the script. */
    case OSC_SERGE_TRIPLEX: return 85u; /* three joined roundels: f85v-86r */
    case OSC_SERGE_MIRROR: return 68u;  /* paired celestial paths: f68r */
    case OSC_SERGE_RUNG: return 71u;    /* unequal zodiac stations: f71r */
    case OSC_SERGE_TRIPLE: return 82u;  /* bathing figures, vessels and pool conduits: f82v */
    case OSC_SERGE_SLOPE: return 70u;   /* three circular diagrams across the opening: f70r */
    case OSC_SERGE_WAVEMULT: return 85u;/* nested rosette stages: f85v-86r */
    default: return 3u;
    }
}
/* A source-backed folio is decoded straight into the existing strip canvas.
 * The 2-bit scan stays in flash; no second framebuffer or runtime allocation. */
static void fu_yale_draw_82v(void)
{
    static const uint16_t sepia[4] = {
        RGB(48, 39, 31), RGB(103, 83, 61), RGB(177, 154, 119), RGB(235, 225, 203)
    };
    uint32_t x, y;
    for (y = 0; y < cv_h; y++) {                 /* decode only this LCD strip, not the whole page twice */
        uint32_t page_y = y - cv_oy;
        uint32_t sy = page_y * YALE_82V_HEIGHT / 240u;
        for (x = 0; x < cv_w; x++) {
            uint32_t sx = x * YALE_82V_WIDTH / 240u;
            uint32_t p = sy * YALE_82V_WIDTH + sx;
            uint8_t packed = YALE_82V_BITMAP[p >> 2];
            uint8_t level = (uint8_t)((packed >> (6u - ((p & 3u) * 2u))) & 3u);
            cv_pset((int32_t)x, (int32_t)page_y, sepia[level]);
        }
    }
}

/* Boot frontispiece: checked-in Yale Beinecke MS 408 f82v crop.
 * Marginal marks are original decoration, not a transcription or decipherment. */
void ui_splash_yale_page(uint32_t ms)
{
    static const uint16_t sepia[4] = {
        RGB(48, 39, 31), RGB(103, 83, 61), RGB(177, 154, 119), RGB(235, 225, 203)
    };
    static const uint8_t script[7] = {3u, 6u, 1u, 8u, 4u, 9u, 7u};
    const uint16_t gold = 0xD5A5u, gold_dim = 0x8B6Bu, ink = 0x5943u;
    uint32_t x, y, shown = ms > 2700u ? (ms - 2700u) / 190u : 0u;
    int32_t py, n;
    for (y = 0; y < cv_h; y++) {
        py = (int32_t)y - cv_oy;
        if (py < 47 || py >= 207) continue;
        for (x = 40u; x < 200u; x++) {
            uint32_t sx = (x - 40u) * YALE_82V_WIDTH / 160u;
            uint32_t sy = (uint32_t)(py - 47) * YALE_82V_HEIGHT / 160u;
            uint32_t p = sy * YALE_82V_WIDTH + sx;
            uint8_t packed = YALE_82V_BITMAP[p >> 2];
            uint8_t level = (uint8_t)((packed >> (6u - ((p & 3u) * 2u))) & 3u);
            cv_pset((int32_t)x, py, sepia[level]);
        }
    }
    fu_line(32 << 4, 39 << 4, 208 << 4, 39 << 4, gold_dim);
    fu_line(32 << 4, 215 << 4, 208 << 4, 215 << 4, gold_dim);
    fu_line(32 << 4, 39 << 4, 32 << 4, 215 << 4, gold_dim);
    fu_line(208 << 4, 39 << 4, 208 << 4, 215 << 4, gold_dim);
    fu_line(35 << 4, 42 << 4, 205 << 4, 42 << 4, gold);
    fu_line(35 << 4, 212 << 4, 205 << 4, 212 << 4, gold);
    fu_ellipse(35 << 4, 68 << 4, 14 << 4, 20 << 4, 32, gold_dim);
    fu_tx_s = 1024;
    fu_tx_ox = 25 - 25 * 4;
    fu_tx_oy = 68 - 68 * 4;
    fu_tx_on = 1;
    fu_glyph(25, 68, 2u, gold);
    fu_tx_on = 0;
    fu_tx_s = 256;
    fu_tx_ox = fu_tx_oy = 0;
    fu_line(25 << 4, 73 << 4, 17 << 4, 85 << 4, gold_dim);
    fu_ellipse(17 << 4, 85 << 4, 6 << 4, 3 << 4, 16, gold_dim);
    fu_line(13 << 4, 87 << 4, 21 << 4, 83 << 4, gold_dim);
    n = (int32_t)(shown > 7u ? 7u : shown);
    for (x = 0; x < (uint32_t)n; x++) {
        int32_t gx = 53 + (int32_t)x * 19;
        int32_t gy = 67 - (int32_t)x / 2;
        uint16_t c = ms > 4300u ? ink : gold;
        if (x) fu_line((gx - 7) << 4, (gy + 2) << 4, gx << 4, (gy + 1) << 4, gold_dim);
        fu_glyph(gx, gy, script[x], c);
        fu_dot(gx + 5, gy + 3, 0, gold_dim);
    }
    if (shown >= 7u) {
        fu_line(181 << 4, 64 << 4, 193 << 4, 58 << 4, gold_dim);
        fu_ellipse(193 << 4, 58 << 4, 5 << 4, 2 << 4, 16, gold_dim);
        fu_line(189 << 4, 61 << 4, 197 << 4, 55 << 4, gold_dim);
    }
}

static void fu_folio_seal(uint32_t t)
{
    uint32_t f = fu_source_folio(), i, pulse = (t / 700u) & 3u;
    int32_t x = fu_seal_x, y = fu_seal_y;
    uint16_t ink = T_MID;
    if (f >= 75u && f <= 84u) {                 /* biological: connected basins */
        fu_ellipse((x - 9) << 4, y << 4, 5 << 4, 3 << 4, 12, T_TINT);
        fu_ellipse((x + 9) << 4, y << 4, 5 << 4, 3 << 4, 12, T_TINT);
        fu_line((x - 5) << 4, y << 4, (x + 5) << 4, y << 4, T_THEME);
        fu_dot(x, y, 1 + pulse, T_ACCENT);
    } else if (f >= 85u && f <= 86u) {          /* cosmological: nine joined roundels */
        for (i = 0; i < 9u; i++) {
            int32_t px = x - 10 + (int32_t)(i % 3u) * 10;
            int32_t py = y - 8 + (int32_t)(i / 3u) * 8;
            fu_ellipse(px << 4, py << 4, 3 << 4, 3 << 4, 8, i == 4u ? T_ACCENT : T_THEME);
            if (i % 3u) fu_line((px - 10) << 4, py << 4, px << 4, py << 4, T_TINT);
            if (i >= 3u) fu_line(px << 4, (py - 8) << 4, px << 4, py << 4, T_TINT);
        }
    } else if (f >= 88u && f <= 102u) {        /* pharmaceutical: vessel with a living neck */
        fu_line((x - 5) << 4, (y - 9) << 4, (x + 5) << 4, (y - 9) << 4, T_THEME);
        fu_line((x - 3) << 4, (y - 9) << 4, (x - 3) << 4, (y - 5) << 4, T_THEME);
        fu_line((x + 3) << 4, (y - 9) << 4, (x + 3) << 4, (y - 5) << 4, T_THEME);
        fu_ellipse(x << 4, (y + 2) << 4, 9 << 4, 8 << 4, 16, T_THEME);
        fu_line((x - 6) << 4, (y + 3) << 4, (x + 6) << 4, (y + 3) << 4, T_ACCENT);
    } else if (f >= 103u) {                    /* recipes: a star in the text margin */
        for (i = 0; i < 8u; i++) {
            uint32_t a = i * 0x20000000u + t * 17000u;
            fu_line(x << 4, y << 4, (x << 4) + fu_cos(a, (9 + pulse) << 4),
                    (y << 4) + fu_sin(a, (9 + pulse) << 4), i & 1u ? T_MID : T_THEME);
        }
        fu_dot(x, y, 2, T_ACCENT);
    } else if (f >= 67u && f <= 73u) {         /* astronomical: sun and unequal orbits */
        fu_ellipse(x << 4, y << 4, 5 << 4, 5 << 4, 12, T_ACCENT);
        fu_ellipse(x << 4, y << 4, 12 << 4, 8 << 4, 20, T_THEME);
        fu_ellipse(x << 4, y << 4, 16 << 4, 11 << 4, 20, T_TINT);
        fu_dot(x + 12, y - 3, 1 + pulse, T_ACCENT);
    } else {                                   /* herbal: a stem with paired leaves */
        fu_line(x << 4, (y + 11) << 4, x << 4, (y - 11) << 4, T_THEME);
        for (i = 0; i < 3u; i++) {
            int32_t yy = y + 7 - (int32_t)i * 8;
            fu_line(x << 4, yy << 4, (x - 8) << 4, (yy - 4) << 4, T_MID);
            fu_line(x << 4, yy << 4, (x + 8) << 4, (yy - 4) << 4, T_THEME);
            fu_ellipse((x - 7) << 4, (yy - 4) << 4, 4 << 4, 2 << 4, 10, T_TINT);
            fu_ellipse((x + 7) << 4, (yy - 4) << 4, 4 << 4, 2 << 4, 10, T_TINT);
        }
        fu_dot(x, y - 11, 2, T_ACCENT);
    }
    for (i = 0; i < 3u; i++)
        fu_glyph(x - 12 + (int32_t)i * 8, y + 17, (f >> (i * 3u)) & 15u, ink);   /* (under the seal) */
}

/* The second FX folio: four pharmaceutical/astronomical spaces, drawn as living
 * manuscript illustrations rather than a panel of controls. */
static void rev_scene(uint32_t t)
{
    int32_t cx = 120 << 4, cy = 112 << 4;
    int32_t wet = sys.rev[0], size = 10 + sys.rev[1] * 42 / 127;
    int32_t tail = 8 + sys.rev[2] * 70 / 127, k;
    /* rev[3] is the page's motion rate only; it does not alter the reverb DSP. */
    uint32_t motion_phase = t * (9000u + (uint32_t)sys.rev[3] * 1700u);
    if (sys.rev_algo == REV_VESSEL) {             /* VESSEL: three unequal balnea pools joined by living conduits */
        int32_t water = 150 - tail / 2;
        static const int16_t basin_x[3] = {68, 122, 172};
        int32_t basin[3] = {15 + size / 5, 20 + size / 4, 13 + size / 6};
        int32_t level[3];
        /* A shared aqueduct feeds three differently shaped manuscript pools. */
        fu_line(42 << 4, 91 << 4, 198 << 4, 91 << 4, T_MID);
        fu_line(42 << 4, 91 << 4, 42 << 4, 104 << 4, T_TINT);
        fu_line(198 << 4, 91 << 4, 198 << 4, 104 << 4, T_TINT);
        for (k = 0; k < 3; k++) {
            int32_t x = basin_x[k];
            int32_t bottom = 178 - (k == 1 ? 8 : 0);
            int32_t top = 108 + (k == 1 ? -10 : k == 2 ? 5 : 0);
            int32_t wobble = fu_sin(motion_phase + (uint32_t)k * 0x55555555u, 3 + wet / 32);
            level[k] = water + (k - 1) * 5 + wobble;
            /* Open, asymmetrical basins: rim, sloping sides and rounded foot. */
            fu_line((x - basin[k]) << 4, top << 4, (x - basin[k] + 4) << 4, (bottom - 12) << 4, T_THEME);
            fu_line((x + basin[k]) << 4, top << 4, (x + basin[k] - 4) << 4, (bottom - 12) << 4, T_THEME);
            fu_ellipse(x << 4, top << 4, basin[k] << 4, 5 << 4, 18, T_MID);
            fu_ellipse(x << 4, (bottom - 12) << 4, (basin[k] - 4) << 4, 8 << 4, 18, T_THEME);
            fu_wash(x, (level[k] + bottom - 12) / 2, basin[k] - 4,
                    (bottom - 12 - level[k]) / 2, fu_water_wash());
            fu_ellipse(x << 4, level[k] << 4, (basin[k] - 4) << 4, 4 << 4, 16, T_ACCENT);
            fu_line((x - basin[k] + 4) << 4, level[k] << 4,
                    (x + basin[k] - 4) << 4, level[k] << 4, T_TINT);
            /* Small rising marks describe the diffuse tail above each waterline. */
            fu_dot(x + wobble, level[k] - 9 - (wet / 24), 1 + (wet > 88), T_ACCENT);
            fu_glyph(x - 3, bottom - 3, (uint32_t)(k * 3 + 2), T_DIM);
        }
        /* The connecting channels carry the shared decay between pools. */
        for (k = 0; k < 2; k++) {
            int32_t x0 = basin_x[k] + basin[k] - 2;
            int32_t x1 = basin_x[k + 1] - basin[k + 1] + 2;
            int32_t yy = (level[k] + level[k + 1]) / 2;
            fu_line(x0 << 4, (yy - 3) << 4, x1 << 4, (yy - 3) << 4, T_MID);
            fu_line(x0 << 4, (yy + 3) << 4, x1 << 4, (yy + 3) << 4, T_MID);
            fu_line(x0 << 4, (yy - 3) << 4, x0 << 4, (yy + 3) << 4, T_TINT);
            fu_line(x1 << 4, (yy - 3) << 4, x1 << 4, (yy + 3) << 4, T_TINT);
            if (wet > 20)
                fu_dot((x0 + x1) / 2, yy + fu_sin(motion_phase + (uint32_t)k * 0x40000000u, 2), 1, T_ACCENT);
        }
        fu_line(48 << 4, 188 << 4, 192 << 4, 188 << 4, T_DIM);
    } else if (sys.rev_algo == REV_CATHEDRAL) {   /* CATHEDRAL: a vaulted nave with diffuse side chapels */
        /* Pointed ribs converge into a high nave. The tail lengthens the
         * vault and its descending reflections; size widens the side aisles.
         * Wet adds diffuse light between the ribs rather than more ring echoes. */
        int32_t half = 30 + size, crown = 82 - tail / 2;
        for (k = 0; k < 5; k++) {
            int32_t x = 120 - half + k * (half * 2 / 4);
            int32_t peak = crown + (k == 2 ? -8 : (k & 1) ? 5 : 0);
            fu_line(x << 4, 198 << 4, 120 << 4, peak << 4,
                    k == 2 ? T_THEME : T_MID);
            fu_line(120 << 4, peak << 4, (240 - x) << 4, 198 << 4,
                    k == 2 ? T_THEME : T_MID);
            fu_ellipse(x << 4, 198 << 4, 3 << 4, 5 << 4, 10, T_TINT);
        }
        /* Transverse vault bands recede toward the crown; no concentric rings. */
        for (k = 0; k < 6; k++) {
            int32_t yy = 188 - k * (tail / 9 + 3);
            int32_t width = 8 + (5 - k) * (half / 5);
            fu_line((120 - width) << 4, yy << 4, 120 << 4,
                    (crown + k * 3) << 4, T_TINT);
            fu_line(120 << 4, (crown + k * 3) << 4, (120 + width) << 4,
                    yy << 4, T_TINT);
        }
        for (k = 0; k < 12; k++) {
            uint32_t a = motion_phase + (uint32_t)k * 0x15555555u;
            int32_t x = 120 + fu_cos(a, half - 5);
            int32_t y = 112 + fu_sin(a * 3u, 24 + tail / 3);
            if (wet > 24 || (k & 3) == 0)
                fu_dot(x, y, wet > 96 ? 2 : 1, T_ACCENT);
        }
        /* Side chapels carry faint late reflections toward the nave. */
        for (k = 0; k < 4; k++) {
            int32_t yy = 118 + k * 17;
            int32_t dx = half - 10 - k * 3;
            fu_line((120 - dx) << 4, yy << 4, 120 << 4,
                    (yy - 10 - tail / 12) << 4, T_DIM);
            fu_line(120 << 4, (yy - 10 - tail / 12) << 4,
                    (120 + dx) << 4, yy << 4, T_DIM);
        }
    } else if (sys.rev_algo == REV_SILVER) {      /* SILVER: struck plate, asymmetrical modes and edge returns */
        int32_t px = 0, py = 0;
        /* An eight-sided plate, rather than another set of concentric reverb rings. */
        for (k = 0; k <= 8; k++) {
            uint32_t a = (uint32_t)(k % 8) * 0x20000000u + 0x10000000u;
            int32_t x = 120 + fu_cos(a, 78 + (k & 1) * 8);
            int32_t y = 112 + fu_sin(a, 48 + (k & 1) * 6);
            if (k) fu_line(px << 4, py << 4, x << 4, y << 4, T_THEME);
            px = x; py = y;
        }
        /* Unequal modal paths cross the plate; decay controls how many remain visible. */
        for (k = 0; k < 9; k++) {
            uint32_t a = motion_phase * (uint32_t)(k + 1) + (uint32_t)k * 0x15555555u;
            int32_t reach = 20 + size + k * (tail / 9);
            int32_t x = 120 + fu_cos(a, reach);
            int32_t y = 112 + fu_sin(a * (uint32_t)(1 + (k & 1)), reach * 3 / 5);
            fu_line(120 << 4, 112 << 4, x << 4, y << 4, (k < 2) ? T_MID : T_DIM);
            if (k < 2 + tail / 12 || wet > 96)
                fu_dot(x, y, k < 2 ? 3 : 1, k < 2 ? T_ACCENT : T_MID);
        }
        fu_ellipse(cx, cy, 10 << 4, 7 << 4, 16, T_ACCENT);
    } else {                                      /* ASCENSION: upper harmonics gather as a rising, thinning cloud */
        /* Eight partials rise from one excitation point. Each has its own
         * unequal ladder of overtones; tail controls vertical reach, size
         * controls lateral spread, and wet reveals the faint upper partials.
         * This is a harmonic field, not a recirculating delay path. */
        int32_t reach = 54 + tail;
        int32_t spread = 12 + size;
        for (k = 0; k < 8; k++) {
            int32_t hx = 120 + ((k & 1) ? 1 : -1) * (8 + k * spread / 5);
            int32_t count = 2 + tail / 16;
            int32_t j;
            uint32_t ha = motion_phase * (uint32_t)(k + 1) + (uint32_t)k * 0x1C71C71Cu;
            int32_t drift = fu_sin(ha, 4 + k);
            int32_t base_y = 198 - k * 5;
            int32_t top_y = base_y - reach * (8 - k) / 8;
            fu_line(hx << 4, base_y << 4, (hx + drift) << 4, top_y << 4,
                    k < 2 ? T_MID : T_DIM);
            for (j = 0; j < count; j++) {
                int32_t yy = base_y - (base_y - top_y) * (j + 1) / count;
                int32_t wobble = fu_sin(ha + (uint32_t)j * 0x2AAAAAAAu, 2 + k / 2);
                int32_t xx = hx + drift * (j + 1) / count + wobble;
                if (j < 2 || wet > 72 || k < 2)
                    fu_ellipse(xx << 4, yy << 4, (2 + (k == 0)) << 4,
                               2 << 4, 8, (j == 0 && k < 3) ? T_ACCENT : T_MID);
            }
            if (k < 4 || wet > 96)
                fu_dot(hx + drift, top_y, k < 2 ? 2 : 1, T_ACCENT);
        }
        /* The shared source is a small vessel of light; upper marks remain
         * sparse so the shimmer reads as harmonics accumulating in air. */
        fu_ellipse(cx, 204 << 4, 12 << 4, 5 << 4, 18, T_THEME);
        fu_dot(120, 198, 3, T_ACCENT);
        for (k = 0; k < 5; k++) {
            int32_t yy = 184 - k * (reach / 6);
            int32_t width = 8 + k * spread / 3;
            fu_line((120 - width) << 4, yy << 4, (120 + width) << 4,
                    (yy - 3) << 4, T_TINT);
        }
    }
}


/* the folio playing now, drawn over the whole screen in two strips (the canvas holds 240 x 124 at most) */
static uint32_t fu_hash_kept[2][CV_NBAND], fu_key_kept[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
static void folio_matrix(uint32_t t)
{
    static const int16_t nx[6] = {24, 62, 101, 140, 179, 216};
    static const int16_t ny[6] = {112, 82, 112, 82, 112, 82};
    static const char *const node[6] = {"OSC", "FOLD", "X-MOD", "FILTER", "FX", "OUT"};
    uint32_t i, lane, petal;
    cv_text(8, 6, &AF_S, matrix_view ? "THE VOYNICH LOGIC" : "THE VOYNICH MATRIX", T_THEME);
    cv_text_r(232, 6, &AF_S, "HOME", T_MID, T_BG);
    /* The signal path is written as six small manuscript roundels, not modern
       control nodes. Their eight petals echo the folio rosettes; the true route
       and all four live modulation strands remain driven by sys.matrix below. */
    for (i = 0; i < 5u; i++)
        fu_line(nx[i] << 4, ny[i] << 4, nx[i + 1u] << 4, ny[i + 1u] << 4, T_TINT);
    for (i = 0; i < 6u; i++) {
        int32_t cx = nx[i], cy = ny[i];
        uint16_t ink = i == 5u ? T_THEME : T_MID;
        fu_ellipse(cx << 4, cy << 4, 17 << 4, 17 << 4, 28, ink);
        fu_ellipse(cx << 4, cy << 4, 11 << 4, 11 << 4, 24, T_TINT);
        for (petal = 0; petal < 8u; petal++) {
            uint32_t a = petal * 0x20000000u;
            int32_t px = cx + fu_cos(a, 8 << 4) / 16;
            int32_t py = cy + fu_sin(a, 8 << 4) / 16;
            fu_ellipse(px << 4, py << 4, 3 << 4, 2 << 4, 8, ink);
        }
        fu_dot(cx, cy, i == 5u ? 3 : 2, i == 5u ? T_ACCENT : T_THEME);
        cv_text(cx - text_w(&AF_S, node[i]) / 2, cy + 21, &AF_S, node[i], T_TEXT);
    }
    /* A restrained marginal hand: three source-page marks on each side. */
    fu_glyph(5, 36, 2u, T_DIM);
    fu_glyph(5, 52, 7u, T_DIM);
    fu_glyph(5, 68, 4u, T_DIM);
    fu_glyph(228, 36, 8u, T_DIM);
    fu_glyph(228, 52, 1u, T_DIM);
    fu_glyph(228, 68, 12u, T_DIM);
    /* Four independent modulation strands; destinations span the whole signal chain. */
    for (lane = 0; lane < 4u; lane++) {
        uint32_t base = lane * 3u, src = sys.matrix[base] % 11u, dst = sys.matrix[base + 1u] % 13u;
        int32_t depth = (int32_t)sys.matrix[base + 2u] - 64;
        int32_t sx = 12, dx = dst <= 2u ? 24 : dst <= 4u ? 62 : dst == 5u ? 101 :
                     dst <= 8u ? 140 : dst <= 11u ? 179 : 216;
        int32_t sy = 36 + (int32_t)lane * 9, dy = 158 + (int32_t)lane * 8;
        int32_t bend = (int32_t)lane * 5 + depth / 8;
        char lane_name[2] = {(char)('A' + src), 0};
        cv_text(2, sy - 5, &AF_S, lane_name, lane == matrix_lane ? T_THEME : T_DIM);
        fu_line(sx << 4, sy << 4, ((sx + dx) / 2) << 4, (dy + bend) << 4, lane == matrix_lane ? T_ACCENT : T_DIM);
        fu_line(((sx + dx) / 2) << 4, (dy + bend) << 4, dx << 4, dy << 4, lane == matrix_lane ? T_ACCENT : T_DIM);
        fu_ellipse(dx << 4, dy << 4, (3 + (depth < 0 ? -depth : depth) / 12) << 4,
                   (3 + (depth < 0 ? -depth : depth) / 12) << 4, 8, lane == matrix_lane ? T_THEME : T_TINT);
    }
    if (matrix_view) {
        static const char *const logic_input[8] = {"SEQ HIT", "ARP CLK", "ACCENT", "PHRASE", "SEQ VEL", "ARP PHASE", "EUCLID", "STEP EVEN"};
        char profile[12], label[20];
        uint32_t bit;
        fmt_int(profile, sys.matrix_logic[0] % 46u);
        cv_text(8, 176, &AF_M, "LOGIC PROFILE", T_THEME);
        cv_text_r(232, 176, &AF_M, profile, T_TEXT, T_BG);
        for (bit = 0; bit < 4u; bit++) {
            label[0] = (char)('A' + bit); label[1] = ':'; label[2] = 0;
            ui_cat(label, sizeof label, logic_input[sys.matrix_logic[2u + bit] & 7u]);
            if (sys.matrix_logic[1] & (1u << bit)) ui_cat(label, sizeof label, "!");
            cv_text((bit & 1u) ? 124 : 8, 194 + (int32_t)(bit / 2u) * 12, &AF_S, label, matrix_input == bit ? T_THEME : T_TEXT);
        }
        cv_text_r(232, 6 + 14, &AF_S, (sys.matrix_logic[1] & 16u) ? "OUT INV" : "NORMAL", T_MID, T_BG);
        cv_text(ink_in(&AF_S, "K1 PROFILE K2 IN K3 INV K4 OUT", 240), 224, &AF_S, "K1 PROFILE K2 IN K3 INV K4 OUT", T_DIM);
    } else {
        char label[32], value[32], amount[12], master[12];
        uint32_t base = (uint32_t)matrix_lane * 3u;
        str_cpy(label, MATRIX_SRC_NAME[sys.matrix[base] % 11u], sizeof label);
        str_cpy(value, MATRIX_DST_NAME[sys.matrix[base + 1u] % 13u], sizeof value);
        fmt_int(amount, (int32_t)sys.matrix[base + 2u] - 64);
        fmt_int(master, sys.lfo[1] & 127u);
        cv_text(8, 184, &AF_M, label, T_THEME);
        cv_text(8, 202, &AF_M, value, T_TEXT);
        cv_text_r(232, 184, &AF_S, amount, T_MID, T_BG);
        cv_text_r(232, 202, &AF_S, master, T_MID, T_BG);
        cv_text(ink_in(&AF_S, "SELECT LANE  K1 SRC K2 DST K3 AMT", 240), 224, &AF_S, "SELECT LANE  K1 SRC K2 DST K3 AMT", T_DIM);
    }
    (void)t;
}

static void folio_scene(uint32_t t)
{
    switch (ui_mod) {                            /* (a module page open: its drawing) */
    case MOD_ADSR: mod_adsr(t); return;
    case MOD_VCA: mod_vca(t); return;
    case MOD_SEQ: if (sys.seq_algo == SEQ_CUBE) mod_cube(t); else if (sys.seq_algo == SEQ_TONNETZ) mod_tonnetz(t); else mod_seq(t); return;
    case MOD_ARP: if (sys.arp_algo == ARP_DUAL) mod_dual(t); else mod_arp(t); return;
    case MOD_LFO: mod_lfo(t); return;
    case MOD_FX: fx_scene(t); return;
    case MOD_REVERB: rev_scene(t); return;
    case MOD_SLOPE: mod_slope(t); return;
    case MOD_FOLD: mod_fold(t); return;
    case MOD_FILTER: filt_scene(t); return;
    case MOD_ORGAN: mod_organ(t); return;
    default: break;
    }
    if (fu_model_scene(CHARACTERS[sys.character % NCHAR].osc, t))
        return;
    switch (CHARACTERS[sys.character % NCHAR].osc) {
    case OSC_HERBARIUM: folio_herbarium(t); break;
    case OSC_ASTRA: folio_astra(t); break;
    case OSC_ROSETTA: folio_rosetta(t); break;
    default: folio_balnea(t); break;
    }
}

/* THE PAGE'S LAYOUT (v0.2.5). As in the manuscript, not every illustration stands in the middle:
 *   HERBAL   (the plants, the pharmacy, the roots): the plant on one side, a column of text on the other and a
 *            paragraph above; the side alternates from folio to folio, as recto and verso
 *   BATH     (the bathing pages, the pools and the filters): a paragraph across the top, the illustration below it
 *   ROUND    (the stars, the rosettes, the zodiac, the FX worlds): the diagram in the middle, a little smaller, the
 *            notes in the corners
 * The text is decorative script (fu_glyph), fixed while the page stays open; in four of its lines a short run of
 * gilded ligatures is the live value of KNOB 1..4 (no numbers). The illustration is drawn through one transform
 * (fu_X / fu_Y), so it keeps its own coordinates and everything joined stays joined. */
enum { LAY_HERBAL_L, LAY_HERBAL_R, LAY_BATH, LAY_ROUND, LAY_PHARMA_L, LAY_PHARMA_R, LAY_RECIPE, LAY_ZODIAC, LAY_ADSR, LAY_LFO, LAY_SEQ, LAY_ARP };
typedef struct {
    int16_t s, ox, oy;                           /* the illustration: scale (Q8) and shift (px) */
    int16_t seal_x, seal_y;
    int16_t blk[5][4];                           /* text blocks: x, y, width, rows (rows 0: unused) */
    int16_t live[4][2];                          /* KNOB 1..4: the line (x, y) its ligatures sit in */
    int16_t clip[4];                             /* the illustration's place (px): x0 y0 x1 y1 */
} fu_layout_t;
static const fu_layout_t FU_LAYOUT[] = {
    /* HERBAL_L: one large plant, marginal writing on the right */
    {196, 0, 46, 218, 22, {{10, 10, 186, 4}, {194, 50, 40, 10}, {194, 138, 40, 6}, {194, 196, 40, 5}, {0}},
     {{194, 66}, {194, 90}, {194, 146}, {194, 204}}, {0, 44, 189, 239}},
    /* HERBAL_R: recto/verso reversal */
    {196, 52, 46, 22, 22, {{44, 10, 186, 4}, {6, 50, 40, 10}, {6, 138, 40, 6}, {6, 196, 40, 5}, {0}},
     {{6, 66}, {6, 90}, {6, 146}, {6, 204}}, {51, 44, 239, 239}},
    /* BATH: a paragraph above; the pools and figures occupy the lower leaf */
    {190, 25, 52, 220, 22, {{10, 10, 186, 5}, {0}, {0}, {0}, {0}},
     {{20, 10}, {104, 18}, {20, 26}, {104, 34}}, {0, 48, 239, 239}},
    /* ROUND: astronomical/cosmological diagram with notes in the corners */
    {212, 14, 14, 22, 20, {{186, 8, 48, 4}, {6, 48, 40, 2}, {6, 198, 50, 4}, {186, 198, 48, 4}, {0}},
     {{186, 16}, {186, 24}, {6, 206}, {186, 206}}, {0, 0, 239, 239}},
    /* PHARMA_L: vessel and plant fragments on the left, short labels to the right */
    {150, -8, 66, 218, 22, {{10, 8, 186, 4}, {158, 48, 76, 8}, {158, 122, 76, 7}, {158, 190, 76, 5}, {0}},
     {{158, 64}, {158, 88}, {158, 138}, {158, 204}}, {0, 38, 151, 239}},
    /* PHARMA_R: same manuscript grammar, reversed */
    {150, 98, 66, 22, 22, {{44, 8, 186, 4}, {6, 48, 76, 8}, {6, 122, 76, 7}, {6, 190, 76, 5}, {0}},
     {{6, 64}, {6, 88}, {6, 138}, {6, 204}}, {89, 38, 239, 239}},
    /* RECIPE: dense paragraph entries; the star/flower margin remains open on the left */
    {64, 20, 88, 20, 20, {{72, 8, 162, 6}, {72, 60, 162, 6}, {72, 112, 162, 6}, {72, 164, 162, 6}, {72, 216, 162, 3}},
     {{74, 24}, {74, 76}, {74, 128}, {74, 180}}, {8, 0, 66, 239}},
    /* ZODIAC: a distinct ring of stations, with the text following the circumference */
    {174, 33, 38, 218, 18, {{10, 8, 220, 3}, {6, 48, 42, 4}, {192, 48, 42, 4}, {10, 204, 220, 4}, {0}},
     {{18, 64}, {210, 64}, {18, 220}, {210, 220}}, {18, 34, 222, 202}},
    /* ADSR / herbal folio: a single specimen held to the left, with a long ruled margin for the four stages. */
    {164, 4, 56, 218, 22, {{10, 8, 220, 4}, {174, 54, 60, 8}, {174, 126, 60, 7}, {174, 190, 60, 5}, {0}},
     {{174, 70}, {174, 94}, {174, 142}, {174, 204}}, {0, 40, 166, 239}},
    /* LFO / astronomical folio: the rotating figure has a clear central field and separate marginal annotations. */
    {166, 37, 34, 22, 20, {{10, 8, 220, 3}, {6, 48, 44, 5}, {190, 48, 44, 5}, {10, 204, 220, 4}, {0}},
     {{18, 64}, {210, 64}, {18, 220}, {210, 220}}, {10, 24, 230, 226}},
    /* SEQ / recipe folio: a narrow left-hand chain of indexed marks beside repeated written entries. */
    {58, 12, 88, 20, 20, {{76, 8, 158, 5}, {76, 54, 158, 5}, {76, 100, 158, 5}, {76, 146, 158, 5}, {76, 192, 158, 5}},
     {{78, 24}, {78, 70}, {78, 116}, {78, 162}}, {8, 0, 68, 239}},
    /* ARP / zodiac folio: a central wheel with twelve stations and marginal star groups. */
    {184, 28, 30, 218, 18, {{10, 8, 220, 3}, {6, 48, 44, 4}, {190, 48, 44, 4}, {10, 204, 220, 4}, {0}},
     {{18, 64}, {210, 64}, {18, 220}, {210, 220}}, {20, 22, 220, 224}},
};
static uint32_t fu_page_layout(void)
{
    uint32_t f = fu_source_folio(), side = (f + (uint32_t)sys.character) & 1u;
    /* These two control families get dedicated page compositions, not merely a folio number
       borrowed from a larger section: ADSR is a botanical specimen; LFO is a star/orbit plate. */
    if (ui_mod == MOD_ADSR) return LAY_ADSR;
    if (ui_mod == MOD_LFO) return LAY_LFO;
    if (ui_mod == MOD_SEQ) return LAY_SEQ;
    if (ui_mod == MOD_ARP) return LAY_ARP;
    if (f >= 103u) return LAY_RECIPE;
    if (f >= 88u && f <= 102u) return side ? LAY_PHARMA_R : LAY_PHARMA_L;
    if (f >= 67u && f <= 74u) return LAY_ZODIAC;
    if (f >= 75u && f <= 84u) return LAY_BATH;
    if (f >= 85u && f <= 86u) return LAY_ROUND;
    if (f >= 1u && f <= 66u) {
        if (ui_mod == MOD_OSC && (CHARACTERS[sys.character % NCHAR].osc == OSC_BALNEA ||
            CHARACTERS[sys.character % NCHAR].osc == OSC_HYDRO ||
            CHARACTERS[sys.character % NCHAR].osc == OSC_TUBE ||
            CHARACTERS[sys.character % NCHAR].osc == OSC_MPULSE))
            return LAY_BATH;
        return side ? LAY_HERBAL_R : LAY_HERBAL_L;
    }
    return LAY_ROUND;
}

/* the live ligatures of KNOB j: three or four glyphs whose shapes follow its value, gilded a moment after a turn */
static int32_t fu_live_glyphs(int32_t x, int32_t y, uint32_t j, uint32_t t)
{
    static const uint16_t gold = 0xFEA0u;
    volatile uint8_t *kn = mod_knobs(ui_mod);
    const char *name = knob_name(ui_mod, j);
    uint32_t h = 2166136261u, k, v = kn[j & 3u] & 127u, age = t - ui_knob_flash_ms, n = 3u + (v >> 6);
    uint16_t ink;
    for (k = 0; name && name[k]; k++)
        h = (h ^ (uint8_t)name[k]) * 16777619u;
    if (ui_active_knob == j && age < 2200u)
        ink = ux_mix(T_DIM, gold, age < 180u ? 100u : 100u - (age - 180u) * 100u / 2020u);
    else
        ink = ux_mix(T_DIM, gold, 22u);
    for (k = 0; k < n; k++) {
        uint32_t q = (v >> (k * 7u / n)) & 3u;
        fu_glyph(x + (int32_t)k * 6, y, (q * 5u + ((h >> ((k * 5u) & 27u)) & 15u) + (v >> 3) + k * 3u) & 15u, ink);
    }
    return (int32_t)n * 6 + 3;
}
/* a block of script lines; a line that holds a knob's ligatures gets them a little way in */
static void fu_text_block(const int16_t *b, const fu_layout_t *L, uint32_t seed, uint32_t t, const char *rubric)
{
    int32_t r;
    for (r = 0; r < b[3]; r++) {
        int32_t y = b[1] + r * 8, x = b[0], x1 = b[0] + b[2], j, live = -1;
        uint32_t h = fu_hash(seed + (uint32_t)(r + b[1]) * 0x9E3779B9u), n = 0;
        int32_t right = x1 - (int32_t)((h >> 16) % (uint32_t)(b[2] / 4 + 1));   /* (a ragged right edge) */
        for (j = 0; j < 4; j++)
            if (L->live[j][1] == y && L->live[j][0] >= x && L->live[j][0] < x1)
                live = j;
        if (r == 0) {                            /* the paragraph opens with a taller gallows */
            fu_glyph(x, y, 2u, T_MID);
            x += 9;
        }
        if (r == 0 && rubric) {                  /* a module's name as a word in the page's own hand, in red-brown */
            uint32_t q = seed ^ 0x564F594Eu, i;
            for (i = 0; rubric[i]; i++)
                q = (q ^ (uint8_t)rubric[i]) * 16777619u;
            for (i = 0; i < 5u; i++)
                fu_glyph(x + (int32_t)i * 6, y, fu_hash(q + i) & 15u, T_THEME);
            x += 36;
        }
        while (x < right - 14 && n < 12u) {
            if (live >= 0 && (x >= L->live[live][0] + 8 || x + 34 > right)) {
                x += fu_live_glyphs(x, y, (uint32_t)live, t) + 2;
                live = -1;
                continue;
            }
            if (x + 22 > right && live < 0)
                break;
            x += fu_word(x, y, (h >> (n & 7u)) + n * 97u, T_DIM) + 3 + (int32_t)((h >> n) & 2u);
            n++;
        }
        if (live >= 0)                           /* (a short line: the ligatures at its end) */
            fu_live_glyphs(x, y, (uint32_t)live, t);
    }
}

static const char *fu_module_rubric(void)
{
    if (ui_mod == MOD_FX) return FX_NAME[sys.fx_algo % NFX];
    if (ui_mod == MOD_REVERB) return REV_NAME[sys.rev_algo % NREV];
    if (ui_mod == MOD_FILTER) return FW_NAME[sys.filt_world % NFW];
    if (ui_mod == MOD_SEQ && sys.seq_algo) return SEQ_ALGO_NAME[sys.seq_algo % NSEQ];
    if (ui_mod == MOD_ARP && sys.arp_algo) return ARP_ALGO_NAME[sys.arp_algo % NARP];
    if (ui_mod == MOD_SLOPE) return SLOPE_ALGO_NAME[sys.slope_algo % NSLOPE];
    if (ui_mod == MOD_OSC) return 0;
    return MOD_NAME[ui_mod % NMOD];
}

/* THE INTERLINEAR LANGUAGE: a second visual grammar, laid through every folio rather than
 * replacing its illustration. Its fragments are deliberately cross-connected and only partly
 * repeatable: oscillator phases pull the threads, voice energy opens the knots, and the selected
 * oscillator/effect changes how the strands braid. Nothing here is a control legend. The sound
 * teaches the eye by making relationships move together. */
#ifndef FU_INTERLINEAR
#define FU_INTERLINEAR 0                         /* (off: over the calm page it drew a tangle across every illustration) */
#endif
#if FU_INTERLINEAR
static void fu_interlinear_language(uint32_t t, uint32_t half)
{
    const voice_t *v = fu_loudest();
    uint32_t pa = v ? v->pa : t * 173111u;
    uint32_t pb = v ? v->pb : t * 291731u;
    uint32_t pc = v ? v->pc : (pa ^ (pb >> 1));
    int32_t energy = v ? fu_lvl(v) : 0;
    int32_t note = v ? v->note : 60;
    int32_t tension = 12 + energy / 9 + sys.lvl[2] / 5;
    int32_t spread = 22 + sys.lvl[1] / 2 + sys.fx[1] / 3;
    int32_t twist = 3 + sys.lvl[3] / 13 + sys.fx[2] / 17;
    int32_t cx = (120 << 4) + fu_sin(pa + pc / 3u + t * 17000u, (13 + sys.lvl[0] / 9) << 4);   /* (Q4, as fu_line) */
    int32_t cy = (120 << 4) + fu_cos(pb + pa / 5u + t * 11000u, (11 + energy / 18) << 4);
    uint32_t family = (uint32_t)CHARACTERS[sys.character % NCHAR].osc;
    uint32_t seed = family * 0x9E3779B9u + (uint32_t)sys.fx_algo * 0x85EBCA6Bu;
    int32_t lane, i;

    /* Three incompatible currents share knots; they never settle into a clean flowchart. */
    for (lane = 0; lane < 3; lane++) {
        int32_t px = 0, py = 0;
        for (i = 0; i <= 30; i++) {
            uint32_t f = (uint32_t)i * 0x08888888u;
            uint32_t a = pa + (uint32_t)lane * 0x55555555u + f * (uint32_t)(2 + twist) +
                         pb / (uint32_t)(3 + lane) + t * (uint32_t)(7000 + sys.lvl[lane] * 170u);
            int32_t r = 18 + (int32_t)i * (spread + lane * 7) / 30;
            int32_t warp = fu_sin(a * (uint32_t)(2 + lane) + pc, tension + lane * 3);
            int32_t x = cx + fu_cos(a + warp * 0x01000000u, r * 16) +
                        fu_sin(pb + a * 3u, (warp + twist) << 3);
            int32_t y = cy + fu_sin(a + pc / (uint32_t)(2 + lane), r * 13) +
                        fu_cos(pa + a * 2u, (warp + twist) << 3);
            if (i) fu_line(px, py, x, y, lane == 0 ? T_TINT : lane == 1 ? T_MID : T_DIM);
            if ((i % 6) == 0 && i) {
                fu_dot(x >> 4, y >> 4, 1 + (lane == 0 && energy > 80), lane == 0 ? T_ACCENT : T_THEME);
                if (((i / 6 + lane + family) & 1u) == 0u)
                    fu_glyph((x >> 4) - 3, (y >> 4) - 2, seed + (uint32_t)i * 19u + (uint32_t)lane * 7u,
                             lane == 0 ? T_THEME : T_DIM);
            }
            px = x; py = y;
        }
    }

    /* Cross-links: each knot listens to a different phase relationship. */
    for (i = 0; i < 9; i++) {
        uint32_t a = pa + (uint32_t)i * 0x1C71C71Cu + pb / (uint32_t)(i + 2) +
                     t * (uint32_t)(13000 + sys.fx[0] * 90u);
        uint32_t b = pc + (uint32_t)i * 0x2AAAAAAAu - pa / (uint32_t)(i + 3);
        int32_t r0 = 24 + (int32_t)((i * 17 + note) % 53);
        int32_t r1 = 30 + (int32_t)((i * 23 + sys.lvl[0]) % 61);
        int32_t x0 = cx + fu_cos(a, r0 << 4), y0 = cy + fu_sin(a + pb, (r0 * 3 / 4) << 4);
        int32_t x1 = cx + fu_cos(b, r1 << 4), y1 = cy + fu_sin(b + pa, (r1 * 3 / 4) << 4);
        fu_line(x0, y0, x1, y1, (i % 3) ? T_DIM : T_TINT);
        if ((i % 2) == 0) {
            int32_t mx = (x0 + x1) / 2 + fu_sin(a ^ b, tension << 3);
            int32_t my = (y0 + y1) / 2 + fu_cos(a + b, tension << 3);
            fu_ellipse(mx, my, (2 + (i % 3)) << 4, (2 + (i % 2)) << 4, 7, T_MID);
        }
    }

    /* A few marginal fragments migrate with the sound, like annotations that belong to no one page. */
    for (i = 0; i < 5; i++) {
        uint32_t a = pa + pb * (uint32_t)(i + 1) / 7u + (uint32_t)i * 0x33333333u;
        int32_t x = (120 << 4) + fu_cos(a, (68 + i * 19) << 4);
        int32_t y = (120 << 4) + fu_sin(a + pc, (54 + i * 13) << 4);
        fu_glyph((x >> 4) - 3, (y >> 4) - 2, seed ^ (uint32_t)(i * 0x713u) ^ t / 180u,
                 i == 0 ? T_ACCENT : T_DIM);
    }
    (void)half; /* both strips render the same continuous page; clipping is handled by cv_oy */
}
#endif

/* INPUT INK: the physical encoders and the BLE hand leave different marks on the page.
 * The encoder's active parameter is a short-lived marginal seal; the BLE hand is a moving
 * stroke whose geometry belongs to the folio being played. These marks are drawn in the
 * illustration's own coordinates, under its page transform, never as a screen overlay. */
static void fu_input_ink(uint32_t t)
{
    uint32_t osc = (uint32_t)CHARACTERS[sys.character % NCHAR].osc;
    volatile uint8_t *knobs = mod_knobs(ui_mod);
    int32_t p = folio_hand_pos, x, y, k;
    if (ui_mod == MOD_OSC) {
        static const int16_t hx[4] = {120, 84, 120, 156}, hy[4] = {198, 112, 34, 112};
        static const int16_t bx[4] = {60, 120, 180, 120}, by[4] = {80, 80, 80, 176};
        uint32_t i;
        /* Four persistent ink anchors: every physical encoder has its own place and live value. */
        for (i = 0; i < 4u; i++) {
            int32_t v = knobs[i] & 127u;
            uint16_t ink = (i == ui_active_knob && fm1_ms - ui_knob_flash_ms < 2200u) ? T_ACCENT : T_TINT;
            if (osc == OSC_HERBARIUM) {
                x = hx[i]; y = hy[i] - (v - 64) / 8;
            } else if (osc == OSC_ASTRA) {
                uint32_t a = i * 0x40000000u + 0x20000000u;
                int32_t r = 48 + v / 3;
                x = 120 + (fu_cos(a, r << 4) >> 4);
                y = 120 + (fu_sin(a, r << 4) >> 4);
            } else if (osc == OSC_ROSETTA) {
                x = 24 + (int32_t)i * 64;
                y = 120 + ((i & 1u) ? 1 : -1) * (18 + v / 5);
            } else {
                x = bx[i]; y = by[i] + (v - 64) / 6;
            }
            fu_ellipse(x << 4, y << 4, (3 + v / 32) << 4, 3 << 4, 12, ink);
            fu_dot(x, y, 1 + v / 64, T_TEXT);
        }
    }
    if (!folio_hand_live)
        return;
    if (ui_mod == MOD_OSC) {
        if (osc == OSC_HERBARIUM) {              /* f1v family: a living root/leaf follows the hand */
            y = 198 - p * 154 / 127;
            x = 120 + fu_sin(t * 170000u + (uint32_t)p * 0x01000000u, 5);
            fu_line(120 << 4, 198 << 4, x << 4, y << 4, T_ACCENT);
            fu_line(x << 4, y << 4, (x + 7 + p / 24) << 4, (y - 5 - p / 32) << 4, T_ACCENT);
            fu_line(x << 4, y << 4, (x + 7 + p / 24) << 4, (y + 5 + p / 32) << 4, T_ACCENT);
            fu_ellipse((x + 7 + p / 24) << 4, y << 4, (4 + p / 32) << 4, (3 + p / 40) << 4, 12, T_TINT);
        } else if (osc == OSC_ASTRA) {           /* f68r family: a star travels an unequal orbit */
            uint32_t a = (uint32_t)p * 0x01000000u + t * 17000u;
            x = 120 + (fu_cos(a, (62 + p / 5) << 4) >> 4);
            y = 120 + (fu_sin(a, (62 + p / 5) << 4) >> 4);
            fu_line(120 << 4, 120 << 4, x << 4, y << 4, T_TINT);
            fu_ellipse(x << 4, y << 4, 7 << 4, 7 << 4, 16, T_ACCENT);
            fu_dot(x, y, 2, T_TEXT);
        } else if (osc == OSC_ROSETTA) {         /* f85v-f86r: the hand moves the string's strike point */
            x = 24 + p * 192 / 127;
            fu_line(24 << 4, 120 << 4, 216 << 4, 120 << 4, T_TINT);
            fu_line(x << 4, 78 << 4, x << 4, 162 << 4, T_ACCENT);
            fu_ellipse(x << 4, 120 << 4, 7 << 4, 7 << 4, 16, T_ACCENT);
            fu_dot(240 - x, 120, 2, T_THEME);
        } else {                                 /* f75r-f84v: a current enters one of the connected pools */
            k = p * 3 / 128;
            x = 60 + k * 60;
            y = 112 + (p & 15);
            fu_ellipse(x << 4, y << 4, (8 + p / 16) << 4, 5 << 4, 18, T_ACCENT);
            fu_ellipse(x << 4, y << 4, (13 + p / 12) << 4, 8 << 4, 22, T_TINT);
            fu_dot(x, y, 2, T_TEXT);
        }
        return;
    }
    /* Module pages keep their own manuscript grammar: droplets, recipe stars and orbit marks. */
    switch (ui_mod) {
    case MOD_ADSR: {
        int32_t A = sys.adsr[0], D = sys.adsr[1], S = sys.adsr[2];
        int32_t x0 = 14, xa = x0 + 14 + A * 42 / 127, xd = xa + 10 + D * 42 / 127, xs = xd + 46;
        int32_t ys = 206 - S * 166 / 127, q = p * 4 / 128;
        if (q == 0) { x = x0 + (xa - x0) * p / 32; y = 206 - 166 * p / 32; }
        else if (q == 1) { int32_t r = (p - 32) * 4; x = xa + (xd - xa) * r / 127; y = 40 + (ys - 40) * r / 127; }
        else if (q == 2) { x = xd + (xs - xd) * (p - 64) / 64; y = ys; }
        else { x = xs + 2; y = ys + 10; }
        fu_ellipse(x << 4, y << 4, 6 << 4, 8 << 4, 14, T_ACCENT);
        fu_dot(x, y, 2, T_TEXT);
        break;
    }
    case MOD_SEQ: {
        /* Recipe-chain notation: sixteen entries in a serpentine reading path. */
        static const int16_t sx[16] = {28, 52, 76, 100, 124, 148, 172, 196, 196, 172, 148, 124, 100, 76, 52, 28};
        static const int16_t sy[16] = {42, 42, 42, 42, 42, 42, 42, 42, 178, 178, 178, 178, 178, 178, 178, 178};
        int32_t step = p * 15 / 127, n;
        for (n = 0; n < 15; n++)
            fu_line(sx[n] << 4, sy[n] << 4, sx[n + 1] << 4, sy[n + 1] << 4, T_DIM);
        for (n = 0; n < 16; n++)
            fu_ellipse(sx[n] << 4, sy[n] << 4, (n == step ? 7 : 3) << 4, (n == step ? 7 : 3) << 4, 12, n == step ? T_ACCENT : T_TINT);
        fu_dot(sx[step], sy[step], 2, T_TEXT);
        break;
    }
    case MOD_ARP: {
        /* Zodiacal arp: twelve stations around a turning wheel, one station illuminated. */
        uint32_t n;
        int32_t step = p * 11 / 127;
        for (n = 0; n < 12u; n++) {
            uint32_t a = n * 0x15555555u;
            x = 120 + (fu_cos(a, 78 << 4) >> 4);
            y = 120 + (fu_sin(a, 78 << 4) >> 4);
            fu_ellipse(x << 4, y << 4, (n == (uint32_t)step ? 8 : 3) << 4, (n == (uint32_t)step ? 8 : 3) << 4, 12, n == (uint32_t)step ? T_ACCENT : T_TINT);
        }
        {
            uint32_t a = (uint32_t)step * 0x15555555u;
            x = 120 + (fu_cos(a, 78 << 4) >> 4);
            y = 120 + (fu_sin(a, 78 << 4) >> 4);
            fu_line(120 << 4, 120 << 4, x << 4, y << 4, T_ACCENT);
            fu_dot(x, y, 2, T_TEXT);
        }
        break;
    }
    /* FX and REVERB deliberately have no generic overlay here. Their own scenes
       already draw the selected DSP structure; the live parameter ligatures and
       those algorithm-specific drawings follow the real knob/hand values. */
    case MOD_LFO: {
        uint32_t a = (uint32_t)p * 0x01000000u + t * 9000u;
        x = 120 + (fu_cos(a, 76 << 4) >> 4); y = 120 + (fu_sin(a, 76 << 4) >> 4);
        fu_line(120 << 4, 120 << 4, x << 4, y << 4, T_TINT);
        fu_ellipse(x << 4, y << 4, 6 << 4, 6 << 4, 14, T_ACCENT);
        fu_dot(x, y, 2, T_TEXT);
        break;
    }
    case MOD_SLOPE:
        x = 14 + p * 158 / 127; y = 150 - (p * p * 90 / (127 * 127));
        fu_ellipse(x << 4, y << 4, 6 << 4, 8 << 4, 14, T_ACCENT);
        break;
    default:
        break;
    }
}

static void draw_folio(const char *say)
{
    uint32_t half, t = fm1_ms / 2u;              /* (calm: the drawings move at half the speed they were written at) */
    uint32_t seed = (uint32_t)sys.character * 97u + (uint32_t)ui_mod * 41u +
                    (uint32_t)CHARACTERS[sys.character % NCHAR].osc * 13u +
                    (uint32_t)sys.fx_algo * 7u + (uint32_t)sys.rev_algo * 11u + (uint32_t)sys.filt_world * 3u +
                    (uint32_t)sys.seq_algo * 17u + (uint32_t)sys.arp_algo * 19u;
    const fu_layout_t *L = &FU_LAYOUT[fu_page_layout()];
    uint8_t scan_backed = (uint8_t)(!ui_matrix && fu_source_folio() == 82u);
    fu_vis_settle();
    fu_seal_x = L->seal_x;
    fu_seal_y = L->seal_y;
    for (half = 0; half < 2u; half++) {
        uint32_t i, b;
        cv_begin(240, half ? 116u : 124u, T_BG);
        cv_oy = half ? -124 : 0;
        fu_vellum();
        if (scan_backed)
            fu_yale_draw_82v();
        fu_tx_s = L->s;                          /* the illustration, in its place on the page */
        fu_tx_ox = L->ox;
        fu_tx_oy = L->oy;
        for (b = 0; b < 4u; b++)
            fu_clip[b] = L->clip[b] * 16;
        if (ui_matrix) {                         /* the Voynich Matrix (HOME): its own whole page, no layout */
            folio_matrix(t);
        } else {
            fu_tx_on = 1;
            if (!scan_backed)
                folio_scene(t);
            fu_input_ink(t);                    /* live controls remain inked over a source-backed scan */
#if FU_INTERLINEAR
            if (!scan_backed)
                fu_interlinear_language(t, half);
#endif
            fu_tx_on = 0;
            fu_folio_seal(t);
            if (!scan_backed)
                for (b = 0; b < 5u; b++)         /* procedural folios retain their composed text blocks */
                    if (L->blk[b][3] && L->blk[b][1] < (half ? 240 : 124) && L->blk[b][1] + L->blk[b][3] * 8 > (half ? 116 : 0))
                        fu_text_block(L->blk[b], L, seed ^ (b * 0x51ED27u), fm1_ms, b == 0u ? fu_module_rubric() : 0);
        }
        cv_oy = 0;
        if (half && say) {                       /* a brief rubric in the lower margin: SAVED, preset name, etc. */
            fu_line(10 << 4, 94 << 4, 230 << 4, 94 << 4, T_TINT);
            fu_glyph(8, 102, 2u, T_THEME);
            fu_glyph(222, 102, 7u, T_THEME);
            cv_text(ink_in(&AF_S, say, 212), 100, &AF_S, say, T_TEXT);
        }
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
