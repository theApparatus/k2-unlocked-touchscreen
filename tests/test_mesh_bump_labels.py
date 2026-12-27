"""The bump button and the High and Low labels must describe the same mesh."""
import copy
import unittest

from PIL import Image

import test_native_ui
from screen_look import at
from test_mesh_palette import LABEL, PLOT, preview_case


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class MeshBumpLabels(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def mesh(self, points):
        data = copy.deepcopy(preview_case("mesh"))
        data["status"]["bed_mesh"].update(probed_matrix=points, mesh_matrix=points)
        return data

    def tilted(self, bump):
        """A bed that rises to the right by 2 mm, with a 0.8 mm bump on the low side."""
        points = [[c * .25 for c in range(9)] for _ in range(9)]
        points[2][1] += bump
        return self.mesh(points)

    def places(self, items):
        return [item for item in items if (item["action"] or "").startswith("show_where:")]

    def test_button_stays_off_the_mesh_and_other_controls(self):
        items, _ = self.render("mesh", data=preview_case("mesh-bump"))
        (x, y, w, h), = [item["rect"] for item in self.places(items)]
        self.assertTrue(at(y + h <= PLOT[1] - 8, y >= PLOT[3] + 8))
        self.assertGreaterEqual(min(w, h), 52)
        for item in items:
            if item not in self.places(items):
                x2, y2, w2, h2 = item["rect"]
                self.assertTrue(x + w <= x2 or x2 + w2 <= x or y + h <= y2 or y2 + h2 <= y, item)

    def test_a_bump_that_is_not_the_highest_point_gets_its_own_label(self):
        """High is the far side of a tilted bed; the button points at the bump."""
        items, _ = self.render("mesh", data=self.tilted(.8))
        self.assertEqual(len(self.places(items)), 1)
        self.assertIn(" bump: ", self.places(items)[0]["action"])
        image = Image.open(self.path / "screen.ppm").convert("RGB").crop(PLOT)
        self.assertEqual(self.dark_labels(image), 3)

    def test_the_highest_point_is_labelled_once(self):
        self.render("mesh", data=preview_case("mesh-bump"))
        image = Image.open(self.path / "screen.ppm").convert("RGB").crop(PLOT)
        self.assertEqual(self.dark_labels(image), 2)

    def dark_labels(self, image):
        """Count separate label boxes by their background colour."""
        mask = Image.new("L", image.size)
        mask.putdata([255 if pixel == LABEL else 0 for pixel in image.getdata()])
        count = 0
        while mask.getbbox():
            seed = next(i for i, value in enumerate(mask.getdata()) if value)
            stack, box = [(seed % mask.width, seed // mask.width)], []
            pixels = mask.load()
            while stack:
                x, y = stack.pop()
                if 0 <= x < mask.width and 0 <= y < mask.height and pixels[x, y]:
                    pixels[x, y] = 0
                    box.append((x, y))
                    stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
            count += len(box) > 200
        return count


if __name__ == "__main__":
    unittest.main()
