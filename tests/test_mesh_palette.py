"""The bed mesh can be read by brightness and labels, not hue alone."""
import copy
import sys
import unittest
from pathlib import Path

from PIL import Image

import test_native_ui
from screen_look import at

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "developer-tools"))
from demo_snapshot import preview_case

PLOT = at((109, 96, 499, 366), (102, 142, 494, 358))
LABEL = at((7, 9, 12), (5, 6, 7))


def luminance(rgb):
    linear = [v / 255 / 12.92 if v <= 10 else ((v / 255 + .055) / 1.055) ** 2.4 for v in rgb]
    return .2126 * linear[0] + .7152 * linear[1] + .0722 * linear[2]


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class MeshPalette(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def screen(self):
        return Image.open(self.path / "screen.ppm").convert("RGB")

    def labels(self, image):
        """Bounding boxes of the dark labels drawn over the plot."""
        plot = image.crop(PLOT)
        width, height = plot.size
        pixels = plot.load()
        rows = [y for y in range(height)
                if sum(pixels[x, y] == LABEL for x in range(width)) > 40]
        return rows

    def test_legend_brightens_steadily_from_low_to_high(self):
        self.render("mesh", data=preview_case("mesh"))
        image = self.screen()
        # Thirty-two steps across the 196-pixel legend.
        steps = [luminance(image.getpixel(at((216 + 196 * i // 32 + 2, 414), (270 + 326 * i // 32 + 2, 406)))) for i in range(32)]
        self.assertTrue(all(a < b for a, b in zip(steps, steps[1:])), steps)
        self.assertGreater((steps[-1] + .05) / (steps[0] + .05), 3)

    def test_extremes_are_labelled_at_every_allowed_rotation(self):
        data = preview_case("mesh")
        for x, y in ((300, 240), (190, 240), (420, 240), (300, 180), (300, 320), (190, 320), (420, 180)):
            self.render("mesh", [{"queue_touch": [300, 240, True]}, {"queue_touch": [x, y, True]},
                                 {"queue_touch": [x, y, False]}], data)
            self.assertGreater(len(self.labels(self.screen())), 20, (x, y))

    def test_flat_mesh_has_no_extremes(self):
        self.render("mesh", data=preview_case("mesh-flat"))
        self.assertEqual(self.labels(self.screen()), [])

    def test_extremes_at_the_corners_stay_inside_the_plot(self):
        data = preview_case("mesh")
        for high, low in (((0, 0), (8, 8)), ((8, 0), (0, 8)), ((0, 8), (0, 7)), ((8, 8), (4, 4))):
            points = [[0.0] * 9 for _ in range(9)]
            points[high[0]][high[1]] = 1.25
            points[low[0]][low[1]] = -1.25
            corner = copy.deepcopy(data)
            corner["status"]["bed_mesh"].update(probed_matrix=points, mesh_matrix=points)
            items, commands = self.render("mesh", data=corner)
            self.assertGreater(len(self.labels(self.screen())), 20, (high, low))
            self.assertEqual(commands, [])


if __name__ == "__main__":
    unittest.main()
