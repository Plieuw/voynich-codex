#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fetch selected Beinecke MS 408 folios from Yale's IIIF service.

The tool preserves the complete Yale canvas, converts it to a compact monochrome
preview, and records the source URL and SHA-256 in the generated C header.
"""
import argparse
import hashlib
import json
import re
import sys
import urllib.request
from io import BytesIO
from pathlib import Path
from urllib.parse import urlsplit

MANIFEST = "https://collections.library.yale.edu/manifests/2002046"
ALLOWED_HOST = "collections.library.yale.edu"
DEFAULT_FOLIOS = ("68r", "70r", "71r", "82v", "85v-86r", "84r", "79v", "88r", "89r")
DEFAULT_CROPS = Path(__file__).resolve().parents[1] / "tools" / "yale_folio_crops.json"


def yale_url(url):
    parsed = urlsplit(url)
    return parsed.scheme == "https" and parsed.hostname == ALLOWED_HOST and not parsed.username and not parsed.password


def get(url):
    if not yale_url(url):
        raise ValueError("Refusing non-Yale URL: " + url)
    req = urllib.request.Request(url, headers={"User-Agent": "VoynichCodex-YaleSourceImporter/1.1"})
    with urllib.request.urlopen(req, timeout=45) as response:
        # urllib follows redirects; enforce the Yale-host restriction on the final URL too.
        final_url = response.geturl()
        if not yale_url(final_url):
            raise ValueError("Yale request redirected outside the approved host: " + final_url)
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
    elif isinstance(value, dict):
        sid = value.get("@id") or value.get("id")
        if sid:
            return sid.rstrip("/")
        return service_id(value.get("service"))
    return None


def canvases(manifest):
    # Canvas labels, not sequence position, determine folio identity.
    if "sequences" in manifest:
        sequences = manifest.get("sequences", [])
        if not sequences:
            return
        for canvas in sequences[0].get("canvases", []):
            label = label_text(canvas.get("label", ""))
            for annotation in canvas.get("images", []):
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


def folio_key(s):
    """Normalize common Yale folio labels, including the two-page rosettes foldout."""
    value = norm(s)
    if value.startswith("f"):
        value = value[1:]
    # Yale may label the foldout '85v and 86r (foldout)' rather than '85v-86r'.
    value = value.replace("and", "")
    value = value.replace("foldout", "")
    return value


def resolve(items, folio):
    wanted = folio_key(folio)
    hits = [(label, sid) for label, sid in items if wanted == folio_key(label)]
    if not hits:
        hits = [(label, sid) for label, sid in items if wanted and wanted in folio_key(label)]
    if len(hits) != 1:
        raise RuntimeError(f"Expected one Yale canvas for {folio!r}, found {[x[0] for x in hits]}")
    return hits[0]


def c_string(value):
    """Quote untrusted manifest text safely for a C string literal."""
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\r", "\\r") + '"'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--size", type=int, default=120, help="packed FM1 bitmap width")
    ap.add_argument("--source-size", type=int, default=1024, help="Yale IIIF source width for review images")
    ap.add_argument("--preview-dir", type=Path, help="also save source JPEGs, crop previews and contact sheets here")
    ap.add_argument("--crop-config", type=Path, default=DEFAULT_CROPS, help="JSON file with normalized [left, top, right, bottom] crop rectangles")
    ap.add_argument("--folios", nargs="+", default=DEFAULT_FOLIOS)
    args = ap.parse_args()
    if not 32 <= args.size <= 160:
        ap.error("--size must be between 32 and 160")
    if not 240 <= args.source_size <= 2048:
        ap.error("--source-size must be between 240 and 2048")
    try:
        from PIL import Image
    except ImportError:
        raise SystemExit("Install Pillow first: python3 -m pip install Pillow")

    raw_manifest = get(MANIFEST)
    manifest = json.loads(raw_manifest)
    pages = list(canvases(manifest))
    if not pages:
        raise SystemExit("Yale manifest format not recognised; no image services found")

    out = [
        "/* Generated from Yale Beinecke MS 408 IIIF. Do not edit by hand. */",
        "/* Original Yale scans; monochrome preview conversion only. */",
        "#ifndef VOYNICH_YALE_FOLIOS_H", "#define VOYNICH_YALE_FOLIOS_H",
        "#include <stdint.h>", f"#define YALE_FOLIO_W {args.size}u",
        f"#define YALE_FOLIO_COUNT {len(args.folios)}u",
        "typedef struct { const char *folio; const char *source; const char *sha256; const uint8_t *pixels; } yale_folio_t;",
    ]
    crop_config = json.loads(args.crop_config.read_text(encoding="utf-8")) if args.crop_config.is_file() else {}
    records = []
    review_tiles = []
    crop_tiles = []
    if args.preview_dir:
        args.preview_dir.mkdir(parents=True, exist_ok=True)
    for index, folio in enumerate(args.folios):
        label, service = resolve(pages, folio)
        if not yale_url(service):
            raise ValueError("Manifest contains a non-Yale image service: " + service)
        url = service + f"/full/{args.source_size},/0/default.jpg"
        data = get(url)
        digest = hashlib.sha256(data).hexdigest()
        source_image = Image.open(BytesIO(data)).convert("RGB")
        crop = crop_config.get(folio)
        if crop is not None:
            if not (isinstance(crop, list) and len(crop) == 4 and all(isinstance(v, (int, float)) for v in crop)):
                raise ValueError(f"Invalid crop rectangle for {folio}: {crop!r}")
            left, top, right, bottom = crop
            if not (0 <= left < right <= 1 and 0 <= top < bottom <= 1):
                raise ValueError(f"Crop for {folio} must be normalized [left, top, right, bottom] within 0..1")
            w, h = source_image.size
            crop_box = (round(left * w), round(top * h), round(right * w), round(bottom * h))
            crop_image = source_image.crop(crop_box)
        else:
            crop_image = source_image.copy()
        if args.preview_dir:
            slug = re.sub(r"[^a-z0-9]+", "-", folio.lower()).strip("-")
            (args.preview_dir / f"{slug}-yale-source.jpg").write_bytes(data)
            crop_image.save(args.preview_dir / f"{slug}-crop.jpg", quality=94)
            from PIL import ImageDraw
            resampling = getattr(Image, "Resampling", Image).LANCZOS
            thumb = source_image.copy()
            thumb.thumbnail((240, 240), resampling)
            tile = Image.new("RGB", (260, 278), (245, 239, 222))
            tile.paste(thumb, ((260 - thumb.width) // 2, 26 + (240 - thumb.height) // 2))
            ImageDraw.Draw(tile).text((10, 7), folio, fill=(35, 29, 22))
            review_tiles.append(tile)
            crop_thumb = crop_image.copy()
            crop_thumb.thumbnail((240, 240), resampling)
            crop_tile = Image.new("RGB", (260, 278), (245, 239, 222))
            crop_tile.paste(crop_thumb, ((260 - crop_thumb.width) // 2, 26 + (240 - crop_thumb.height) // 2))
            ImageDraw.Draw(crop_tile).text((10, 7), folio + " crop", fill=(35, 29, 22))
            crop_tiles.append(crop_tile)
        im = crop_image.convert("L")
        resampling = getattr(Image, "Resampling", Image).LANCZOS
        im.thumbnail((args.size, args.size), resampling)
        canvas = Image.new("L", (args.size, args.size), 255)
        canvas.paste(im, ((args.size - im.width) // 2, (args.size - im.height) // 2))
        pix = list(canvas.getdata())
        packed = bytearray()
        for start in range(0, len(pix), 4):
            byte = 0
            for n, value in enumerate(pix[start:start + 4]):
                level = min(3, (value * 4) // 256)
                byte |= level << (6 - n * 2)
            packed.append(byte)
        name = f"yale_folio_{index}"
        out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
        for start in range(0, len(packed), 16):
            out.append("  " + ", ".join(f"0x{x:02x}" for x in packed[start:start + 16]) + ",")
        out.append("};")
        out.append(f"/* {label.replace('*/', '* /')} | {url} | SHA-256 {digest} */")
        records.append((folio, url, digest, name))
    out.append("static const yale_folio_t YALE_FOLIOS[YALE_FOLIO_COUNT] = {")
    for folio, url, digest, name in records:
        out.append(f"  {{{c_string(folio)}, {c_string(url)}, {c_string(digest)}, {name}}},")
    out.extend(["};", "#endif"])
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(out) + "\n", encoding="utf-8")
    if args.preview_dir and review_tiles:
        columns = 3
        rows = (len(review_tiles) + columns - 1) // columns
        sheet = Image.new("RGB", (columns * 260, rows * 278), (232, 224, 204))
        crop_sheet = Image.new("RGB", (columns * 260, rows * 278), (232, 224, 204))
        for i, tile in enumerate(review_tiles):
            sheet.paste(tile, ((i % columns) * 260, (i // columns) * 278))
            crop_sheet.paste(crop_tiles[i], ((i % columns) * 260, (i // columns) * 278))
        sheet.save(args.preview_dir / "yale-folio-contact-sheet.jpg", quality=92)
        crop_sheet.save(args.preview_dir / "yale-folio-crop-contact-sheet.jpg", quality=92)
    print(f"Wrote {args.out} from {len(records)} Yale folios; original image hashes recorded.")


if __name__ == "__main__":
    main()
