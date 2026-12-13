#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fetch selected Beinecke MS 408 folios from Yale's IIIF service.

This tool does not redraw, sharpen, recolour, or reconstruct manuscript content.
It downloads the original Yale canvas image, fits it to a small monochrome preview,
and writes a C header for later firmware integration. The source URL and SHA-256
of every downloaded image are recorded in the generated header.

Usage:
  python3 tools/import_yale_folios.py --out build/yale_folios.h
  python3 tools/import_yale_folios.py --out build/yale_folios.h --size 120

The IIIF manifest is Yale's canonical MS 408 manifest. Folio labels are resolved
from the manifest, not guessed from third-party filenames.
"""
import argparse
import hashlib
import json
import re
import sys
import urllib.request
from io import BytesIO
from pathlib import Path

MANIFEST = "https://collections.library.yale.edu/manifests/oid/2002046"
ALLOWED_HOST = "collections.library.yale.edu"
DEFAULT_FOLIOS = ("68r", "70v", "71r", "82v", "85v-86r", "84r", "79v", "88r", "89r")


def get(url):
    if not url.startswith("https://" + ALLOWED_HOST + "/"):
        raise ValueError("Refusing non-Yale image URL: " + url)
    req = urllib.request.Request(url, headers={"User-Agent": "VoynichCodex-YaleSourceImporter/1.0"})
    with urllib.request.urlopen(req, timeout=45) as response:
        return response.read()


def label_text(value):
    if isinstance(value, str):
        return value
    if isinstance(value, dict):
        for lang_values in value.values():
            if isinstance(lang_values, list) and lang_values:
                first = lang_values[0]
                if isinstance(first, dict):
                    return str(first.get("value", first.get("@value", "")))
                return str(first)
            if isinstance(lang_values, str):
                return lang_values
    if isinstance(value, list) and value:
        first = value[0]
        if isinstance(first, dict):
            return str(first.get("label", first.get("value", first.get("@value", ""))))
        return str(first)
    return ""

def service_id(value):
    """Return a IIIF Image API service id from v2 or v3 service shapes."""
    if isinstance(value, list):
        for item in value:
            found = service_id(item)
            if found:
                return found
        return None
    if isinstance(value, dict):
        sid = value.get("@id") or value.get("id")
        if sid:
            return sid.rstrip("/")
        # Some Presentation 3 manifests wrap the service under an array or
        # provide only a typed service object with nested metadata.
        return service_id(value.get("service"))
    return None


def canvases(manifest):
    # Yale may expose Presentation 2 or 3. In both, the canvas label is the
    # authority for the folio identity; never infer recto/verso from position.
    if "sequences" in manifest:
        sequences = manifest.get("sequences", [])
        if not sequences:
            return
        for canvas in sequences[0].get("canvases", []):
            label = label_text(canvas.get("label", ""))
            images = canvas.get("images", [])
            for annotation in images:
                resource = annotation.get("resource", {})
                sid = service_id(resource.get("service"))
                if sid:
                    yield label, sid
    else:
        for canvas in manifest.get("items", []):
            label = label_text(canvas.get("label", ""))
            for annotation_page in canvas.get("items", []):
                for annotation in annotation_page.get("items", []):
                    body = annotation.get("body", {})
                    bodies = body if isinstance(body, list) else [body]
                    for item in bodies:
                        sid = service_id(item.get("service"))
                        if sid:
                            yield label, sid

def norm(s):
    return re.sub(r"[^a-z0-9]+", "", s.lower())


def resolve(items, folio):
    wanted = norm(folio)
    hits = [(label, sid) for label, sid in items if wanted == norm(label)]
    if not hits:
        hits = [(label, sid) for label, sid in items if wanted in norm(label)]
    if len(hits) != 1:
        raise RuntimeError(f"Expected one Yale canvas for {folio!r}, found {[(x[0]) for x in hits]}")
    return hits[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--size", type=int, default=120)
    ap.add_argument("--folios", nargs="+", default=DEFAULT_FOLIOS)
    args = ap.parse_args()
    if not 32 <= args.size <= 160:
        ap.error("--size must be between 32 and 160")
    try:
        from PIL import Image
    except ImportError:
        raise SystemExit("Install Pillow first: python3 -m pip install Pillow")

    raw_manifest = get(MANIFEST)
    manifest = json.loads(raw_manifest)
    pages = list(canvases(manifest))
    if not pages:
        raise SystemExit("Yale manifest format not recognised; no image services found")

    out = ["/* Generated from Yale Beinecke MS 408 IIIF. Do not edit by hand. */",
           "/* Original Yale scans; monochrome preview conversion only. */",
           "#ifndef VOYNICH_YALE_FOLIOS_H", "#define VOYNICH_YALE_FOLIOS_H",
           "#include <stdint.h>", f"#define YALE_FOLIO_W {args.size}u",
           f"#define YALE_FOLIO_COUNT {len(args.folios)}u",
           "typedef struct { const char *folio; const char *source; const char *sha256; const uint8_t *pixels; } yale_folio_t;"]
    records = []
    for index, folio in enumerate(args.folios):
        label, service = resolve(pages, folio)
        url = service + f"/full/{args.size},{args.size}/0/default.jpg"
        data = get(url)
        digest = hashlib.sha256(data).hexdigest()
        im = Image.open(BytesIO(data)).convert("L")
        # Keep the whole folio; no illustration-only crop or compositional alteration.
        im.thumbnail((args.size, args.size), Image.Resampling.LANCZOS)
        canvas = Image.new("L", (args.size, args.size), 255)
        canvas.paste(im, ((args.size - im.width) // 2, (args.size - im.height) // 2))
        # Two-bit ordered luminance; 4 pixels per byte, left-to-right, top-to-bottom.
        pix = list(canvas.getdata())
        packed = bytearray()
        for start in range(0, len(pix), 4):
            b = 0
            for n, value in enumerate(pix[start:start + 4]):
                level = min(3, (value * 4) // 256)
                b |= level << (6 - n * 2)
            packed.append(b)
        name = f"yale_folio_{index}"
        out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
        for start in range(0, len(packed), 16):
            out.append("  " + ", ".join(f"0x{x:02x}" for x in packed[start:start + 16]) + ",")
        out.append("};")
        safe_folio = folio.replace('"', "")
        out.append(f'/* {safe_folio}: Yale canvas label {label}; source {url}; SHA-256 {digest} */')
        records.append((safe_folio, url, digest, name))
    out.append("static const yale_folio_t YALE_FOLIOS[YALE_FOLIO_COUNT] = {")
    for folio, url, digest, name in records:
        out.append(f'  {{"{folio}", "{url}", "{digest}", {name}}},')
    out.extend(["};", "#endif"])
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"Wrote {args.out} from {len(records)} Yale folios; original image hashes recorded.")


if __name__ == "__main__":
    main()
