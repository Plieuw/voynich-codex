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

    def test_presentation_v3_canvas(self):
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

    def test_exact_folio_resolution(self):
        pages = [
            ("f68r", "https://collections.library.yale.edu/iiif/2/a"),
            ("f68v", "https://collections.library.yale.edu/iiif/2/b"),
        ]
        self.assertEqual(IMPORTER.resolve(pages, "68r")[0], "f68r")
        self.assertEqual(IMPORTER.resolve(pages, "68v")[0], "f68v")

    def test_ambiguous_folio_fails_closed(self):
        pages = [
            ("f68r detail 1", "https://collections.library.yale.edu/iiif/2/a"),
            ("f68r detail 2", "https://collections.library.yale.edu/iiif/2/b"),
        ]
        with self.assertRaises(RuntimeError):
            IMPORTER.resolve(pages, "68r")


if __name__ == "__main__":
    unittest.main()
