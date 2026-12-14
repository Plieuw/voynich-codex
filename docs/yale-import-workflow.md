# Yale folio import workflow

This guide describes the reproducible path from Yale's catalog record for Beinecke MS 408 to a compact firmware-oriented preview header. It separates source retrieval, conversion, provenance checks, and later firmware integration.

## 1. Authoritative source

- Catalog record: <https://collections.library.yale.edu/catalog/2002046>
- IIIF Presentation manifest: <https://collections.library.yale.edu/manifests/2002046>
- Yale permissions and copyright guidance: <https://beinecke.library.yale.edu/about/permissions-and-copyright>

The importer is intentionally restricted to HTTPS URLs on `collections.library.yale.edu`. It resolves folio labels from the manifest rather than guessing from page order or using third-party image mirrors.

## 2. Prepare a clean checkout

Run from the repository root on the UI feature branch:

```sh
python3 -m pip install Pillow
```

Pillow is needed only for image conversion. The manifest parser tests do not require Pillow or network access.

## 3. Run offline parser tests first

```sh
python3 tests/yale_manifest_test.py
```

These fixtures exercise Presentation API v2 and v3 service shapes, recto/verso resolution, the `85v-86r` foldout alias, ambiguous-label rejection, URL-host restrictions, and safe C-string escaping. They do not download Yale images and do not prove that the live Yale manifest currently resolves every configured folio.

The same offline test is included at the start of `tests/run_tests.sh`:

```sh
tests/run_tests.sh
```

## 4. Import the selected folios

Default source set:

```sh
python3 tools/import_yale_folios.py --out build/yale_folios.h
```

The current default set is:

| Folio key | Intended UI reference |
|---|---|
| 68r | Astronomical / modulation family |
| 70r | Zodiacal / oscillator family (complete canvas; 70v is split into two partial canvases) |
| 71r | Zodiacal / rhythmic family |
| 82v | Balneological conduits / branching family |
| 85v-86r | Rosettes / spatial routing and feedback |
| 84r | Filter reference |
| 79v | Alternate filter / bathing reference |
| 88r | Pharmaceutical containers / texture reference |
| 89r | Pharmaceutical / organic-effects reference |

These are contemporary visual-design associations, not claims about the manuscript's original meaning.

To import a smaller selection or an additional folio, pass exact folio keys:

```sh
python3 tools/import_yale_folios.py --out build/yale_subset.h --folios 84r 79v 85v-86r
```

The importer must stop if a requested label cannot be resolved uniquely. It recognizes the common foldout label variant `85v and 86r (foldout)` for the requested key `85v-86r`. Do not silently substitute another folio or a third-party scan. If Yale's current manifest uses a different label, inspect the exact manifest label and update the resolver/tests deliberately before retrying. Both the requested URL and any final URL after HTTP redirects must remain HTTPS on `collections.library.yale.edu`.

## 5. Verify the generated header

After a successful import:

1. Confirm the command reports the expected number of imported folios.
2. Open `build/yale_folios.h` and check every record's folio key, Yale canvas label, source URL, and SHA-256.
3. Confirm each source URL is an HTTPS Yale collection URL.
4. Keep the generated header in `build/` while evaluating it; do not commit generated scan data by default.
5. If a source changes, the recorded SHA-256 should change too. Preserve the hash with any reviewed asset set.

The converter fits the complete page into a square preview, adds white padding where needed, and packs four 2-bit luminance pixels per byte. It does not crop to an illustration, redraw the page, or claim to decode the Voynich script.

## 6. Firmware integration gate

Importing the header is not the same as displaying Yale scans on the FM1. Before wiring it into firmware:

- Measure flash and linker-section growth for the selected asset set.
- Keep immutable image data in flash/constant storage; do not copy all folios into SRAM.
- Render incrementally (for example, scanline or bounded tile rendering) using the existing display path.
- Keep live controls, modulation indicators, and interaction feedback as a separate overlay layer.
- Add host-side screenshot tests for every folio-backed page and compare them against the source page.
- Check frame time and memory use on the actual target before enabling the assets by default.

Until those checks pass, the firmware's procedural drawings remain the active UI. Do not describe them as direct Yale scans. No FM1 hardware validation is implied by a successful host import.

## 7. Troubleshooting

- **Pillow missing:** install it with `python3 -m pip install Pillow`.
- **No image services found:** inspect the live Yale manifest structure; do not switch to a mirror.
- **Folio label not found / ambiguous:** inspect the exact Yale canvas label and add a focused resolver fixture before changing matching rules.
- **Non-Yale URL rejected:** expected safety behavior. Only the canonical Yale host is allowed.
- **Network unavailable:** run the offline parser tests; defer the image download rather than treating offline tests as a successful live import.

## 8. Reproducibility record

For each reviewed asset batch, record:

- repository commit and importer version;
- date of import;
- exact requested folio keys and resolved Yale canvas labels;
- generated image dimensions and encoding;
- source URLs and SHA-256 values from the generated header;
- host test result and screenshot review result;
- whether the FM1 hardware render test has been completed.

This keeps source provenance distinct from visual interpretation and hardware validation.


## Review the original source images

The live workflow also writes a review bundle beside the firmware header:

```sh
python tools/import_yale_folios.py \
  --out build/yale_folios.h \
  --preview-dir build/yale-review \
  --source-size 1024
```

- `*-yale-source.jpg`: Yale-hosted IIIF review images at the requested source width.
- `yale-folio-contact-sheet.jpg`: a labeled contact sheet made from those source images.
- `yale_folios.h`: the compact 120-pixel-wide, four-level bitmap candidate for the FM1 renderer.

The source review images are for visual inspection only. They are not compiled into firmware. The current workflow uploads them as part of the `yale-folio-preview-header` artifact so page selection can be checked before any embedded asset or render-path change.


## First-pass illustration crops

The repository now includes `tools/yale_folio_crops.json`. Each entry is a normalized rectangle `[left, top, right, bottom]` in the Yale source canvas. The importer keeps the untouched Yale source JPEG for provenance/review, writes a separate `*-crop.jpg`, and uses the crop for the compact monochrome candidate bitmap.

Regenerate both source and crop previews:

```sh
python tools/import_yale_folios.py \
  --out build/yale_folios.h \
  --preview-dir build/yale-review \
  --source-size 1024
```

These rectangles are deliberately first-pass composition crops, not final approved assets. Review `yale-folio-crop-contact-sheet.jpg` against the original contact sheet before integrating any bitmap into the FM1 renderer. The crop config is tested for complete folio coverage and valid normalized bounds.


## 9. First scan-backed FM1 folio (f82v)

The first source-backed proof of concept is now checked into the firmware branch:

- Source: the cropped Yale IIIF image for f82v, retained as `firmware/assets/yale/82v-96x96-2bpp.b64`.
- Encoding: 96 × 96 pixels, two bits per pixel; 2,304 decoded bytes in flash.
- Build: `tools/gen_yale_folios.py` creates `build/gen/yale_folios.h` locally. Normal firmware builds do not contact Yale.
- Renderer: `firmware/src/folio_ui.c` draws the bitmap into the existing two-strip canvas and then adds live input ink and the folio seal. It does not allocate a second framebuffer.
- Scope: only the f82v source folio is embedded at this stage. Other Yale crops remain review assets, not firmware artwork.

The CI screenshot gallery for commit `7d10f3c205e8aacadfa5538ce714af0601755879` includes the SERGE TRIPLE page, where the source scan is visibly rendered with the live marginal seal. The screenshot confirms the host renderer path, not physical FM1 display quality. The 96-pixel image is enlarged to the 240-pixel display, so some pixelation is visible; assess whether that trade-off is acceptable before expanding the asset set.

The BLE firmware artifact from that run contains a 610,070-byte `.fwsc` package. This is the total package size, not the bitmap's incremental flash cost: no same-configuration pre-integration package was measured, and the linker map delta has not yet been established. Do not treat 2,304 bytes as the complete package growth.

CI result for run `49146735401`: firmware build, automatic tests, UI screenshot rendering/gallery, and BLE installer site all completed successfully. No FM1 hardware test or flash was performed.


## f85v–86r foldout integration decision (2026-12-13)

The current Yale preview artifact includes the complete source image and its first-pass crop for the f85v–86r foldout. The composition is wide and contains multiple connected rosettes, bridges and circular structures. Do not downsample the entire foldout into the 96×96 firmware bitmap slot: the fine connections become too dense to read at FM1 display scale.

For now, retain the current six-node DSP routing topology and the existing procedural matrix view. Treat the Yale foldout as the source for a future focused rosette detail or bounded sequential tiles, rendered through the existing two-strip canvas. No second framebuffer, nine-node firmware topology, or hardware validation is implied. f82v remains the only embedded Yale scan; its 96×96 screenshot is visibly pixelated when enlarged to the 240px display, so any additional scan must pass the same screenshot legibility review before integration.
