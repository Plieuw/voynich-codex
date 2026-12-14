# Yale source folios

The manuscript reference for this project is **Beinecke MS 408**, held by the Beinecke Rare Book & Manuscript Library at Yale University.

- Canonical Yale digital collection: https://collections.library.yale.edu/catalog/2002046
- Yale IIIF manifest: https://collections.library.yale.edu/manifests/2002046
- Yale access and reuse guidance: https://beinecke.library.yale.edu/about/permissions-and-copyright

## Importing source scans

Install the image conversion dependency and run the importer from the repository root:

```sh
python3 -m pip install Pillow
python3 tools/import_yale_folios.py --out build/yale_folios.h
```

The importer resolves folio labels from Yale's own IIIF manifest, requests the image from Yale's IIIF image service, and writes a compact two-bit monochrome C header. It preserves the complete folio composition (fit-to-square with white padding); it does not invent or redraw manuscript imagery. Every imported image has its original Yale IIIF URL and SHA-256 recorded in the generated header.

The default set covers the current OSC, FILTER and FX visual reference families. Yale labels 70v as two separate partial canvases, so the importer deliberately uses the complete 70r canvas instead of silently choosing one half. Add exact folio labels with `--folios` when needed. The importer deliberately fails if a folio label cannot be resolved uniquely; do not silently substitute a third-party scan.

For the full operator procedure—including offline parser tests, exact commands, generated-header review, troubleshooting, and the firmware integration gate—see [Yale folio import workflow](yale-import-workflow.md).

## Test scope and implementation boundary

`python3 tests/yale_manifest_test.py` tests the manifest parser offline using Presentation API v2/v3 fixtures. It does not contact Yale, download scans, or validate the current live manifest. A successful offline test must not be reported as a successful live image import.

The import step does **not** by itself place the generated bitmaps on the FM1 display. Firmware integration must first account for the FM1's constrained memory and render budget, then composite live controls as a separate layer over the scan. Until that integration is completed and screenshot-tested, existing procedural drawings remain the displayed UI and must not be described as direct Yale scans.

The Voynich script remains undeciphered. Folio-to-sound associations in LIMINAL are contemporary design interpretations, not claims about the manuscript's original meaning. Yale's own description identifies the manuscript's botanical, astronomical/astrological, balneological, cosmological, pharmaceutical and recipe sections.


## Visual audit of the nine imported Yale canvases

The contact sheet and individual 1024-pixel review images were inspected after the live import. These are visual observations, not interpretations of the undeciphered text.

| Imported canvas | What is actually visible | Useful UI relationship to test |
|---|---|---|
| f68r | Two smaller star diagrams and a large circular star chart on a wide opening | LFO, modulation orbit, slow celestial movement; crop the large right-hand chart rather than shrinking the entire opening |
| f70r | Three distinct circular diagrams across a wide opening | Three-stage oscillator/fold comparison; use one roundel or a deliberate three-part composition |
| f71r | A large zodiacal circular arrangement with figures around the ring | ARP cycle and circular note order |
| f79v | A vertical chain of figures, vessels and flowing connections beside text | Filter/conduit path; isolate the illustrated left margin |
| f82v | Several bathing figures, vessels and a broad green pool with curved connections | Resonant/filter flow and connected pools |
| f84r | Horizontal green bathing pools with figures and a visible water feed | Filter movement, flow and layered states |
| f85v–86r | Large foldout with multiple connected rosettes, bridges and circular structures | Matrix routing, multi-tap FX, feedback paths and spatial effects |
| f88r | Pharmaceutical vessels, leaves and exposed roots in rows | FX texture, resonant vessels, material/tonal transformations |
| f89r | Wide multi-panel pharmaceutical/herbal spread with repeated vessels, roots and leaves | Compound FX chains and evolving timbral layers |

### Selection corrections and constraints

- f70v is not a single complete canvas in Yale's manifest; it resolves to two partial canvases. The importer therefore uses the complete f70r canvas. The three roundels are visibly present on f70r.
- f79v is not merely a text page: its left margin contains a continuous illustrated vessel/figure sequence. It is a better direct source for a vertical conduit than a generic geometric drawing.
- f82v and f84r are distinct balneological illustrations. They should not be collapsed into one generic pool motif.
- f85v–86r is a foldout, not a single ordinary page. Its connected rosettes are the strongest direct visual anchor for the matrix and spatial FX.
- The importer now applies reviewed, normalized crop rectangles before producing the 120×120 candidates. It preserves the full Yale source JPEGs and emits separate crop JPEGs plus a crop contact sheet. The first review confirms that f68r, f70r, f71r, f82v, f84r, f85v–86r, f88r and f89r retain their main illustration structures. f79v is tightened to the illustrated left margin to reduce adjacent manuscript text.


### Crop preview and FM1 storage estimate

The first crop contact sheet is generated as `yale-folio-crop-contact-sheet.jpg`; individual source and crop images are included in the Yale workflow artifact. The crop rectangles live in `tools/yale_folio_crops.json` as normalized source-image coordinates. They are reviewable configuration, not inferred semantic boundaries.

At 120×120 pixels and two bits per pixel, each candidate bitmap occupies 3,600 bytes; all nine occupy 32,400 bytes (31.64 KiB) of packed pixel data. The generated C header is larger because each byte is written as textual hexadecimal. This is a flash estimate only: no bitmap has been linked into firmware, and the actual firmware flash/RAM impact must be measured from the linker map after integration. The intended implementation is immutable flash-resident bitmap data drawn into the existing framebuffer, with no second full-size runtime image buffer.


### f82v crop refinement (2026-12-13)

The first crop began too low and clipped the upper portions of the bathing figures. The crop now begins at 60% of the source height and retains the figures, paired arches, pool and connecting forms as one composition. The revised crop was checked in the generated Yale review artifact for commit `8abba9cd1d601ef2ce6fd1786bebb510ea024796`.

### Renderer geometry note

The FM1 folio renderer does not use a single 240×124 canvas for the whole page. It renders two strips into the existing 240-pixel-wide canvas: an upper 124-row strip and a lower 116-row strip, positioned at y=0 and y=124. The existing canvas storage is reused for each strip. Any future Yale bitmap compositor must respect this two-pass geometry and must not allocate a second full-screen framebuffer.


### First embedded source folio: f82v (2026-12-13)

The general integration-gate description above records the state before the first proof of concept. f82v is now embedded as a single compact Yale-derived bitmap at `firmware/assets/yale/82v-96x96-2bpp.b64` (96 × 96, 2 bpp, 2,304 decoded bytes). The offline generator writes `build/gen/yale_folios.h`; the normal build has no Yale network dependency. The renderer reuses the existing two-strip canvas and composites the live input ink and seal over the scan. The other eight reviewed crop candidates are not yet embedded.

The CI gallery for commit `7d10f3c205e8aacadfa5538ce714af0601755879` includes the SERGE TRIPLE view and visibly confirms that the f82v scan reaches the host screenshot renderer. CI run `49146735401` passed firmware build, tests, screenshot rendering/gallery, and BLE installer steps. Its BLE `.fwsc` package is 610,070 bytes in total; because there is no matched baseline package or linker-map comparison yet, this does not establish the bitmap's incremental flash cost. No physical FM1 validation has been performed.


### f85v–86r foldout: keep the full scan out of the 96px firmware slot for now

The latest Yale review artifact contains the actual 1024px source image and the current crop preview for the complete f85v–86r foldout. The crop visibly contains several connected rosettes, bridges and circular structures across a very wide composition. That is a strong source reference for the matrix and spatial FX, but reducing the whole spread to the same 96×96 slot used by f82v would collapse the small connecting details and make the rosette network hard to read.

Decision: do not embed the full foldout as a second 96×96 bitmap yet. Keep the existing six-node signal topology and its live routing indicators; use the full Yale foldout as the visual source for the composition, not as evidence that the firmware has nine active DSP nodes. A later source-backed view should either use a carefully selected rosette detail or a small number of bounded tiles rendered sequentially into the existing two-strip canvas. It must not add a second framebuffer or claim hardware validation. The current 96×96 f82v scan remains the only embedded Yale bitmap; its screenshot is visibly pixelated when enlarged to the FM1 display, so the same trade-off must be reviewed before any further scan is embedded.


## Boot frontispiece

The animated boot opening now uses the checked-in Yale Beinecke MS 408 f82v crop as its visible source page. The 96×96 2-bit source is enlarged into a 160×160 inset on the 240×240 display; it is decoded directly into the existing LCD strip and adds no second framebuffer or runtime allocation. A large gallows initial and seven linked marginal glyphs are original decorative lettering inspired by the manuscript's calligraphic forms. They are not a transcription, translation or decipherment. The maker's signature is **plieuwski**, placed beneath the page. The existing boot timing, key-skip threshold, watchdog servicing, USB startup and update-mode controls are unchanged.
