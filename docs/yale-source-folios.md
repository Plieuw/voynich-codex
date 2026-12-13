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
