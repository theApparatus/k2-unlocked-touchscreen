"""The picture must show the chosen part, and nothing may cover its marker."""
import copy
import sys
import unittest
from pathlib import Path

from PIL import Image

import test_native_ui
from screen_look import NEW_LOOK, at

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "developer-tools"))
from demo_snapshot import preview_case

PICTURE = (103, 84, 403, 382)
RING = at((255, 138, 0), (255, 255, 255))
FANS = {"group": "parts:fans", "cases": ("parts-fans", "parts-fans-pro")}
SENSORS = {"group": "parts:sensors", "cases": ("parts-sensors", "parts-sensors-pro")}


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class PartsPictures(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def picture(self, data, group, part):
        items, _ = self.render("parts", [group, "part:" + part], data)
        self.assertIn("part:" + part, [item["action"] for item in items])
        return Image.open(self.path / "screen.ppm").convert("RGB").crop(PICTURE)

    def ringed(self, image):
        pixels = image.load()
        return {(x, y) for x in range(image.width) for y in range(image.height)
                if pixels[x, y] == RING}

    def test_nothing_covers_the_chosen_marker(self):
        for page in (FANS, SENSORS):
            for case in page["cases"]:
                data = preview_case(case)
                group = page["group"].partition(":")[2]
                for part in [p for p in data["parts"] if p["group"] == group and p["spots"]]:
                    with self.subTest(case=case, part=part["id"]):
                        full = self.ringed(self.picture(data, page["group"], part["id"]))
                        alone = copy.deepcopy(data)
                        alone["parts"] = [p for p in data["parts"] if p["id"] == part["id"]]
                        self.assertGreater(len(full), 150)
                        self.assertLessEqual(
                            self.ringed(self.picture(alone, page["group"], part["id"])), full)

    def test_head_parts_get_different_pictures(self):
        data = preview_case("parts-fans")
        views = [self.picture(data, "parts:fans", part)
                 for part in ("part_fan", "heatbreak_fan", "extruder_fan")]
        rings = [self.ringed(view) for view in views]
        for i, ring in enumerate(rings):
            for other in rings[:i]:
                self.assertLess(len(ring & other), len(ring) / 2)

    def test_an_unknown_place_says_so_and_marks_nothing(self):
        data = preview_case("parts-fans")
        known = self.picture(data, "parts:fans", "side_fan")
        unknown = self.picture(data, "parts:fans", "electronics_fan")
        if NEW_LOOK:  # Text is white too: the ring itself must be gone.
            self.assertGreater(len(self.ringed(known) - self.ringed(unknown)), 150)
            self.assertNotIn((71, 134), self.ringed(unknown))
        else:
            self.assertEqual(self.ringed(unknown), set())
        # A large light notice in the middle of a darkened picture.
        middle = (60, 100, 240, 200)
        light = lambda image: sum(min(p) > 200 for p in image.crop(middle).getdata())
        self.assertGreater(light(unknown), light(known) + 300)


if __name__ == "__main__":
    unittest.main()
