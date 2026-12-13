#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Offline tests for the Yale IIIF manifest parser; no network or Pillow needed."""
import importlib.util
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("import_yale_folios", ROOT / "tools/import_yale_folios.py")
IMPORTER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(IMPORTER)


class YaleManifestTests(unittest.TestCase):
    def test_uses_canonical_yale_manifest_endpoint(self):
        self.assertEqual(IMPORTER.MANIFEST, "https://collections.library.yale.edu/manifests/2002046")

    def test_default_crop_config_covers_every_default_folio(self):
        import json
        crops = json.loads(IMPORTER.DEFAULT_CROPS.read_text(encoding="utf-8"))
        self.assertEqual(set(crops) - {"_comment"}, set(IMPORTER.DEFAULT_FOLIOS))
        for folio, rect in crops.items():
            if folio == "_comment":
                continue
            self.assertEqual(len(rect), 4, folio)
            left, top, right, bottom = rect
            self.assertTrue(0 <= left < right <= 1, folio)
            self.assertTrue(0 <= top < bottom <= 1, folio)

    def test_presentation_v2_canvas(self):
        manifest = {
            "sequences": [{"canvases": [{
                "label": {"en": [{"value": "f68r"}]},
                "images": [{"resource": {"service": {
                    "@id": "https://collections.library.yale.edu/iiif/2/page68"
                }}}],
            }]}]
        }
        pages = list(IMPORTER.canvases(manifest))
        self.assertEqual(pages, [("f68r", "https://collections.library.yale.edu/iiif/2/page68")])

    def test_presentation_v3_canvas_with_service_list(self):
        manifest = {
            "items": [{
                "label": {"en": ["f85v-86r"]},
                "items": [{"items": [{
                    "body": {"service": [{
                        "id": "https://collections.library.yale.edu/iiif/3/rosettes",
                        "type": "ImageService3",
                    }]},
                }]}],
            }]
        }
        pages = list(IMPORTER.canvases(manifest))
        self.assertEqual(pages, [("f85v-86r", "https://collections.library.yale.edu/iiif/3/rosettes")])

    def test_presentation_v3_service_object(self):
        service = {"id": "https://collections.library.yale.edu/iiif/3/page", "type": "ImageService3"}
        self.assertEqual(IMPORTER.service_id(service), "https://collections.library.yale.edu/iiif/3/page")

    def test_exact_folio_resolution_recto_verso(self):
        pages = [
            ("f68r", "https://collections.library.yale.edu/iiif/2/a"),
            ("f68v", "https://collections.library.yale.edu/iiif/2/b"),
        ]
        self.assertEqual(IMPORTER.resolve(pages, "68r")[0], "f68r")
        self.assertEqual(IMPORTER.resolve(pages, "68v")[0], "f68v")

    def test_rosettes_foldout_label_alias(self):
        pages = [("85v and 86r (foldout)", "https://collections.library.yale.edu/iiif/2/rosettes")]
        self.assertEqual(IMPORTER.resolve(pages, "85v-86r")[0], "85v and 86r (foldout)")

    def test_ambiguous_folio_fails_closed(self):
        pages = [
            ("f68r detail 1", "https://collections.library.yale.edu/iiif/2/a"),
            ("f68r detail 2", "https://collections.library.yale.edu/iiif/2/b"),
        ]
        with self.assertRaises(RuntimeError):
            IMPORTER.resolve(pages, "68r")

    def test_non_yale_and_non_https_urls_rejected(self):
        self.assertTrue(IMPORTER.yale_url("https://collections.library.yale.edu/iiif/2/page"))
        self.assertFalse(IMPORTER.yale_url("http://collections.library.yale.edu/iiif/2/page"))
        self.assertFalse(IMPORTER.yale_url("https://example.org/iiif/2/page"))

    def test_c_string_escapes_quotes_and_backslashes(self):
        self.assertEqual(IMPORTER.c_string('a"b\\c'), '"a\\"b\\\\c"')


if __name__ == "__main__":
    unittest.main()
